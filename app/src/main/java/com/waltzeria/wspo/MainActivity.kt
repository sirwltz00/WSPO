package com.waltzeria.wspo

import android.media.*
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts.CreateDocument
import androidx.compose.foundation.*
import androidx.compose.foundation.gestures.detectTapGestures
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
    private var selected by mutableStateOf<Note?>(null)
    private var confirmClear by mutableStateOf(false)
    private var status by mutableStateOf("Ready")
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

    override fun onStop() { stop(); save(); super.onStop() }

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
                val size = wav.size - 44
                val t = AudioTrack.Builder()
                    .setAudioFormat(AudioFormat.Builder().setSampleRate(SR)
                        .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                        .setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).build())
                    .setTransferMode(AudioTrack.MODE_STATIC)
                    .setBufferSizeInBytes(size).build()
                t.write(wav, 44, size)
                t.play()
                track = t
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

    private fun replace(old: Note, new: Note) = edit {
        val i = notes.indexOf(old)
        if (i >= 0) { notes[i] = new; selected = new }
    }

    private fun room(n: Note) =
        (notes.filter { it.midi == n.midi && it.start > n.start }.minOfOrNull { it.start } ?: STEPS) - n.start

    private fun tapGrid(midi: Int, step: Int) {
        val hit = notes.firstOrNull { it.midi == midi && step >= it.start && step < it.start + it.len }
        when {
            hit == null -> edit {
                val n = Note(midi, step, 1)
                val added = n.copy(len = minOf(length, room(n)))
                notes.add(added)
                selected = added
            }
            hit == selected -> edit { notes.remove(hit); selected = null }
            else -> selected = hit
        }
    }

    @Composable
    private fun Studio() {
        Column(Modifier.background(Black).safeDrawingPadding()) {
            TopBar()
            Row(Modifier.weight(1f)) {
                Inspector()
                Editor(Modifier.weight(1f))
            }
            Text("$status  |  ${notes.size} notes  |  48 kHz stereo", color = Muted, fontSize = 10.sp,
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
                modifier = Modifier.background(Black, RoundedCornerShape(6.dp)).padding(horizontal = 14.dp, vertical = 4.dp))
            Chip("−") { edit { bpm = (bpm - 5).coerceAtLeast(40) } }
            Text("$bpm BPM", fontSize = 13.sp)
            Chip("+") { edit { bpm = (bpm + 5).coerceAtMost(240) } }
            Spacer(Modifier.width(6.dp))
            listOf(1 to "1/16", 2 to "1/8", 4 to "1/4", 8 to "1/2", 16 to "1/1").forEach { (steps, label) ->
                Chip(label, length == steps) { length = steps }
            }
            Spacer(Modifier.width(6.dp))
            Chip(if (confirmClear) "Confirm clear" else "Clear", confirmClear) {
                if (confirmClear) edit { notes.clear(); selected = null }
                confirmClear = !confirmClear
            }
            Chip("Export WAV", enabled = notes.isNotEmpty()) { exporter.launch("WSPO.wav") }
        }
    }

    @Composable
    private fun Stepper(label: String, value: Int, minus: () -> Unit, plus: () -> Unit) {
        Text(label, color = Muted, fontSize = 11.sp)
        Row(verticalAlignment = Alignment.CenterVertically) {
            Chip("−", onClick = minus)
            Text("$value", Modifier.weight(1f), textAlign = TextAlign.Center, fontSize = 13.sp)
            Chip("+", onClick = plus)
        }
    }

    @Composable
    private fun Inspector() {
        Column(
            Modifier.width(148.dp).fillMaxHeight().background(Panel)
                .verticalScroll(rememberScrollState()).padding(10.dp),
            Arrangement.spacedBy(6.dp)
        ) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Box(Modifier.size(4.dp, 32.dp).background(Cerulean))
                Column(Modifier.padding(start = 8.dp)) {
                    Text("Violin", fontSize = 15.sp, fontWeight = FontWeight.Bold)
                    Text("Physical model", color = Muted, fontSize = 10.sp)
                }
            }
            HorizontalDivider(color = Line)
            val n = selected
            if (n == null) {
                Text("Tap a note to edit it. Tap it again to delete.", color = Muted, fontSize = 11.sp)
            } else {
                Text("${name(n.midi)} at ${position(n.start)}", color = Ice, fontSize = 14.sp)
                Stepper("Length in 16ths", n.len,
                    { replace(n, n.copy(len = (n.len - 1).coerceAtLeast(1))) },
                    { replace(n, n.copy(len = (n.len + 1).coerceAtMost(room(n)))) })
                Stepper("Velocity", n.vel,
                    { replace(n, n.copy(vel = (n.vel - 8).coerceAtLeast(1))) },
                    { replace(n, n.copy(vel = (n.vel + 8).coerceAtMost(127))) })
                Chip("Delete note") { edit { notes.remove(n); selected = null } }
            }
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
            Row(Modifier.weight(1f).verticalScroll(v)) {
                Column {
                    for (m in HIGH downTo LOW) Box(
                        Modifier.size(KEYS, ROW).background(if (isBlack(m)) Black else Color(0xFFD9DEE4))
                            .border(0.5.dp, Line),
                        Alignment.CenterEnd
                    ) {
                        if (!isBlack(m)) Text(name(m), Modifier.padding(end = 4.dp),
                            color = if (m % 12 == 0) Color(0xFF00638A) else Color.DarkGray, fontSize = 10.sp)
                    }
                }
                Box(Modifier.weight(1f).horizontalScroll(h)) {
                    Canvas(Modifier.size(CELL * STEPS, ROW * ROWS).pointerInput(Unit) {
                        detectTapGestures { p ->
                            val s = (p.x * STEPS / size.width).toInt().coerceIn(0, STEPS - 1)
                            val r = (p.y * ROWS / size.height).toInt().coerceIn(0, ROWS - 1)
                            tapGrid(HIGH - r, s)
                        }
                    }) {
                        val cw = size.width / STEPS
                        val rh = size.height / ROWS
                        for (r in 0 until ROWS)
                            drawRect(if (isBlack(HIGH - r)) Panel else Raised, Offset(0f, r * rh), Size(size.width, rh - 1))
                        for (s in 0..STEPS) drawLine(
                            if (s % 16 == 0) Muted else if (s % 4 == 0) Line else Black,
                            Offset(s * cw, 0f), Offset(s * cw, size.height), if (s % 16 == 0) 2f else 1f)
                        notes.forEach {
                            drawRoundRect(if (it == selected) Ice else Cerulean,
                                Offset(it.start * cw + 1, (HIGH - it.midi) * rh + 2),
                                Size(it.len * cw - 2, rh - 4), CornerRadius(6f))
                        }
                        if (playhead >= 0) drawLine(Color.White, Offset(playhead * cw, 0f),
                            Offset(playhead * cw, size.height), 3f)
                    }
                }
            }
            Row(Modifier.height(56.dp).background(Panel)) {
                Box(Modifier.width(KEYS).fillMaxHeight(), Alignment.Center) {
                    Text("Velocity", color = Muted, fontSize = 10.sp)
                }
                Box(Modifier.weight(1f).horizontalScroll(h)) {
                    Canvas(Modifier.size(CELL * STEPS, 56.dp).pointerInput(Unit) {
                        detectTapGestures { p ->
                            val s = (p.x * STEPS / size.width).toInt()
                            val n = selected?.takeIf { it.start == s } ?: notes.firstOrNull { it.start == s }
                            if (n != null) replace(n, n.copy(vel = (127 * (1 - p.y / size.height)).toInt().coerceIn(1, 127)))
                        }
                    }) {
                        val cw = size.width / STEPS
                        notes.sortedBy { it == selected }.forEach {
                            val top = size.height * (1 - it.vel / 127f)
                            drawRect(if (it == selected) Ice else Cerulean, Offset(it.start * cw + 2, top),
                                Size(8.dp.toPx(), size.height - top))
                        }
                    }
                }
            }
        }
    }
}
