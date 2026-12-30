package com.waltzeria.wspo

import android.media.*
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts.CreateDocument
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.input.pointer.PointerInputScope
import androidx.compose.ui.geometry.Rect
import kotlin.math.*
import androidx.compose.ui.graphics.drawscope.clipRect
import androidx.compose.ui.input.pointer.AwaitPointerEventScope
import androidx.compose.ui.input.pointer.PointerId
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.unit.Density
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import org.json.JSONArray
import org.json.JSONObject
import kotlin.concurrent.thread

data class Note(val midi: Int, val start: Int, val len: Int, val vel: Int = 90)

private const val SR = 48000
private const val LOW = 55
private const val HIGH = 88
private const val ROWS = HIGH - LOW + 1

private val Black = Color(0xFF000000)
private val Panel = Color(0xFF0D1014)
private val Raised = Color(0xFF191E25)
private val Line = Color(0xFF2C343E)
private val Cerulean = Color(0xFF009FD9)
private val Ice = Color(0xFFB5E9FF)
private val Muted = Color(0xFF8592A0)

private val CELL = 26.dp
private val ROW = 24.dp
private val KEYS = 52.dp
private val RULER = 28.dp
private val VEL = 64.dp

private fun name(m: Int) = listOf("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")[m % 12] + (m / 12 - 1)
private fun isBlack(m: Int) = m % 12 in listOf(1, 3, 6, 8, 10)
private fun position(s: Int) = "${s / 16 + 1}.${s / 4 % 4 + 1}.${s % 4 + 1}"

class MainActivity : ComponentActivity() {
    private external fun renderWav(notes: IntArray, bpm: Int, sr: Int): ByteArray

    private val notes = mutableStateListOf<Note>()
    private var bpm by mutableIntStateOf(120)
    private var length by mutableIntStateOf(4)
    private var playhead by mutableFloatStateOf(0f)
    private var status by mutableStateOf("Ready")
    private var playing by mutableStateOf(false)
    private var zx by mutableFloatStateOf(1f)
    private var zy by mutableFloatStateOf(1f)
    private var panX by mutableFloatStateOf(0f)
    private var panY by mutableFloatStateOf(0f)
    private var viewW = 0
    private var startFrame = 0
    private var frames = 0
    private var selected by mutableStateOf(setOf<Note>())
    private var snap by mutableIntStateOf(1)
    private var showVelocity by mutableStateOf(true)
    private var box by mutableStateOf<Rect?>(null)
    private var clipboard = listOf<Note>()
    private val undo = mutableStateListOf<List<Note>>()
    private val redo = mutableStateListOf<List<Note>>()
    private var preview: AudioTrack? = null
    private var track: AudioTrack? = null
    private var request = 0

    private val exporter = registerForActivityResult(CreateDocument("audio/wav")) { uri ->
        if (uri != null) render { wav ->
            status = runCatching { contentResolver.openOutputStream(uri, "wt")!!.use { it.write(wav) } }
                .fold({ "WAV exported" }, { "Export failed: ${it.message}" })
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        System.loadLibrary("wspo")
        load()
        hideBars()
        panY = 216 * resources.displayMetrics.density
        setContent {
            MaterialTheme(colorScheme = darkColorScheme(primary = Cerulean, background = Black, surface = Black)) {
                Surface(Modifier.fillMaxSize()) { Studio() }
            }
        }
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) hideBars()
    }

    private fun hideBars() {
        WindowCompat.setDecorFitsSystemWindows(window, false)
        WindowCompat.getInsetsController(window, window.decorView).apply {
            systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            hide(WindowInsetsCompat.Type.systemBars())
        }
    }

    override fun onStop() { preview?.release(); preview = null; halt(); save(); super.onStop() }

    private fun render(done: (ByteArray) -> Unit) {
        val data = notes.flatMap { listOf(it.midi, it.start, it.len, it.vel) }.toIntArray()
        val tempo = bpm
        status = "Rendering…"
        thread {
            val result = runCatching { renderWav(data, tempo, SR) }
            runOnUiThread { result.fold(done) { playing = false; status = "Render failed: ${it.message}" } }
        }
    }

    private fun play() {
        if (playing) { halt(); status = "Paused"; return }
        playing = true
        preview?.release(); preview = null
        val mine = request
        render { wav ->
            if (mine != request) return@render
            if (playhead >= (notes.maxOfOrNull { it.start + it.len } ?: 0)) playhead = 0f
            startFrame = (playhead * SR * 15 / bpm).toInt()
            frames = (wav.size - 44) / 4 - startFrame
            runCatching {
                track = startTrack(wav, 44 + startFrame * 4)
                status = "Playing"
            }.onFailure { playing = false; status = "Audio failed: ${it.message}" }
        }
    }

    private fun halt() {
        request++
        playing = false
        track?.let { runCatching { it.pause(); it.flush(); it.release() } }
        track = null
    }

    private fun stop() {
        halt()
        playhead = 0f
        status = "Stopped"
    }

    private fun save() {
        val list = JSONArray()
        notes.forEach {
            list.put(JSONObject().put("midi", it.midi).put("start", it.start).put("len", it.len).put("vel", it.vel))
        }
        val json = JSONObject().put("schema", 1).put("tempo", bpm).put("notes", list)
        getPreferences(MODE_PRIVATE).edit().putString("project", json.toString()).apply()
    }

    private fun load() = runCatching {
        val json = JSONObject(getPreferences(MODE_PRIVATE).getString("project", "{}")!!)
        bpm = json.optInt("tempo", 120).coerceIn(40, 240)
        val list = json.optJSONArray("notes") ?: JSONArray()
        notes.clear()
        for (i in 0 until list.length()) {
            val o = list.getJSONObject(i)
            val start = o.getInt("start").coerceAtLeast(0)
            notes.add(Note(o.getInt("midi").coerceIn(55, 88), start,
                o.optInt("len", 4).coerceAtLeast(1), o.optInt("vel", 90).coerceIn(1, 127)))
        }
    }.onFailure { status = "Saved project was unreadable" }

    private fun edit(action: () -> Unit) { halt(); action(); save() }

    // Streamed, so song length is not limited by one static audio buffer.
    private fun startTrack(wav: ByteArray, from: Int): AudioTrack {
        val t = AudioTrack.Builder()
            .setAudioFormat(AudioFormat.Builder().setSampleRate(SR)
                .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                .setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).build())
            .setBufferSizeInBytes(2 * AudioTrack.getMinBufferSize(SR,
                AudioFormat.CHANNEL_OUT_STEREO, AudioFormat.ENCODING_PCM_16BIT))
            .build()
        t.play()
        thread {
            runCatching {
                var at = from
                while (at < wav.size) {
                    val n = t.write(wav, at, min(8192, wav.size - at))
                    if (n <= 0) break
                    at += n
                }
            }
        }
        return t
    }

    private fun audition(midi: Int) {
        if (track != null) return
        thread {
            val wav = renderWav(intArrayOf(midi, 0, 2, 90), 120, SR)
            runOnUiThread { runCatching { preview?.release(); preview = startTrack(wav, 44) } }
        }
    }

    private fun snapshot() {
        halt()
        undo.add(notes.toList())
        redo.clear()
        if (undo.size > 100) undo.removeAt(0)
    }

    private fun put(changed: List<Note>, rest: List<Note>) {
        val all = (changed + rest).distinctBy { it.midi to it.start }
        notes.clear()
        notes.addAll(all)
        selected = changed.toSet()
    }

    private fun transform(change: (Note) -> Note?) {
        val (picked, rest) = notes.partition { it in selected }
        snapshot(); put(picked.mapNotNull(change), rest); save()
    }

    private fun history(from: MutableList<List<Note>>, to: MutableList<List<Note>>) {
        if (from.isEmpty()) return
        halt()
        to.add(notes.toList())
        put(emptyList(), from.removeAt(from.lastIndex))
        save()
    }

    private fun paste(step: Int, midi: Int) {
        if (clipboard.isEmpty()) return
        val ds = step / snap * snap - clipboard.minOf { it.start }
        val dm = midi - clipboard.maxOf { it.midi }
        val added = clipboard.map { it.copy(midi = it.midi + dm, start = it.start + ds) }
            .filter { it.midi >= LOW }
        snapshot(); put(added, notes.toList()); save()
    }

    private fun Density.cw() = CELL.toPx() * zx
    private fun Density.rh() = ROW.toPx() * zy
    private val bars: Int get() = max(4, (notes.maxOfOrNull { it.start + it.len } ?: 0) / 16 + 3)

    private fun AwaitPointerEventScope.clampPan() {
        val velocity = if (showVelocity) VEL.toPx() else 0f
        panX = panX.coerceIn(0f, max(0f, bars * 16 * cw() - size.width + KEYS.toPx()))
        panY = panY.coerceIn(0f, max(0f, ROWS * rh() - size.height + RULER.toPx() + velocity))
    }

    private suspend fun AwaitPointerEventScope.pinch() {
        do {
            val e = awaitPointerEvent()
            val p = e.changes.filter { it.pressed && it.previousPressed }
            if (p.size > 1) {
                val a = p[0]
                val b = p[1]
                val far = 40.dp.toPx()
                fun factor(now: Float, old: Float) = if (abs(now) > far && abs(old) > far) abs(now / old) else 1f
                val now = a.position - b.position
                val was = a.previousPosition - b.previousPosition
                val nx = (zx * factor(now.x, was.x)).coerceIn(0.2f, 4f)
                val ny = (zy * factor(now.y, was.y)).coerceIn(0.6f, 3f)
                val mid = (a.position + b.position) / 2f
                val old = (a.previousPosition + b.previousPosition) / 2f
                panX = (panX + old.x - KEYS.toPx()) * nx / zx - mid.x + KEYS.toPx()
                panY = (panY + old.y - RULER.toPx()) * ny / zy - mid.y + RULER.toPx()
                zx = nx
                zy = ny
                clampPan()
            }
            e.changes.forEach { it.consume() }
        } while (e.changes.any { it.pressed })
    }

    private suspend fun AwaitPointerEventScope.pan(id: PointerId) {
        while (true) {
            val e = awaitPointerEvent()
            if (e.changes.count { it.pressed } > 1) return pinch()
            val c = e.changes.firstOrNull { it.id == id && it.pressed } ?: return
            val d = c.position - c.previousPosition
            panX -= d.x
            panY -= d.y
            clampPan()
        }
    }

    private suspend fun PointerInputScope.editorGestures() = awaitEachGesture {
        val down = awaitFirstDown()
        val pos = down.position
        val keys = KEYS.toPx()
        val top = RULER.toPx()
        val cw = cw()
        val rh = rh()
        val velocity = if (showVelocity) VEL.toPx() else 0f
        val bottom = size.height - velocity
        fun stepAt(x: Float) = (x - keys + panX) / cw
        val midi = HIGH - ((pos.y - top + panY) / rh).toInt().coerceIn(0, ROWS - 1)
        val step = floor(stepAt(pos.x)).toInt()
        if (pos.y < top) { // ruler: place or drag the player line
            val resume = playing
            halt()
            fun seek(x: Float) {
                playhead = ((stepAt(x) / snap).roundToInt() * snap).coerceAtLeast(0).toFloat()
            }
            seek(pos.x)
            drag(down.id) { it.consume(); seek(it.position.x) }
            if (resume) play()
        } else if (pos.y >= bottom) {
            fun paint(x: Float, y: Float) {
                val at = floor(stepAt(x)).toInt()
                val v = (127 * (1 - (y - bottom) / velocity)).toInt().coerceIn(1, 127)
                val only = notes.any { it.start == at && it in selected }
                for (i in notes.indices) {
                    val n = notes[i]
                    if (n.start == at && (!only || n in selected)) {
                        val updated = n.copy(vel = v)
                        if (n in selected) selected = selected - n + updated
                        notes[i] = updated
                    }
                }
            }
            snapshot()
            paint(pos.x, pos.y)
            drag(down.id) { it.consume(); paint(it.position.x, it.position.y) }
            save()
        } else {
            val onKeys = pos.x < keys
            val hit = if (onKeys) null
                else notes.lastOrNull { it.midi == midi && step >= it.start && step < it.start + it.len }
            var mode = 0 // 0 held, 1 tap, 2 drag, 3 pinch
            withTimeoutOrNull(viewConfiguration.longPressTimeoutMillis) {
                while (mode == 0) {
                    val e = awaitPointerEvent()
                    val c = e.changes.firstOrNull { it.id == down.id }
                    if (e.changes.count { it.pressed } > 1) mode = 3
                    else if (c == null || !c.pressed) mode = 1
                    else if ((c.position - pos).getDistance() > viewConfiguration.touchSlop) mode = 2
                }
            }
            if (mode == 3) pinch()
            else if (onKeys) {
                if (mode == 2) pan(down.id) else if (mode == 1) audition(midi)
            } else if (hit != null) {
                if (mode == 1) {
                    selected = setOf(hit); audition(hit.midi)
                } else if (mode == 0) {
                    selected = setOf(hit); transform { null }
                } else {
                    val edge = keys + (hit.start + hit.len) * cw - panX
                    val resize = pos.x > edge - min(20.dp.toPx(), hit.len * cw * 0.4f)
                    if (hit !in selected) selected = setOf(hit)
                    val (picked, rest) = notes.partition { it in selected }
                    snapshot()
                    var newLength = hit.len
                    var pitch = hit.midi
                    drag(down.id) { c ->
                        c.consume()
                        var ds = ((c.position.x - pos.x) / cw / snap).roundToInt() * snap
                        if (resize) {
                            newLength = (hit.len + ds).coerceAtLeast(1)
                            put(picked.map { it.copy(len = (it.len + ds).coerceAtLeast(1)) }, rest)
                        } else {
                            ds = ds.coerceAtLeast(-picked.minOf { it.start })
                            val dm = ((pos.y - c.position.y) / rh).roundToInt()
                                .coerceIn(LOW - picked.minOf { it.midi }, HIGH - picked.maxOf { it.midi })
                            pitch = hit.midi + dm
                            put(picked.map { it.copy(midi = it.midi + dm, start = it.start + ds) }, rest)
                        }
                    }
                    if (resize) length = newLength
                    save()
                    audition(pitch)
                }
            } else if (mode == 2) {
                pan(down.id)
            } else if (mode == 1) {
                if (selected.isNotEmpty()) selected = setOf()
                else {
                    snapshot()
                    put(listOf(Note(midi, step / snap * snap, length)), notes.toList())
                    selected = setOf()
                    save()
                    audition(midi)
                }
            } else {
                status = "Drag to select, or lift to paste"
                drag(down.id) { c ->
                    c.consume()
                    val b = c.position
                    box = Rect(min(pos.x, b.x), min(pos.y, b.y), max(pos.x, b.x), max(pos.y, b.y))
                }
                val r = box
                if (r == null || max(r.width, r.height) < viewConfiguration.touchSlop) paste(step, midi)
                else selected = notes.filter {
                    val x = keys - panX
                    val y = top - panY + (HIGH - it.midi) * rh
                    r.overlaps(Rect(x + it.start * cw, y, x + (it.start + it.len) * cw, y + rh))
                }.toSet()
                box = null
            }
        }
    }

    private fun tick(density: Density) {
        if (!playing) return
        val t = track ?: return
        val f = t.playbackHeadPosition
        if (f >= frames) { stop(); return }
        playhead = (startFrame + f).toFloat() * bpm / (SR * 15f)
        val cw = with(density) { cw() }
        val view = viewW - with(density) { KEYS.toPx() }
        val x = playhead * cw - panX
        if (x < 0 || x > view * 0.9f) panX = max(0f, playhead * cw - view * 0.1f)
    }

    @Composable
    private fun Studio() {
        Column(Modifier.background(Black).safeDrawingPadding()) {
            Editor(Modifier.weight(1f))
            Text("$status  |  ${notes.size} notes", color = Muted, fontSize = 10.sp,
                modifier = Modifier.padding(horizontal = 10.dp))
            BottomBar()
        }
    }

    @Composable
    private fun Chip(label: String, active: Boolean = false, enabled: Boolean = true, onClick: () -> Unit) {
        Box(
            Modifier.height(36.dp).widthIn(min = 36.dp).clip(RoundedCornerShape(6.dp))
                .background(if (active) Cerulean else Raised)
                .clickable(enabled = enabled, onClick = onClick).padding(horizontal = 10.dp),
            Alignment.Center
        ) { Text(label, color = if (active) Black else if (enabled) Color.White else Muted, fontSize = 12.sp) }
    }

    @Composable
    private fun Transport(isPlay: Boolean) {
        val lit = isPlay && playing
        Box(
            Modifier.size(48.dp, 36.dp).clip(RoundedCornerShape(6.dp))
                .background(if (lit) Cerulean else Raised)
                .clickable(enabled = !isPlay || notes.isNotEmpty()) { if (isPlay) play() else stop() },
            Alignment.Center
        ) {
            Canvas(Modifier.size(13.dp)) {
                if (lit) {
                    val bar = Size(size.width * 0.3f, size.height)
                    drawRect(Black, Offset(size.width * 0.1f, 0f), bar)
                    drawRect(Black, Offset(size.width * 0.6f, 0f), bar)
                } else if (isPlay) {
                    val triangle = Path().apply {
                        moveTo(0f, 0f); lineTo(size.width, size.height / 2); lineTo(0f, size.height); close()
                    }
                    drawPath(triangle, if (lit) Black else Cerulean)
                } else drawRect(Color.White)
            }
        }
    }

    @Composable
    private fun BottomBar() {
        Row(
            Modifier.fillMaxWidth().background(Panel).horizontalScroll(rememberScrollState())
                .padding(horizontal = 10.dp, vertical = 6.dp),
            Arrangement.spacedBy(6.dp), Alignment.CenterVertically
        ) {
            Text("WSPO", color = Cerulean, fontWeight = FontWeight.Black, fontSize = 18.sp)
            Transport(false)
            Transport(true)
            Text(position(playhead.toInt().coerceAtLeast(0)), color = Ice, fontSize = 18.sp,
                modifier = Modifier.background(Black, RoundedCornerShape(6.dp)).padding(horizontal = 10.dp, vertical = 4.dp))
            Chip("Undo", enabled = undo.isNotEmpty()) { history(undo, redo) }
            Chip("Redo", enabled = redo.isNotEmpty()) { history(redo, undo) }
            Chip("Snap " + mapOf(1 to "1/16", 2 to "1/8", 4 to "1/4", 16 to "bar")[snap]) {
                snap = when (snap) { 1 -> 2; 2 -> 4; 4 -> 16; else -> 1 }
            }
            Chip("Velocity", showVelocity) { showVelocity = !showVelocity }
            Chip("−") { edit { bpm = (bpm - 5).coerceAtLeast(40) } }
            Text("$bpm BPM", fontSize = 13.sp)
            Chip("+") { edit { bpm = (bpm + 5).coerceAtMost(240) } }
            Chip("Export WAV", enabled = notes.isNotEmpty()) { exporter.launch("WSPO.wav") }
            Chip("Clear", enabled = notes.isNotEmpty()) { snapshot(); put(emptyList(), emptyList()); save() }
        }
    }

    @Composable
    private fun SelectionBar(modifier: Modifier) {
        Row(
            modifier.padding(4.dp).background(Panel, RoundedCornerShape(8.dp))
                .border(1.dp, Cerulean, RoundedCornerShape(8.dp)).padding(4.dp),
            Arrangement.spacedBy(4.dp)
        ) {
            Chip("Copy") {
                clipboard = notes.filter { it in selected }
                selected = setOf()
                status = "Copied. Hold an empty spot to paste"
            }
            Chip("Delete") { transform { null } }
            Chip("Quantize") {
                transform { it.copy(start = (it.start.toFloat() / snap).roundToInt() * snap) }
            }
            listOf("−1" to -1, "+1" to 1, "−Oct" to -12, "+Oct" to 12).forEach { (label, d) ->
                Chip(label) { transform { it.copy(midi = (it.midi + d).coerceIn(LOW, HIGH)) } }
            }
            Chip("✕") { selected = setOf() }
        }
    }

    @Composable
    private fun Editor(modifier: Modifier) {
        val density = LocalDensity.current
        val measurer = rememberTextMeasurer(64)
        LaunchedEffect(Unit) {
            while (true) withFrameNanos { tick(density) }
        }
        Box(modifier) {
            Canvas(Modifier.fillMaxSize().onSizeChanged { viewW = it.width }.pointerInput(Unit) { editorGestures() }) {
                val keys = KEYS.toPx()
                val top = RULER.toPx()
                val cw = cw()
                val rh = rh()
                val velocity = if (showVelocity) VEL.toPx() else 0f
                val bottom = size.height - velocity
                val first = (panX / cw).toInt()
                val last = first + (size.width / cw).toInt() + 1
                fun x(step: Float) = keys + step * cw - panX
                fun y(m: Int) = top + (HIGH - m) * rh - panY
                clipRect(keys, top, size.width, bottom) {
                    for (m in LOW..HIGH)
                        drawRect(if (isBlack(m)) Panel else Raised, Offset(keys, y(m)), Size(size.width, rh - 1))
                    val every = if (cw < 10.dp.toPx()) 4 else 1
                    for (i in first..last) if (i % every == 0) drawLine(
                        if (i % 16 == 0) Muted else if (i % 4 == 0) Line else Black,
                        Offset(x(i.toFloat()), top), Offset(x(i.toFloat()), bottom), if (i % 16 == 0) 2f else 1f)
                    notes.forEach {
                        val left = x(it.start.toFloat())
                        val up = y(it.midi)
                        drawRoundRect(if (it in selected) Ice else Cerulean, Offset(left + 1, up + 2),
                            Size(it.len * cw - 2, rh - 4), CornerRadius(6f))
                        val grip = left + it.len * cw - 8
                        drawLine(Black, Offset(grip, up + 7), Offset(grip, up + rh - 7), 3f)
                    }
                    box?.let { drawRect(Cerulean.copy(alpha = 0.3f), it.topLeft, it.size) }
                }
                clipRect(0f, top, keys, bottom) {
                    for (m in LOW..HIGH) {
                        drawRect(if (isBlack(m)) Black else Color(0xFFD9DEE4), Offset(0f, y(m)), Size(keys, rh - 1))
                        if (!isBlack(m) && (rh > 16.dp.toPx() || m % 12 == 0)) {
                            val label = measurer.measure(name(m), TextStyle(color = Color.DarkGray, fontSize = 10.sp))
                            drawText(label, topLeft = Offset(keys - label.size.width - 8, y(m) + (rh - label.size.height) / 2))
                        }
                    }
                }
                drawRect(Raised, Offset.Zero, Size(size.width, top))
                drawRect(Panel, Offset(0f, bottom), Size(size.width, velocity))
                clipRect(left = keys) {
                    if (showVelocity) notes.sortedBy { it in selected }.forEach {
                        val h = velocity * it.vel / 127f
                        drawRect(if (it in selected) Ice else Cerulean,
                            Offset(x(it.start.toFloat()) + 2, size.height - h), Size(6.dp.toPx(), h))
                    }
                    for (b in first / 16..last / 16) drawText(
                        measurer.measure("${b + 1}", TextStyle(color = Ice, fontSize = 11.sp)),
                        topLeft = Offset(x(b * 16f) + 8, 6.dp.toPx()))
                    val line = x(playhead)
                    drawLine(Color.White, Offset(line, 0f), Offset(line, size.height), 3f)
                    val handle = Path().apply {
                        moveTo(line - 10.dp.toPx(), 0f); lineTo(line + 10.dp.toPx(), 0f)
                        lineTo(line, 14.dp.toPx()); close()
                    }
                    drawPath(handle, Cerulean)
                }
            }
            if (selected.isNotEmpty() && box == null) SelectionBar(
                Modifier.align(Alignment.BottomCenter).padding(bottom = if (showVelocity) VEL else 0.dp))
        }
    }
}
