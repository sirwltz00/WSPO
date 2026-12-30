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
private const val STEPS = 64 // 4 bars of 16th notes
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

private fun name(m: Int) = listOf("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")[m % 12] + (m / 12 - 1)
private fun isBlack(m: Int) = m % 12 in listOf(1, 3, 6, 8, 10)
private fun position(s: Int) = "${s / 16 + 1}.${s / 4 % 4 + 1}.${s % 4 + 1}"

class MainActivity : ComponentActivity() {
    private external fun renderWav(notes: IntArray, bpm: Int, sr: Int): ByteArray

    private val notes = mutableStateListOf<Note>()
    private var bpm by mutableIntStateOf(120)
    private var length by mutableIntStateOf(4)
    private var playhead by mutableFloatStateOf(-1f)
    private var status by mutableStateOf("Ready")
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

    override fun onStop() { preview?.release(); preview = null; stop(); save(); super.onStop() }

    private fun render(done: (ByteArray) -> Unit) {
        val data = notes.flatMap { listOf(it.midi, it.start, it.len, it.vel) }.toIntArray()
        val tempo = bpm
        status = "Rendering…"
        thread {
            val result = runCatching { renderWav(data, tempo, SR) }
            runOnUiThread { result.fold(done) { status = "Render failed: ${it.message}" } }
        }
    }

    private fun play() {
        stop()
        val mine = request
        render { wav ->
            if (mine != request) return@render
            runCatching {
                preview?.release(); preview = null
                track = startTrack(wav)
                status = "Playing"
            }.onFailure { status = "Audio failed: ${it.message}. Press Play to retry." }
        }
    }

    private fun stop() {
        request++
        track?.release()
        track = null
        playhead = -1f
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
            val start = o.getInt("start").coerceIn(0, STEPS - 1)
            notes.add(Note(o.getInt("midi").coerceIn(55, 88), start,
                o.optInt("len", 4).coerceIn(1, STEPS - start), o.optInt("vel", 90).coerceIn(1, 127)))
        }
    }.onFailure { status = "Saved project was unreadable" }

    private fun edit(action: () -> Unit) { stop(); action(); save() }

    private fun startTrack(wav: ByteArray) = AudioTrack.Builder()
        .setAudioFormat(AudioFormat.Builder().setSampleRate(SR)
            .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
            .setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).build())
        .setTransferMode(AudioTrack.MODE_STATIC)
        .setBufferSizeInBytes(wav.size - 44).build()
        .also { it.write(wav, 44, wav.size - 44); it.play() }

    private fun audition(midi: Int) {
        if (track != null) return
        thread {
            val wav = renderWav(intArrayOf(midi, 0, 2, 90), 120, SR)
            runOnUiThread { runCatching { preview?.release(); preview = startTrack(wav) } }
        }
    }

    private fun snapshot() {
        stop()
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
        stop()
        to.add(notes.toList())
        put(emptyList(), from.removeAt(from.lastIndex))
        save()
    }

    private fun paste(step: Int, midi: Int) {
        if (clipboard.isEmpty()) return
        val ds = step / snap * snap - clipboard.minOf { it.start }
        val dm = midi - clipboard.maxOf { it.midi }
        val added = clipboard.map { it.copy(midi = it.midi + dm, start = it.start + ds) }
            .filter { it.midi >= LOW && it.start < STEPS }
            .map { it.copy(len = min(it.len, STEPS - it.start)) }
        snapshot(); put(added, notes.toList()); save()
    }

    private suspend fun PointerInputScope.gridGestures() = awaitEachGesture {
        val down = awaitFirstDown()
        val cw = size.width / STEPS.toFloat()
        val rh = size.height / ROWS.toFloat()
        val step = (down.position.x / cw).toInt().coerceIn(0, STEPS - 1)
        val midi = HIGH - (down.position.y / rh).toInt().coerceIn(0, ROWS - 1)
        val hit = notes.lastOrNull { it.midi == midi && step >= it.start && step < it.start + it.len }
        var end = 0 // 0 held, 1 lifted, 2 dragged
        withTimeoutOrNull(viewConfiguration.longPressTimeoutMillis) {
            while (end == 0) {
                val c = awaitPointerEvent().changes.firstOrNull { it.id == down.id }
                if (c == null || !c.pressed) end = 1
                else if ((c.position - down.position).getDistance() > viewConfiguration.touchSlop) end = 2
                if (hit != null) c?.consume()
            }
        }
        if (hit != null) {
            if (end == 1) {
                selected = setOf(hit); audition(hit.midi)
            } else if (end == 0) {
                selected = setOf(hit); transform { null } // hold a note to delete
            } else {
                val resize = down.position.x > (hit.start + hit.len) * cw - min(20.dp.toPx(), hit.len * cw * 0.4f)
                if (hit !in selected) selected = setOf(hit)
                val (picked, rest) = notes.partition { it in selected }
                snapshot()
                var newLength = hit.len
                var pitch = hit.midi
                drag(down.id) { c ->
                    c.consume()
                    var ds = ((c.position.x - down.position.x) / cw / snap).roundToInt() * snap
                    if (resize) {
                        newLength = (hit.len + ds).coerceIn(1, STEPS - hit.start)
                        put(picked.map { it.copy(len = (it.len + ds).coerceIn(1, STEPS - it.start)) }, rest)
                    } else {
                        ds = ds.coerceIn(-picked.minOf { it.start }, STEPS - picked.maxOf { it.start + it.len })
                        val dm = ((down.position.y - c.position.y) / rh).roundToInt()
                            .coerceIn(LOW - picked.minOf { it.midi }, HIGH - picked.maxOf { it.midi })
                        pitch = hit.midi + dm
                        put(picked.map { it.copy(midi = it.midi + dm, start = it.start + ds) }, rest)
                    }
                }
                if (resize) length = newLength
                save()
                audition(pitch)
            }
        } else if (end == 1) {
            if (selected.isNotEmpty()) selected = setOf()
            else {
                val start = step / snap * snap
                snapshot()
                put(listOf(Note(midi, start, min(length, STEPS - start))), notes.toList())
                selected = setOf()
                save()
                audition(midi)
            }
        } else if (end == 0) {
            status = "Drag to select, or lift to paste"
            val a = down.position
            drag(down.id) { c ->
                c.consume()
                val b = c.position
                box = Rect(min(a.x, b.x), min(a.y, b.y), max(a.x, b.x), max(a.y, b.y))
            }
            val r = box
            if (r == null || max(r.width, r.height) < viewConfiguration.touchSlop) paste(step, midi)
            else selected = notes.filter {
                r.overlaps(Rect(it.start * cw, (HIGH - it.midi) * rh, (it.start + it.len) * cw, (HIGH - it.midi + 1) * rh))
            }.toSet()
            box = null
        }
    }

    private suspend fun PointerInputScope.velocityGestures() = awaitEachGesture {
        val down = awaitFirstDown()
        down.consume()
        val width = size.width
        val height = size.height
        fun paint(x: Float, y: Float) {
            val s = (x * STEPS / width).toInt()
            val v = (127 * (1 - y / height)).toInt().coerceIn(1, 127)
            val only = notes.any { it.start == s && it in selected }
            for (i in notes.indices) {
                val n = notes[i]
                if (n.start == s && (!only || n in selected)) {
                    val updated = n.copy(vel = v)
                    if (n in selected) selected = selected - n + updated
                    notes[i] = updated
                }
            }
        }
        snapshot()
        paint(down.position.x, down.position.y)
        drag(down.id) { it.consume(); paint(it.position.x, it.position.y) }
        save()
    }

    @Composable
    private fun Studio() {
        Column(Modifier.background(Black).safeDrawingPadding()) {
            TopBar()
            Editor(Modifier.weight(1f))
            Text("$status  |  ${notes.size} notes", color = Muted, fontSize = 10.sp,
                modifier = Modifier.padding(horizontal = 10.dp))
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
        val lit = isPlay && playhead >= 0
        Box(
            Modifier.size(48.dp, 36.dp).clip(RoundedCornerShape(6.dp))
                .background(if (lit) Cerulean else Raised)
                .clickable(enabled = !isPlay || notes.isNotEmpty()) { if (isPlay) play() else stop() },
            Alignment.Center
        ) {
            Canvas(Modifier.size(13.dp)) {
                if (isPlay) {
                    val triangle = Path().apply {
                        moveTo(0f, 0f); lineTo(size.width, size.height / 2); lineTo(0f, size.height); close()
                    }
                    drawPath(triangle, if (lit) Black else Cerulean)
                } else drawRect(Color.White)
            }
        }
    }

    @Composable
    private fun TopBar() {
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
                transform { it.copy(start = min((it.start.toFloat() / snap).roundToInt() * snap, STEPS - it.len)) }
            }
            listOf("−1" to -1, "+1" to 1, "−Oct" to -12, "+Oct" to 12).forEach { (label, d) ->
                Chip(label) { transform { it.copy(midi = (it.midi + d).coerceIn(LOW, HIGH)) } }
            }
            Chip("✕") { selected = setOf() }
        }
    }

    @Composable
    private fun Editor(modifier: Modifier) {
        val h = rememberScrollState()
        val density = LocalDensity.current
        val v = rememberScrollState(with(density) { (ROW * (HIGH - 79)).roundToPx() })
        LaunchedEffect(Unit) {
            while (true) {
                withFrameNanos {
                    track?.let { t ->
                        val frame = t.playbackHeadPosition
                        if (frame >= t.bufferSizeInFrames) stop() else playhead = frame * bpm / (SR * 15f)
                    }
                }
                // follow the playhead
                if (playhead >= 0) h.scrollTo(with(density) { (CELL * playhead - 240.dp).roundToPx() }.coerceAtLeast(0))
            }
        }
        Column(modifier) {
            Row(Modifier.background(Raised)) {
                Spacer(Modifier.width(KEYS))
                Row(Modifier.weight(1f).horizontalScroll(h)) {
                    repeat(STEPS / 16) {
                        Text("${it + 1}", Modifier.width(CELL * 16).padding(start = 4.dp), color = Ice, fontSize = 11.sp)
                    }
                }
            }
            Box(Modifier.weight(1f)) {
            Row(Modifier.verticalScroll(v)) {
                Column {
                    for (m in HIGH downTo LOW) Box(
                        Modifier.size(KEYS, ROW).background(if (isBlack(m)) Black else Color(0xFFD9DEE4))
                            .border(0.5.dp, Line).clickable { audition(m) },
                        Alignment.CenterEnd
                    ) {
                        if (!isBlack(m)) Text(name(m), Modifier.padding(end = 4.dp),
                            color = if (m % 12 == 0) Color(0xFF00638A) else Color.DarkGray, fontSize = 10.sp)
                    }
                }
                Box(Modifier.weight(1f).horizontalScroll(h)) {
                    Canvas(Modifier.size(CELL * STEPS, ROW * ROWS).pointerInput(Unit) {
                        gridGestures()
                    }) {
                        val cw = size.width / STEPS
                        val rh = size.height / ROWS
                        for (r in 0 until ROWS)
                            drawRect(if (isBlack(HIGH - r)) Panel else Raised, Offset(0f, r * rh), Size(size.width, rh - 1))
                        for (s in 0..STEPS) drawLine(
                            if (s % 16 == 0) Muted else if (s % 4 == 0) Line else Black,
                            Offset(s * cw, 0f), Offset(s * cw, size.height), if (s % 16 == 0) 2f else 1f)
                        notes.forEach {
                            val x = it.start * cw
                            val y = (HIGH - it.midi) * rh
                            drawRoundRect(if (it in selected) Ice else Cerulean, Offset(x + 1, y + 2),
                                Size(it.len * cw - 2, rh - 4), CornerRadius(6f))
                            val grip = x + it.len * cw - 8
                            drawLine(Black, Offset(grip, y + 7), Offset(grip, y + rh - 7), 3f)
                        }
                        box?.let { drawRect(Cerulean.copy(alpha = 0.3f), it.topLeft, it.size) }
                        if (playhead >= 0) drawLine(Color.White, Offset(playhead * cw, 0f),
                            Offset(playhead * cw, size.height), 3f)
                    }
                }
            }
                if (selected.isNotEmpty() && box == null) SelectionBar(Modifier.align(Alignment.TopCenter))
            }
            if (showVelocity) Row(Modifier.height(64.dp).background(Panel)) {
                Box(Modifier.width(KEYS).fillMaxHeight(), Alignment.Center) {
                    Text("Velocity", color = Muted, fontSize = 10.sp)
                }
                Box(Modifier.weight(1f).horizontalScroll(h)) {
                    Canvas(Modifier.size(CELL * STEPS, 64.dp).pointerInput(Unit) { velocityGestures() }) {
                        val cw = size.width / STEPS
                        notes.sortedBy { it in selected }.forEach {
                            val top = size.height * (1 - it.vel / 127f)
                            drawRect(if (it in selected) Ice else Cerulean, Offset(it.start * cw + 2, top),
                                Size(8.dp.toPx(), size.height - top))
                        }
                    }
                }
            }
        }
    }
}
