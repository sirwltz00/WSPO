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
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.input.pointer.PointerInputChange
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

data class Clip(val id: Int, val track: Int, val start: Int, val len: Int, val notes: List<Note>)

private val HEAD = 96.dp
private val LANE = 56.dp
private val STEP = 4.dp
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
    private var showVelocity by mutableStateOf(false)
    private var box by mutableStateOf<Rect?>(null)
    private var clipboard = listOf<Note>()
    private val undo = mutableStateListOf<List<Clip>>()
    private val redo = mutableStateListOf<List<Clip>>()
    private val clips = mutableStateListOf<Clip>()
    private var tracks by mutableIntStateOf(1)
    private var silent by mutableStateOf(setOf<Int>())
    private var editing by mutableStateOf<Int?>(null)
    private var chosen by mutableStateOf<Int?>(null)
    private var split by mutableFloatStateOf(0.65f)
    private var az by mutableFloatStateOf(1f)
    private var ax by mutableFloatStateOf(0f)
    private var ay by mutableFloatStateOf(0f)
    private var arrW = 0
    private var lastKey = 0
    private var lastTime = 0L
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
        val data = song().flatMap { listOf(it.midi, it.start, it.len, it.vel) }.toIntArray()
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
            if (playhead >= (song().maxOfOrNull { it.start + it.len } ?: 0)) playhead = 0f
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

    private val offset: Int get() = clips.firstOrNull { it.id == editing }?.start ?: 0

    private fun song() = clips.filter { it.track !in silent }.flatMap { c ->
        c.notes.filter { it.start < c.len }
            .map { it.copy(start = c.start + it.start, len = min(it.len, c.len - it.start)) }
    }

    private fun save() {
        val i = clips.indexOfFirst { it.id == editing }
        if (i >= 0 && clips[i].notes != notes.toList()) {
            val end = notes.maxOfOrNull { it.start + it.len } ?: 0
            clips[i] = clips[i].copy(notes = notes.toList(), len = max(clips[i].len, (end + 15) / 16 * 16))
        }
        val list = JSONArray()
        clips.forEach { c ->
            val n = JSONArray()
            c.notes.forEach { n.put(JSONArray().put(it.midi).put(it.start).put(it.len).put(it.vel)) }
            list.put(JSONObject().put("id", c.id).put("track", c.track).put("start", c.start)
                .put("len", c.len).put("notes", n))
        }
        val json = JSONObject().put("schema", 2).put("tempo", bpm).put("tracks", tracks)
            .put("muted", JSONArray(silent.toList())).put("clips", list)
        getPreferences(MODE_PRIVATE).edit().putString("project", json.toString()).apply()
    }

    private fun load() = runCatching {
        val json = JSONObject(getPreferences(MODE_PRIVATE).getString("project", "{}")!!)
        bpm = json.optInt("tempo", 120).coerceIn(40, 240)
        tracks = json.optInt("tracks", 1).coerceAtLeast(1)
        val m = json.optJSONArray("muted") ?: JSONArray()
        silent = (0 until m.length()).map { m.getInt(it) }.toSet()
        clips.clear()
        val saved = json.optJSONArray("clips")
        if (saved != null) {
            for (i in 0 until saved.length()) {
                val o = saved.getJSONObject(i)
                val n = o.getJSONArray("notes")
                val list = (0 until n.length()).map { k ->
                    val a = n.getJSONArray(k)
                    Note(a.getInt(0), a.getInt(1), a.getInt(2), a.getInt(3))
                }
                clips.add(Clip(o.getInt("id"), o.getInt("track"), o.getInt("start"), o.getInt("len"), list))
            }
        } else {
            val old = json.optJSONArray("notes") ?: JSONArray() // song from 0.4 or earlier
            val list = (0 until old.length()).map {
                val o = old.getJSONObject(it)
                Note(o.getInt("midi"), o.getInt("start"), o.getInt("len"), o.optInt("vel", 90))
            }
            val end = list.maxOfOrNull { it.start + it.len } ?: 0
            if (list.isNotEmpty()) clips.add(Clip(1, 0, 0, max(64, (end + 15) / 16 * 16), list))
        }
        Unit
    }.onFailure { status = "Saved project was unreadable" }

    private fun reload() {
        val c = clips.firstOrNull { it.id == editing }
        if (c == null) editing = null
        notes.clear()
        if (c != null) notes.addAll(c.notes)
        selected = setOf()
    }

    private fun arrange(change: () -> Unit) { snapshot(); change(); reload(); save() }

    private fun openClip(id: Int) {
        editing = id
        chosen = null
        box = null
        panX = 0f
        reload()
    }

    private fun addClip(track: Int, start: Int): Int {
        val id = (clips.maxOfOrNull { it.id } ?: 0) + 1
        arrange { clips.add(Clip(id, track, start, 16, emptyList())) }
        return id
    }

    private fun cut(c: Clip) {
        val at = playhead.toInt() - c.start
        if (at <= 0 || at >= c.len) { status = "Move the player line inside the clip"; return }
        val id = clips.maxOf { it.id } + 1
        arrange {
            clips[clips.indexOf(c)] = c.copy(len = at,
                notes = c.notes.filter { it.start < at }.map { it.copy(len = min(it.len, at - it.start)) })
            clips.add(Clip(id, c.track, c.start + at, c.len - at,
                c.notes.filter { it.start >= at }.map { it.copy(start = it.start - at) }))
        }
    }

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
        undo.add(clips.toList())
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

    private fun history(from: MutableList<List<Clip>>, to: MutableList<List<Clip>>) {
        if (from.isEmpty()) return
        halt()
        to.add(clips.toList())
        val restored = from.removeAt(from.lastIndex)
        clips.clear()
        clips.addAll(restored)
        chosen = null
        reload()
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
                playhead = offset + ((stepAt(x) / snap).roundToInt() * snap).coerceAtLeast(0).toFloat()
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
            val mode = classify(down)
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
        val x = (playhead - offset) * cw - panX
        if (editing != null && (x < 0 || x > view * 0.9f)) panX = max(0f, (playhead - offset) * cw - view * 0.1f)
        val sw = with(density) { STEP.toPx() } * az
        val wide = arrW - with(density) { HEAD.toPx() }
        val a = playhead * sw - ax
        if (a < 0 || a > wide * 0.9f) ax = max(0f, playhead * sw - wide * 0.1f)
    }

    private suspend fun AwaitPointerEventScope.classify(down: PointerInputChange): Int {
        var mode = 0 // 0 held, 1 tap, 2 drag, 3 two fingers
        withTimeoutOrNull(viewConfiguration.longPressTimeoutMillis) {
            while (mode == 0) {
                val e = awaitPointerEvent()
                val c = e.changes.firstOrNull { it.id == down.id }
                if (e.changes.count { it.pressed } > 1) mode = 3
                else if (c == null || !c.pressed) mode = 1
                else if ((c.position - down.position).getDistance() > viewConfiguration.touchSlop) mode = 2
            }
        }
        return mode
    }

    // one finger pans, two fingers pinch the timeline width
    private suspend fun AwaitPointerEventScope.arrangerMove() {
        do {
            val e = awaitPointerEvent()
            val p = e.changes.filter { it.pressed && it.previousPressed }
            if (p.isNotEmpty()) {
                var zoom = 1f
                if (p.size > 1) {
                    val now = abs(p[0].position.x - p[1].position.x)
                    val was = abs(p[0].previousPosition.x - p[1].previousPosition.x)
                    if (now > 40.dp.toPx() && was > 40.dp.toPx()) zoom = now / was
                }
                var mid = Offset.Zero
                var old = Offset.Zero
                p.forEach { mid += it.position / p.size.toFloat(); old += it.previousPosition / p.size.toFloat() }
                val nz = (az * zoom).coerceIn(0.3f, 6f)
                val left = HEAD.toPx()
                ax = max(0f, (ax + old.x - left) * nz / az - mid.x + left)
                ay = (ay + old.y - mid.y)
                    .coerceIn(0f, max(0f, tracks * LANE.toPx() - size.height + RULER.toPx()))
                az = nz
            }
            e.changes.forEach { it.consume() }
        } while (e.changes.any { it.pressed })
    }

    private suspend fun PointerInputScope.arrangerGestures() = awaitEachGesture {
        val down = awaitFirstDown()
        val pos = down.position
        val left = HEAD.toPx()
        val top = RULER.toPx()
        val lane = LANE.toPx()
        val sw = STEP.toPx() * az
        fun stepAt(x: Float) = (x - left + ax) / sw
        val row = floor((pos.y - top + ay) / lane).toInt()
        val step = stepAt(pos.x)
        if (pos.y < top) {
            val resume = playing
            halt()
            fun seek(x: Float) { playhead = ((stepAt(x) / 4).roundToInt() * 4).coerceAtLeast(0).toFloat() }
            seek(pos.x)
            drag(down.id) { it.consume(); seek(it.position.x) }
            if (resume) play()
            return@awaitEachGesture
        }
        val head = pos.x < left
        val hit = if (head) null
            else clips.lastOrNull { it.track == row && step >= it.start && step < it.start + it.len }
        val mode = classify(down)
        val key = hit?.id ?: if (head) -1000 - row else -1 - row
        val twice = mode == 1 && key == lastKey && down.uptimeMillis - lastTime < 400
        if (mode == 1) { lastKey = key; lastTime = down.uptimeMillis }
        if (mode == 3) arrangerMove()
        else if (hit != null) {
            if (mode == 1) {
                chosen = hit.id
                if (twice) openClip(hit.id)
            } else if (mode == 0) {
                arrange { clips.remove(hit) }
                chosen = null
            } else {
                val edge = left + (hit.start + hit.len) * sw - ax
                val resize = pos.x > edge - min(20.dp.toPx(), hit.len * sw * 0.4f)
                chosen = hit.id
                snapshot()
                val i = clips.indexOf(hit)
                drag(down.id) { c ->
                    c.consume()
                    val d = ((c.position.x - pos.x) / sw / 4).roundToInt() * 4
                    val t = (row + ((c.position.y - pos.y) / lane).roundToInt()).coerceIn(0, tracks - 1)
                    clips[i] = if (resize) hit.copy(len = (hit.len + d).coerceAtLeast(4))
                        else hit.copy(start = (hit.start + d).coerceAtLeast(0), track = t)
                }
                reload()
                save()
            }
        } else if (mode == 2) arrangerMove()
        else if (row >= 0 && row < tracks) {
            if (head) {
                if (mode == 0) {
                    halt()
                    silent = if (row in silent) silent - row else silent + row
                    save()
                } else if (twice) openClip(clips.firstOrNull { it.track == row }?.id ?: addClip(row, 0))
            } else if (mode == 1) {
                if (chosen != null) chosen = null
                else {
                    val id = addClip(row, floor(step / 16).toInt() * 16)
                    chosen = id
                    lastKey = id
                }
            }
        }
    }

    @Composable
    private fun Studio() {
        val density = LocalDensity.current
        var area by remember { mutableIntStateOf(1) }
        LaunchedEffect(Unit) {
            while (true) withFrameNanos { tick(density) }
        }
        Column(Modifier.background(Black).safeDrawingPadding()) {
            Column(Modifier.weight(1f).onSizeChanged { area = it.height }) {
                Arranger(Modifier.weight(if (editing == null) 1f else 1.001f - split))
                if (editing != null) {
                    RollHandle(area)
                    Editor(Modifier.weight(split))
                }
            }
            Text(status, color = Muted, fontSize = 10.sp, modifier = Modifier.padding(horizontal = 10.dp))
            BottomBar()
        }
    }

    @Composable
    private fun RollHandle(area: Int) {
        Row(
            Modifier.fillMaxWidth().background(Panel).pointerInput(area) {
                detectVerticalDragGestures(onDragEnd = {
                    if (split < 0.25f) { editing = null; split = 0.65f }
                }) { _, dy -> split = (split - dy / area).coerceIn(0.15f, 1f) }
            }.padding(horizontal = 8.dp, vertical = 2.dp),
            Arrangement.spacedBy(6.dp), Alignment.CenterVertically
        ) {
            Chip("Snap " + mapOf(1 to "1/16", 2 to "1/8", 4 to "1/4", 16 to "bar")[snap]) {
                snap = when (snap) { 1 -> 2; 2 -> 4; 4 -> 16; else -> 1 }
            }
            Chip("Velocity", showVelocity) { showVelocity = !showVelocity }
            Box(Modifier.weight(1f), Alignment.Center) {
                Box(Modifier.size(64.dp, 5.dp).background(Muted, RoundedCornerShape(3.dp)))
            }
            Chip("Close ▼") { editing = null }
        }
    }

    @Composable
    private fun ClipBar(modifier: Modifier) {
        val c = clips.firstOrNull { it.id == chosen } ?: return
        Row(
            modifier.padding(4.dp).background(Panel, RoundedCornerShape(8.dp))
                .border(1.dp, Cerulean, RoundedCornerShape(8.dp)).padding(4.dp),
            Arrangement.spacedBy(4.dp)
        ) {
            Chip("Edit") { openClip(c.id) }
            Chip("Cut at line") { cut(c) }
            Chip("Duplicate") {
                val id = clips.maxOf { it.id } + 1
                arrange { clips.add(c.copy(id = id, start = c.start + c.len)) }
                chosen = id
            }
            Chip("Delete") { arrange { clips.remove(c) }; chosen = null }
        }
    }

    @Composable
    private fun Arranger(modifier: Modifier) {
        val measurer = rememberTextMeasurer(64)
        Box(modifier) {
            Canvas(Modifier.fillMaxSize().onSizeChanged { arrW = it.width }.pointerInput(Unit) { arrangerGestures() }) {
                val left = HEAD.toPx()
                val top = RULER.toPx()
                val lane = LANE.toPx()
                val sw = STEP.toPx() * az
                fun x(step: Float) = left + step * sw - ax
                drawRect(Raised, Offset.Zero, Size(size.width, top))
                clipRect(top = top) {
                    for (t in 0 until tracks) drawRect(if (t % 2 == 0) Raised else Panel,
                        Offset(0f, top + t * lane - ay), Size(size.width, lane - 2))
                }
                clipRect(left = left) {
                    val first = (ax / (sw * 16)).toInt()
                    for (b in first..first + (size.width / (sw * 16)).toInt() + 1) {
                        drawLine(Line, Offset(x(b * 16f), 0f), Offset(x(b * 16f), size.height), 2f)
                        if (sw * 16 > 24.dp.toPx() || b % 4 == 0) drawText(
                            measurer.measure("${b + 1}", TextStyle(color = Ice, fontSize = 11.sp)),
                            topLeft = Offset(x(b * 16f) + 8, 6.dp.toPx()))
                    }
                }
                clipRect(left, top, size.width, size.height) {
                    clips.forEach { c ->
                        val at = Offset(x(c.start.toFloat()), top + c.track * lane - ay + 3)
                        val dim = Size(c.len * sw - 2, lane - 8)
                        drawRoundRect(Cerulean.copy(alpha = if (c.track in silent) 0.15f else 0.45f),
                            at, dim, CornerRadius(8f))
                        if (c.id == chosen) drawRoundRect(Ice, at, dim, CornerRadius(8f), style = Stroke(4f))
                        c.notes.forEach { n ->
                            if (n.start < c.len) drawRect(Ice,
                                Offset(at.x + n.start * sw, at.y + 4 + (HIGH - n.midi) * (dim.height - 10) / ROWS),
                                Size(max(2f, min(n.len, c.len - n.start) * sw - 1), 4f))
                        }
                        drawRect(Ice, Offset(at.x + dim.width - 8, at.y + 10), Size(3f, dim.height - 20))
                    }
                }
                clipRect(0f, top, left, size.height) {
                    for (t in 0 until tracks) {
                        val y = top + t * lane - ay
                        drawRect(Panel, Offset(0f, y), Size(left, lane - 2))
                        drawRect(Cerulean, Offset(0f, y), Size(4.dp.toPx(), lane - 2))
                        drawText(measurer.measure("Violin ${t + 1}" + if (t in silent) "\nMuted" else "",
                            TextStyle(color = Color.White, fontSize = 12.sp)),
                            topLeft = Offset(12.dp.toPx(), y + 8.dp.toPx()))
                    }
                }
                clipRect(left = left) {
                    val line = x(playhead)
                    drawLine(Color.White, Offset(line, 0f), Offset(line, size.height), 3f)
                    drawCircle(Cerulean, 8.dp.toPx(), Offset(line, 7.dp.toPx()))
                }
            }
            ClipBar(Modifier.align(Alignment.BottomCenter))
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
                .clickable(enabled = !isPlay || clips.any { it.notes.isNotEmpty() }) { if (isPlay) play() else stop() },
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
        Row(Modifier.fillMaxWidth().background(Panel).padding(horizontal = 8.dp, vertical = 6.dp),
            verticalAlignment = Alignment.CenterVertically) {
            Row(Modifier.weight(1f).horizontalScroll(rememberScrollState()),
                Arrangement.spacedBy(6.dp), Alignment.CenterVertically) {
                Text(position(playhead.toInt().coerceAtLeast(0)), color = Ice, fontSize = 18.sp,
                    modifier = Modifier.background(Black, RoundedCornerShape(6.dp)).padding(horizontal = 10.dp, vertical = 4.dp))
                Chip("−") { edit { bpm = (bpm - 5).coerceAtLeast(40) } }
                Text("$bpm BPM", fontSize = 13.sp)
                Chip("+") { edit { bpm = (bpm + 5).coerceAtMost(240) } }
            }
            Row(Modifier.padding(horizontal = 8.dp), Arrangement.spacedBy(6.dp)) {
                Transport(false)
                Transport(true)
            }
            Box(Modifier.weight(1f), Alignment.CenterEnd) {
                Row(Modifier.horizontalScroll(rememberScrollState()),
                    Arrangement.spacedBy(6.dp), Alignment.CenterVertically) {
                    Chip("Undo", enabled = undo.isNotEmpty()) { history(undo, redo) }
                    Chip("Redo", enabled = redo.isNotEmpty()) { history(redo, undo) }
                    Chip("+ Track") { tracks++; save() }
                    Chip("Export", enabled = clips.any { it.notes.isNotEmpty() }) { exporter.launch("WSPO.wav") }
                }
            }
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
                    val line = x(playhead - offset)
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
