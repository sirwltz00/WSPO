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
import androidx.compose.ui.input.pointer.PointerEventPass
import androidx.compose.ui.unit.IntOffset
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.CircleShape
import java.io.File
import android.net.Uri
import android.provider.OpenableColumns
import androidx.activity.compose.BackHandler
import androidx.activity.result.contract.ActivityResultContracts.OpenDocument
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.ui.graphics.SolidColor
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
import androidx.compose.ui.window.Dialog
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import org.json.JSONArray
import org.json.JSONObject
import kotlin.concurrent.thread

data class Note(val midi: Int, val start: Int, val len: Int, val vel: Int = 90, val art: Int = -1, val pan: Int = 64,
    val bend: List<Float> = emptyList(), val portamento: Int = -1, val effect: Int = 0, val vib: Int = 0)
// Articulation IDs deliberately retain the native bowed-string enum values; Vibrato and Tremolo
// are note effects now, not selectable articulations.
private val ART_OPTIONS = listOf(
    "Sustain" to 0, "Legato" to 1, "Staccato" to 3, "Spiccato" to 4, "Détaché" to 5,
    "Marcato" to 6, "Pizzicato" to 7, "Con sordino" to 8, "Trills" to 10, "Runs" to 11,
    "Col legno" to 12, "Sul ponticello" to 13, "Sul tasto" to 14
)
private val ART_CODES = mapOf(0 to "Su", 1 to "Le", 3 to "St", 4 to "Sp", 5 to "Dé", 6 to "Ma",
    7 to "Pz", 8 to "So", 10 to "Ti", 11 to "Ru", 12 to "CL", 13 to "SP", 14 to "ST")
private fun artName(id: Int) = ART_OPTIONS.firstOrNull { it.second == id }?.first ?: "Smart"
private val PORTAMENTO_OPTIONS = listOf("Auto" to -1, "Slow" to 0, "Medium" to 1, "Fast" to 2)
private val EFFECT_OPTIONS = listOf("None" to 0, "Vibrato" to 1, "Tremolo" to 2)
private val KNOBS = mapOf(0 to "Dynamics", 1 to "Expression", 4 to "Bow pressure", 5 to "Bow position",
    6 to "Brightness", 7 to "Reverb amount")
private val DEFAULTS = listOf(.7f, 1f, .4f, .5f, .5f, .5f, .6f, .25f)

data class Clip(val id: Int, val track: Int, val start: Int, val len: Int, val notes: List<Note>, val expr: Map<Int, Int> = emptyMap(),
    val dyn: Map<Int, Int> = emptyMap(), val linear: Set<Int> = emptySet())

private val KEY = 44.dp
// Same smooth cubic as the engine, so the drawn line is what is heard.
private fun curveAt(p: FloatArray, t: Float): Float {
    val n = p.size / 2
    if (n < 1) return 0f
    if (t <= p[0]) return p[1]
    if (t >= p[2 * n - 2]) return p[2 * n - 1]
    var i = 0
    while (i < n - 2 && p[2 * i + 2] < t) i++
    fun slope(j: Int): Float {
        if (j <= 0 || j >= n - 1) return 0f
        if ((p[2*j+1] - p[2*j-1]) * (p[2*j+3] - p[2*j+1]) <= 0f) return 0f
        return (p[2*j+3] - p[2*j-1]) / max(1e-4f, p[2*j+2] - p[2*j-2])
    }
    val h = max(1e-4f, p[2*i+2] - p[2*i])
    val u = (t - p[2*i]) / h
    val u2 = u * u
    val u3 = u2 * u
    return (2*u3 - 3*u2 + 1) * p[2*i+1] + (u3 - 2*u2 + u) * h * slope(i) +
        (3*u2 - 2*u3) * p[2*i+3] + (u3 - u2) * h * slope(i + 1)
}
// Curve control points (step to value). Smooth uses the same cubic as pitch bends.
private fun sampler(points: Map<Int, Int>, smooth: Boolean): (Int) -> Int {
    val p = points.entries.sortedBy { it.key }.flatMap { listOf(it.key.toFloat(), it.value.toFloat()) }.toFloatArray()
    return { step ->
        val j = (0 until p.size / 2).firstOrNull { p[2 * it] >= step }
        val v = if (p.isEmpty()) 96f else if (smooth) curveAt(p, step.toFloat())
            else if (j == null) p[p.size - 1] else if (j == 0) p[1]
            else p[2*j-1] + (p[2*j+1] - p[2*j-1]) * (step - p[2*j-2]) / (p[2*j] - p[2*j-2])
        v.roundToInt().coerceIn(0, 127)
    }
}
// Old projects painted one value per step, with 96 in the gaps: keep only the corners.
private fun corners(painted: Map<Int, Int>, len: Int): Map<Int, Int> {
    val v = IntArray(len) { painted[it] ?: 96 }
    return v.indices.filter { it == 0 || it == len - 1 || v[it] != v[it - 1] || v[it] != v[it + 1] }.associateWith { v[it] }
}
private fun splitCurve(points: Map<Int, Int>, at: Int, smooth: Boolean): Pair<Map<Int, Int>, Map<Int, Int>> {
    if (points.isEmpty()) return points to points
    val value = sampler(points, smooth)
    return points.filterKeys { it < at } + ((at - 1) to value(at - 1)) to
        points.filterKeys { it >= at }.mapKeys { it.key - at } + (0 to value(at))
}
private val Danger = Color(0xFF8E2530)
private val TrackColors = listOf(Color(0xFF009FD9), Color(0xFF00A7A0), Color(0xFF4C7DF0), Color(0xFF7A6FE0))
private val HEAD = 120.dp
private val LANE = 64.dp
private val STEP = 4.dp
private const val SR = 48000
private const val LOW = 24   // piano roll and keyboard span C1..C8
private const val HIGH = 108

// Display metadata for planned instruments. Implemented engines, names, categories, ranges, and native
// indexes are discovered from the generated C++ catalogue when the native library loads.
data class InstrumentSpec(
    val id: String,
    val name: String,
    val category: String,
    val low: Int,
    val high: Int,
    val engineIndex: Int = -1
) {
    val implemented: Boolean get() = engineIndex >= 0
    fun playable(midi: Int) = midi in low..high
    fun fold(midi: Int): Int { var m = midi; while (m < low) m += 12; while (m > high) m -= 12; return m }
}

// Entries for planned instruments remain selectable. The native registry overlays implementations;
// a newly implemented ID that is not listed here is appended automatically at runtime.
private val INSTRUMENT_CATALOG = listOf(
    InstrumentSpec("cello", "Cello", "Bowed strings", 24, 108),
    InstrumentSpec("double_bass", "Double Bass", "Bowed strings", 24, 108),
    InstrumentSpec("viola", "Viola", "Bowed strings", 24, 108),
    InstrumentSpec("violin", "Violin", "Bowed strings", 55, 100),

    InstrumentSpec("euphonium", "Euphonium", "Brass", 24, 108),
    InstrumentSpec("french_horn", "French Horn", "Brass", 24, 108),
    InstrumentSpec("trombone", "Trombone", "Brass", 24, 108),
    InstrumentSpec("trumpet", "Trumpet", "Brass", 24, 108),
    InstrumentSpec("tuba", "Tuba", "Brass", 24, 108),

    InstrumentSpec("electric_piano", "Electric Piano", "Keyboards", 24, 108),
    InstrumentSpec("organ", "Organ", "Keyboards", 24, 108),
    InstrumentSpec("piano", "Piano", "Keyboards", 24, 108),

    InstrumentSpec("bass_drum", "Bass Drum", "Percussions", 24, 108),
    InstrumentSpec("cymbals", "Cymbals", "Percussions", 24, 108),
    InstrumentSpec("mallets", "Mallets", "Percussions", 24, 108),
    InstrumentSpec("snare_drum", "Snare Drum", "Percussions", 24, 108),
    InstrumentSpec("timpani", "Timpani", "Percussions", 24, 108),

    InstrumentSpec("acoustic_guitar", "Acoustic Guitar", "Plucked strings", 24, 108),
    InstrumentSpec("bass_guitar", "Bass Guitar", "Plucked strings", 24, 108),
    InstrumentSpec("electric_guitar", "Electric Guitar", "Plucked strings", 24, 108),
    InstrumentSpec("harp", "Harp", "Plucked strings", 24, 108),

    InstrumentSpec("bassoon", "Bassoon", "Woodwinds", 24, 108),
    InstrumentSpec("clarinet", "Clarinet", "Woodwinds", 24, 108),
    InstrumentSpec("flute", "Flute", "Woodwinds", 24, 108),
    InstrumentSpec("oboe", "Oboe", "Woodwinds", 24, 108)
)
private val INSTRUMENT_CATEGORIES = listOf(
    "Bowed strings", "Brass", "Keyboards", "Percussions", "Plucked strings", "Woodwinds"
)
private val Off = Color(0xFF34373C)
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
    // Native code is the source of truth for which headers actually implement a synthesizer.
    private var nativeInstrumentSpecs by mutableStateOf<List<InstrumentSpec>>(emptyList())
    private val INSTRUMENTS: List<InstrumentSpec>
        get() {
            val nativeById = nativeInstrumentSpecs.associateBy { it.id }
            val known = INSTRUMENT_CATALOG.map { spec ->
                val native = nativeById[spec.id]
                spec.copy(
                    name = native?.name ?: spec.name,
                    category = native?.category ?: spec.category,
                    low = native?.low ?: spec.low,
                    high = native?.high ?: spec.high,
                    engineIndex = native?.engineIndex ?: -1
                )
            }
            val knownIds = INSTRUMENT_CATALOG.map { it.id }.toSet()
            return known + nativeInstrumentSpecs.filter { it.id !in knownIds }
        }
    private val instrumentCategories: List<String>
        get() = (INSTRUMENT_CATEGORIES + INSTRUMENTS.map { it.category }).distinct()

    private fun refreshNativeInstrumentCatalog() {
        nativeInstrumentSpecs = nativeInstrumentCatalog().mapNotNull { row ->
            val fields = row.split('\t')
            if (fields.size != 6) return@mapNotNull null
            runCatching {
                InstrumentSpec(
                    id = fields[0], name = fields[1], category = fields[2],
                    low = fields[3].toInt(), high = fields[4].toInt(),
                    engineIndex = fields[5].toInt()
                )
            }.getOrNull()
        }
    }

    private fun nativeTrackEngines(): IntArray {
        val count = maxOf(tracks, (clips.maxOfOrNull { it.track + 1 } ?: 0))
        return IntArray(count) { instrumentForTrack(it).engineIndex }
    }
    private external fun nativeInstrumentCatalog(): Array<String>
    private external fun renderWav(notes: IntArray, bpm: Int, sr: Int, knobs: FloatArray, bends: FloatArray, curve: IntArray, trackEngines: IntArray): ByteArray
    private external fun slurs(notes: IntArray, bpm: Int): IntArray
    private external fun autoBend(midi: Int, start: Int, len: Int, art: Int, bpm: Int, depth: Float, rate: Float, engineIndex: Int): FloatArray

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
    private var lane by mutableIntStateOf(0) // 1 velocity, 2 pan, 3 articulation
    private val valueLane: Boolean get() = lane == 1 || lane == 2 || lane == 4 || lane == 8
    private val instrumentTrackIds = mutableStateListOf<String>()
    private var selectedTrack by mutableIntStateOf(0)
    private fun instrumentForTrack(track: Int): InstrumentSpec {
        val id = instrumentTrackIds.getOrNull(track) ?: "violin"
        return INSTRUMENTS.firstOrNull { it.id == id } ?: INSTRUMENTS.first { it.id == "violin" }
    }
    private val instrument: InstrumentSpec
        get() = instrumentForTrack(clips.firstOrNull { it.id == editing }?.track ?: selectedTrack)
    private var showInstrumentPicker by mutableStateOf(false)
    private var floating by mutableStateOf(false)
    private var panelX by mutableFloatStateOf(120f)
    private var panelY by mutableFloatStateOf(10f)
    private var boxW = 0
    private var boxH = 0
    private var brush by mutableIntStateOf(-1) // -1 = Smart
    private var space by mutableIntStateOf(0)
    private var pitchTool by mutableIntStateOf(0) // 0 off, 1 draw, 2 points
    private val expr = mutableStateMapOf<Int, Int>()
    private val dyn = mutableStateMapOf<Int, Int>() // stored only until dynamic layers exist
    private val linear = mutableStateListOf<Int>() // curve lanes drawn with straight lines
    private var showRack by mutableStateOf(false)
    private var showKeys by mutableStateOf(false)
    private val knobs = mutableStateListOf<Float>().apply { addAll(DEFAULTS) }
    private var box by mutableStateOf<Rect?>(null)
    private var clipboard = listOf<Note>()
    private val undo = mutableStateListOf<List<Clip>>()
    private val redo = mutableStateListOf<List<Clip>>()
    private val clips = mutableStateListOf<Clip>()
    private var tracks by mutableIntStateOf(0)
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

    private var name by mutableStateOf("Untitled")
    private var home by mutableStateOf(false)
    private var stamp by mutableIntStateOf(0)
    private var outgoing: File? = null

    private val importer = registerForActivityResult(OpenDocument()) { uri -> if (uri != null) receive(uri) }

    private val copier = registerForActivityResult(CreateDocument("application/octet-stream")) { uri ->
        val f = outgoing
        if (uri != null && f != null) status = runCatching {
            contentResolver.openOutputStream(uri, "wt")!!.use { it.write(f.readBytes()) }
        }.fold({ "Copied ${f.name}" }, { "Copy failed: ${it.message}" })
    }

    // Android/data/com.waltzeria.wspo/files/<sub>
    private fun dir(sub: String) = File(getExternalFilesDir(null) ?: filesDir, sub).apply { mkdirs() }

    private fun unique(base: String): String {
        var n = base
        var i = 2
        while (File(dir("Projects"), "$n.po").exists()) n = "$base ${i++}"
        return n
    }

    private fun reset(newName: String) {
        halt()
        name = newName
        editing = null; chosen = null; selected = setOf()
        notes.clear(); expr.clear(); dyn.clear(); linear.clear(); clips.clear(); undo.clear(); redo.clear()
        trackSound.clear(); shown = 0; silent = setOf(); tracks = 0; instrumentTrackIds.clear(); selectedTrack = 0; bpm = 120
        DEFAULTS.forEachIndexed { i, d -> knobs[i] = d }
        space = 0; pitchTool = 0
        playhead = 0f; ax = 0f; ay = 0f
        showRack = false; showKeys = false; showInstrumentPicker = false
        home = false
    }

    private fun openProject(f: File) {
        if (runCatching { JSONObject(f.readText()).getJSONArray("clips") }.isFailure) {
            status = "${f.name} is not a WSPO project"
            return
        }
        reset(f.nameWithoutExtension)
        load()
        save()
        status = "Opened ${f.name}"
    }

    private fun saveAs(wanted: String) {
        val clean = wanted.trim().map { if (it.isLetterOrDigit() || it in " -_") it else '_' }.joinToString("")
        if (clean.isNotEmpty() && clean != name) name = unique(clean)
        status = "Saved"
        save()
    }

    private fun openMidi(f: File) {
        runCatching {
            val (tempo, parts) = readMidi(f.readBytes())
            require(parts.isNotEmpty()) { "no notes found" }
            reset(unique(f.nameWithoutExtension))
            if (tempo > 0) bpm = tempo.coerceIn(40, 240)
            tracks = parts.size
            instrumentTrackIds.clear()
            repeat(tracks) { instrumentTrackIds.add("violin") }
            selectedTrack = 0
            parts.forEachIndexed { i, part ->
                val end = part.maxOf { it.start + it.len }
                clips.add(Clip(i + 1, i, 0, (end + 15) / 16 * 16, part.distinctBy { it.midi to it.start }))
            }
            status = "Imported ${f.name}"
            save()
        }.onFailure { status = "MIDI import failed: ${it.message}" }
    }

    // Standard MIDI file -> tempo and one note list per track and channel, snapped to 16ths.
    private fun readMidi(d: ByteArray): Pair<Int, List<List<Note>>> {
        require(d.size > 14 && String(d, 0, 4) == "MThd") { "not a MIDI file" }
        var p = 4
        fun u8() = d[p++].toInt() and 255
        fun num(n: Int): Int { var v = 0; repeat(n) { v = (v shl 8) or u8() }; return v }
        fun vlq(): Int { var v = 0; do { val b = u8(); v = (v shl 7) or (b and 127) } while (b and 128 != 0); return v }
        val head = num(4)
        num(4)
        val division = num(2)
        require(division in 1..0x7FFF) { "unsupported MIDI timing" }
        p = 8 + head
        var tempo = 0
        var track = 0
        val parts = mutableMapOf<Int, MutableList<Note>>()
        while (p + 8 <= d.size) {
            val id = String(d, p, 4)
            p += 4
            val length = num(4)
            val end = min(d.size, p + length)
            if (id != "MTrk") { p = end; continue }
            var tick = 0L
            var running = 0
            val held = mutableMapOf<Int, Pair<Long, Int>>()
            while (p < end) {
                tick += vlq()
                var b = u8()
                if (b < 128) { p--; b = running }
                if (b == 0xFF) {
                    val type = u8()
                    val n = vlq()
                    if (type == 0x51 && n == 3 && tempo == 0) tempo = 60_000_000 / max(1, num(3)) else p += n
                } else if (b == 0xF0 || b == 0xF7) {
                    val n = vlq()
                    p += n
                } else {
                    running = b
                    val kind = b and 0xF0
                    val channel = b and 15
                    val key = u8()
                    val vel = if (kind == 0xC0 || kind == 0xD0) 0 else u8()
                    if ((kind == 0x90 || kind == 0x80) && channel != 9) {
                        held.remove(channel * 128 + key)?.let { (from, v) ->
                            val start = (from * 4.0 / division).roundToInt()
                            val len = max(1, (tick * 4.0 / division).roundToInt() - start)
                            val m = instrument.fold(key)
                            parts.getOrPut(track * 16 + channel) { mutableListOf() }.add(Note(m, start, len, v))
                        }
                        if (kind == 0x90 && vel > 0) held[channel * 128 + key] = tick to vel
                    }
                }
            }
            p = end
            track++
        }
        return tempo to parts.values.toList()
    }

    private fun receive(uri: Uri) {
        runCatching {
            var label = "import"
            contentResolver.query(uri, null, null, null, null)?.use { c ->
                if (c.moveToFirst()) label = c.getString(c.getColumnIndexOrThrow(OpenableColumns.DISPLAY_NAME))
            }
            val bytes = contentResolver.openInputStream(uri)!!.use { it.readBytes() }
            val midi = bytes.size > 4 && String(bytes, 0, 4) == "MThd"
            val base = File(label).nameWithoutExtension
            val target = if (midi) File(dir("MIDI"), "$base.mid") else File(dir("Projects"), "${unique(base)}.po")
            target.writeBytes(bytes)
            stamp++
            if (midi) openMidi(target) else openProject(target)
        }.onFailure { status = "Import failed: ${it.message}" }
    }

    private fun exportWav() {
        render { wav ->
            val hasPlaceholders = clips.any { !instrumentForTrack(it.track).implemented && it.notes.isNotEmpty() }
            status = runCatching { File(dir("Exports"), "$name.wav").writeBytes(wav) }
                .fold({ "$name.wav saved in Files, under Exports" + if (hasPlaceholders) " (coming-soon tracks skipped)" else "" },
                    { "Export failed: ${it.message}" })
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        System.loadLibrary("wspo")
        refreshNativeInstrumentCatalog()
        name = getPreferences(MODE_PRIVATE).getString("name", "Untitled")!!
        load()
        hideBars()
        panY = (HIGH - 84) * 24 * resources.displayMetrics.density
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

    override fun onStop() { stopLive(); preview?.release(); preview = null; halt(); save(); super.onStop() }

    private fun render(done: (ByteArray) -> Unit) {
        val live = clips.filter { it.track !in silent }.sortedBy { it.start }
        val sounding = live.filter { instrumentForTrack(it.track).implemented }.flatMap { c ->
            val spec = instrumentForTrack(c.track)
            c.notes.filter { it.start < c.len && spec.playable(it.midi) }.map { c to it }
        }
        val data = sounding.flatMap { (c, n) ->
            listOf(n.midi, c.start + n.start, min(n.len, c.len - n.start), n.vel, n.art, n.pan, c.track, n.portamento, wireEffect(n))
        }.toIntArray()
        val bends = sounding.flatMap { (_, n) -> listOf((n.bend.size / 2).toFloat()) + n.bend }.toFloatArray()
        val curve = live.filter { instrumentForTrack(it.track).implemented && it.expr.isNotEmpty() }.flatMap { c ->
            val value = sampler(c.expr, 4 !in c.linear)
            (0 until c.len).flatMap { listOf(c.track, c.start + it, value(it)) }
        }.toIntArray()
        val sound = liveKnobs() + (0 until tracks).flatMap { wire(soundOf(it)).toList() }.toFloatArray()
        val tempo = bpm
        val hasPlaceholders = live.any { !instrumentForTrack(it.track).implemented && it.notes.isNotEmpty() }
        status = if (hasPlaceholders) "Rendering… (coming-soon instruments are skipped)" else "Rendering…"
        val trackEngines = nativeTrackEngines()
        thread {
            val result = runCatching { renderWav(data, tempo, SR, sound, bends, curve, trackEngines) }
            runOnUiThread { result.fold(done) { halt(); status = "Render failed: ${it.message}" } }
        }
    }

    private var swap = java.util.concurrent.atomic.AtomicReference<ByteArray?>()
    private var refreshing = false
    private var stale = false

    // Playback is pre-rendered: re-render in the background, then the writer crossfades to it.
    private fun refreshPlayback() {
        if (!playing) return
        if (refreshing || track == null) { stale = true; return }
        refreshing = true; stale = false
        val mine = request
        render { wav ->
            if (mine != request) return@render
            refreshing = false
            frames = (wav.size - 44) / 4 - startFrame
            swap.set(wav)
            status = "Playing"
            if (stale) refreshPlayback()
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
                swap = java.util.concurrent.atomic.AtomicReference()
                track = startTrack(wav, 44 + startFrame * 4, swap)
                if (stale) refreshPlayback()
                val hasPlaceholders = clips.any { !instrumentForTrack(it.track).implemented && it.notes.isNotEmpty() }
                status = if (hasPlaceholders) "Playing • coming-soon instruments are silent" else "Playing"
            }.onFailure { playing = false; status = "Audio failed: ${it.message}" }
        }
    }

    private fun halt() {
        request++
        playing = false
        refreshing = false; stale = false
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
        if (i >= 0 && (clips[i].notes != notes.toList() || clips[i].expr != expr.toMap() ||
            clips[i].dyn != dyn.toMap() || clips[i].linear != linear.toSet())) {
            val end = notes.maxOfOrNull { it.start + it.len } ?: 0
            clips[i] = clips[i].copy(notes = notes.toList(), expr = expr.toMap(), dyn = dyn.toMap(), linear = linear.toSet(), len = max(clips[i].len, (end + 15) / 16 * 16))
        }
        val list = JSONArray()
        clips.forEach { c ->
            val n = JSONArray()
            c.notes.forEach { n.put(JSONArray().put(it.midi).put(it.start).put(it.len).put(it.vel).put(it.art).put(it.pan)
                .put(JSONArray(it.bend)).put(it.portamento).put(it.effect).put(it.vib)) }
            list.put(JSONObject().put("id", c.id).put("track", c.track).put("start", c.start)
                .put("len", c.len).put("notes", n)
                .put("expr", JSONArray(c.expr.flatMap { listOf(it.key, it.value) }))
                .put("dyn", JSONArray(c.dyn.flatMap { listOf(it.key, it.value) })).put("linear", JSONArray(c.linear.toList())))
        }
        val json = JSONObject().put("schema", 4).put("tempo", bpm).put("tracks", tracks)
            .put("instrumentTracks", JSONArray(instrumentTrackIds.toList()))
            .put("muted", JSONArray(silent.toList())).put("instrument", instrument.id)
            .put("soundSchema", 2).put("violin", JSONArray(knobs.map { it.toDouble() }))
            .put("space", space).put("clips", list)
            .put("trackSound", JSONArray((0 until tracks).map { t -> JSONArray(soundOf(t).map { it.toDouble() }) }))
        runCatching {
            val tmp = File(dir("Projects"), "$name.tmp")
            tmp.writeText(json.toString())
            check(tmp.renameTo(File(dir("Projects"), "$name.po")))
        }.onFailure { status = "Save failed: ${it.message}" }
        getPreferences(MODE_PRIVATE).edit().putString("name", name).apply()
        refreshPlayback()
    }

    private fun load() = runCatching {
        val file = File(dir("Projects"), "$name.po")
        val json = JSONObject(if (file.exists()) file.readText() else "{}")
        bpm = json.optInt("tempo", 120).coerceIn(40, 240)
        tracks = json.optInt("tracks", if (json.has("clips") || json.has("notes")) 1 else 0).coerceAtLeast(0)
        instrumentTrackIds.clear()
        val savedInstruments = json.optJSONArray("instrumentTracks")
        if (savedInstruments != null) {
            for (i in 0 until savedInstruments.length()) {
                val id = savedInstruments.optString(i, "violin")
                instrumentTrackIds.add(if (INSTRUMENTS.any { it.id == id }) id else "violin")
            }
        }
        while (instrumentTrackIds.size < tracks) instrumentTrackIds.add("violin")
        if (instrumentTrackIds.size > tracks) tracks = instrumentTrackIds.size
        selectedTrack = 0
        space = json.optInt("space", 0)
        val sound = json.optJSONArray("violin")
        if (json.optInt("soundSchema", 1) >= 2) {
            DEFAULTS.forEachIndexed { i, d -> knobs[i] = (sound?.optDouble(i, d.toDouble()) ?: d.toDouble()).toFloat() }
        } else {
            // Older projects stored global controls as [dyn, expr, vib depth, vib speed,
            // pressure, position, brightness, portamento, reverb]. Skip portamento.
            for (i in 0..6) knobs[i] = (sound?.optDouble(i, DEFAULTS[i].toDouble()) ?: DEFAULTS[i].toDouble()).toFloat()
            knobs[7] = (sound?.optDouble(8, DEFAULTS[7].toDouble()) ?: DEFAULTS[7].toDouble()).toFloat()
        }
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
                    val b = a.optJSONArray(6) ?: JSONArray()
                    val oldArt = a.optInt(4, -1)
                    val migratedArt = if (oldArt == 2 || oldArt == 9) 0 else oldArt
                    val legacyEffect = when (oldArt) { 2 -> 1; 9 -> 2; else -> 0 }
                    Note(a.getInt(0), a.getInt(1), a.getInt(2), a.getInt(3), migratedArt, a.optInt(5, 64),
                        (0 until b.length()).map { b.getDouble(it).toFloat() }, a.optInt(7, -1), a.optInt(8, legacyEffect), a.optInt(9, 0))
                }
                fun points(key: String) = (o.optJSONArray(key) ?: JSONArray()).let { x ->
                    (0 until x.length() / 2).associate { x.getInt(2 * it) to x.getInt(2 * it + 1) } }
                val marks = o.optJSONArray("linear")
                var curve = points("expr")
                if (marks == null && curve.isNotEmpty()) curve = corners(curve, o.getInt("len"))
                val straight = marks?.let { m -> (0 until m.length()).map { m.getInt(it) }.toSet() }
                    ?: if (curve.isEmpty()) emptySet() else setOf(4)
                clips.add(Clip(o.getInt("id"), o.getInt("track"), o.getInt("start"), o.getInt("len"), list,
                    curve, points("dyn"), straight))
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
        trackSound.clear()
        json.optJSONArray("trackSound")?.let { all ->
            for (t in 0 until all.length()) all.optJSONArray(t)?.let { a ->
                trackSound[t] = FloatArray(knobs.size) { a.optDouble(it, knobs[it].toDouble()).toFloat() } }
        }
        shown = selectedTrack
        trackSound[shown]?.let { v -> for (k in 0..6) knobs[k] = v[k] }
        (0 until tracks).forEach { soundOf(it) } // older projects: every track starts from the shared knobs
        Unit
    }.onFailure { status = "Saved project was unreadable" }

    private fun reload() {
        val c = clips.firstOrNull { it.id == editing }
        if (c == null) editing = null
        notes.clear()
        if (c != null) notes.addAll(c.notes)
        expr.clear()
        if (c != null) expr.putAll(c.expr)
        dyn.clear(); linear.clear()
        if (c != null) { dyn.putAll(c.dyn); linear.addAll(c.linear) }
        selected = setOf()
    }

    private fun arrange(change: () -> Unit) { snapshot(); change(); reload(); save() }

    private fun openClip(id: Int) {
        editing = id
        selectedTrack = clips.firstOrNull { it.id == id }?.track ?: selectedTrack
        chosen = null
        box = null
        panX = 0f
        reload()
    }

    private fun addClip(track: Int, start: Int): Int {
        selectedTrack = track
        val id = (clips.maxOfOrNull { it.id } ?: 0) + 1
        arrange { clips.add(Clip(id, track, start, 16, emptyList())) }
        return id
    }

    private fun cut(c: Clip) {
        val at = playhead.toInt() - c.start
        if (at <= 0 || at >= c.len) { status = "Move the player line inside the clip"; return }
        val id = clips.maxOf { it.id } + 1
        val e = splitCurve(c.expr, at, 4 !in c.linear)
        val d = splitCurve(c.dyn, at, 8 !in c.linear)
        arrange {
            clips[clips.indexOf(c)] = c.copy(len = at, expr = e.first, dyn = d.first,
                notes = c.notes.filter { it.start < at }.map { it.copy(len = min(it.len, at - it.start)) })
            clips.add(Clip(id, c.track, c.start + at, c.len - at,
                c.notes.filter { it.start >= at }.map { it.copy(start = it.start - at) },
                e.second, d.second, c.linear))
        }
    }

    private fun edit(action: () -> Unit) { halt(); action(); save() }

    private fun addInstrumentTrack(spec: InstrumentSpec) {
        instrumentTrackIds.add(spec.id)
        tracks = instrumentTrackIds.size
        selectedTrack = tracks - 1
        editing = null
        chosen = null
        selected = setOf()
        status = if (spec.implemented) "Added ${spec.name} track" else "Added ${spec.name} track • instrument coming soon"
        save()
    }

    private fun newTrack() = AudioTrack.Builder()
        .setAudioFormat(AudioFormat.Builder().setSampleRate(SR)
            .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
            .setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).build())
        .setBufferSizeInBytes(2 * AudioTrack.getMinBufferSize(SR,
            AudioFormat.CHANNEL_OUT_STEREO, AudioFormat.ENCODING_PCM_16BIT))
        .build()

    // Streamed, so song length is not limited by one static audio buffer.
    private fun startTrack(wav: ByteArray, from: Int, next: java.util.concurrent.atomic.AtomicReference<ByteArray?> = java.util.concurrent.atomic.AtomicReference()): AudioTrack {
        val t = newTrack()
        t.play()
        thread {
            runCatching {
                var cur = wav
                var at = from
                while (at < cur.size) {
                    var n = min(8192, cur.size - at)
                    val fresh = next.getAndSet(null)
                    var block: ByteArray? = null
                    if (fresh != null && fresh.size > at) {
                        n = min(n, fresh.size - at)
                        block = crossfade(cur, fresh, at, n)
                        cur = fresh
                    }
                    val wrote = if (block != null) t.write(block, 0, n) else t.write(cur, at, n)
                    if (wrote <= 0) break
                    at += wrote
                }
            }
        }
        return t
    }

    // Linear fade over one block of 16-bit stereo, at the same position in both renders.
    private fun crossfade(a: ByteArray, b: ByteArray, at: Int, n: Int): ByteArray {
        fun shorts(d: ByteArray, from: Int) = java.nio.ByteBuffer.wrap(d, from, n)
            .order(java.nio.ByteOrder.LITTLE_ENDIAN).asShortBuffer()
        val out = ByteArray(n)
        val x = shorts(a, at); val y = shorts(b, at); val z = shorts(out, 0)
        for (i in 0 until n / 2) {
            val k = (i / 2) / (n / 4f)
            z.put(i, (x.get(i) + (y.get(i) - x.get(i)) * k).toInt().toShort())
        }
        return out
    }

    private fun audition(midi: Int) {
        if (!instrument.implemented) {
            status = "${instrument.name} is listed, but its sound engine is coming soon"
            return
        }
        if (track != null) return
        thread {
            val wav = renderWav(intArrayOf(midi, 0, 4, 90, brush, 64, 0, -1, 0), 120, SR,
                liveKnobs(), FloatArray(1), IntArray(0), intArrayOf(instrument.engineIndex))
            runOnUiThread { runCatching { preview?.release(); preview = startTrack(wav, 44) } }
        }
    }

    private fun snapshot() { pushUndo() }

    private fun pushUndo() {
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
            .filter { instrument.playable(it.midi) }
        snapshot(); put(added, notes.toList()); save()
    }

    private fun Density.cw() = CELL.toPx() * zx
    private fun Density.rh() = ROW.toPx() * zy
    private val bars: Int get() = max(4, (notes.maxOfOrNull { it.start + it.len } ?: 0) / 16 + 3)

    private fun AwaitPointerEventScope.clampPan() {
        val velocity = if (valueLane) VEL.toPx() else 0f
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

    private fun bendOf(n: Note): FloatArray =
        if (n.bend.isEmpty()) {
            val bendArt = if (n.effect == 1 && n.art != 7 && n.art != 12) 2 else n.art
            autoBend(n.midi, n.start + offset, n.len, bendArt, bpm,
                if (bendArt == 2) knobs[2] else 0f, knobs[3], instrument.engineIndex)
        } else n.bend.toFloatArray()

    private fun slurInfo() =
        slurs(notes.flatMap { listOf(it.midi, it.start, it.len, it.vel, it.art, 64, 0, it.portamento, it.effect) }.toIntArray(), bpm)

    private suspend fun AwaitPointerEventScope.pitchGesture(down: PointerInputChange) {
        val keys = KEYS.toPx()
        val top = RULER.toPx()
        val cw = cw()
        val rh = rh()
        val pos = down.position
        val step = (pos.x - keys + panX) / cw
        fun center(n: Note) = top + (HIGH - n.midi) * rh - panY + rh / 2
        val target = notes.filter { step >= it.start && step < it.start + it.len && abs(center(it) - pos.y) < rh * 1.5f }
            .minByOrNull { abs(center(it) - pos.y) }
        val mode = classify(down)
        if (mode == 3) { pinch(); return }
        if (target == null) { if (mode == 2) pan(down.id); return }
        selected = setOf(target)
        val width = target.len * cw
        val left = keys + target.start * cw - panX
        fun time(x: Float) = ((x - left) / width).coerceIn(0f, 1f)
        fun cents(y: Float) = ((center(target) - y) / rh * 100f).coerceIn(-200f, 200f)
        val base = bendOf(target.copy(art = slurInfo()[notes.size + notes.indexOf(target)])).toList().chunked(2).map { it[0] to it[1] }
        var current: Note = target
        fun apply(points: List<Pair<Float, Float>>) {
            val updated = current.copy(bend = points.sortedBy { it.first }.flatMap { listOf(it.first, it.second) })
            val i = notes.indexOf(current)
            if (i >= 0) notes[i] = updated
            current = updated
            selected = setOf(updated)
        }
        fun distance(i: Int) = hypot(left + base[i].first * width - pos.x, center(target) - base[i].second / 100f * rh - pos.y)
        val hit = base.indices.minByOrNull { distance(it) }?.takeIf { distance(it) < 24.dp.toPx() }
        if (pitchTool == 1 && mode == 2) { // freehand
            snapshot()
            val stroke = mutableListOf(time(pos.x) to cents(pos.y))
            drag(down.id) { c ->
                c.consume()
                val next = time(c.position.x) to cents(c.position.y)
                if (abs(next.first - stroke.last().first) * width > 6.dp.toPx()) stroke.add(next)
                val low = stroke.minOf { it.first }
                val high = stroke.maxOf { it.first }
                apply(base.filter { it.first < low || it.first > high } + stroke)
            }
            save()
        } else if (pitchTool == 2) {
            if (mode == 0 && hit != null && base.size > 2) {
                snapshot(); apply(base.filterIndexed { i, _ -> i != hit }); save()
            } else if (mode == 1 && hit == null) {
                snapshot(); apply(base + (time(pos.x) to cents(pos.y))); save()
            } else if (mode == 2 && hit != null) {
                snapshot()
                drag(down.id) { c ->
                    c.consume()
                    apply(base.filterIndexed { i, _ -> i != hit } + (time(c.position.x) to cents(c.position.y)))
                }
                save()
            }
        }
    }

    private suspend fun PointerInputScope.editorGestures() = awaitEachGesture {
        val down = awaitFirstDown()
        val pos = down.position
        val keys = KEYS.toPx()
        val top = RULER.toPx()
        val cw = cw()
        val rh = rh()
        val velocity = if (valueLane) VEL.toPx() else 0f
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
            if (lane == 4 || lane == 8) { // curve: drag adds or moves a point, tap on a point removes it
                if (pos.x < keys) return@awaitEachGesture
                val map = if (lane == 4) expr else dyn
                val end = (clips.firstOrNull { it.id == editing }?.len ?: 16) - 1
                fun stepNear(x: Float) = stepAt(x).roundToInt().coerceIn(0, end)
                fun value(y: Float) = (127 * (1 - (y - bottom) / velocity)).roundToInt().coerceIn(0, 127)
                fun gap(s: Int) = hypot(keys + s * cw - panX - pos.x, bottom + velocity * (1 - map.getValue(s) / 127f) - pos.y)
                val hit = map.keys.minByOrNull { gap(it) }?.takeIf { gap(it) <= 18.dp.toPx() }
                pushUndo()
                var at = hit ?: stepNear(pos.x)
                if (hit == null) map[at] = value(pos.y)
                var moved = false
                drag(down.id) {
                    it.consume()
                    moved = moved || (it.position - pos).getDistance() > viewConfiguration.touchSlop
                    if (moved) {
                        val to = stepNear(it.position.x)
                        if (to != at && to !in map) { map.remove(at); at = to }
                        map[at] = value(it.position.y)
                    }
                }
                if (hit != null && !moved) map.remove(at)
                save()
                return@awaitEachGesture
            }
            fun paint(x: Float, y: Float) {
                val at = floor(stepAt(x)).toInt()
                val v = (127 * (1 - (y - bottom) / velocity)).toInt().coerceIn(1, 127)
                val only = notes.any { it.start == at && it in selected }
                for (i in notes.indices) {
                    val n = notes[i]
                    if (n.start == at && (!only || n in selected)) {
                        val updated = if (lane == 2) n.copy(pan = v) else n.copy(vel = v)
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
            if (pitchTool > 0 && pos.x >= keys) { pitchGesture(down); return@awaitEachGesture }
            val onKeys = pos.x < keys
            val hit = if (onKeys) null
                else notes.lastOrNull { it.midi == midi && step >= it.start && step < it.start + it.len }
            val mode = classify(down)
            if (mode == 3) pinch()
            else if (onKeys) {
                if (mode == 2) pan(down.id) else if (mode == 1 && instrument.playable(midi)) audition(midi)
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
                                .coerceIn(instrument.low - picked.minOf { it.midi }, max(instrument.low - picked.minOf { it.midi }, instrument.high - picked.maxOf { it.midi }))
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
                else if (!instrument.playable(midi)) status = "${instrument.name} can't play ${name(midi)}"
                else {
                    snapshot()
                    put(listOf(Note(midi, step / snap * snap, length, art = brush)), notes.toList())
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
                    .coerceIn(0f, max(0f, (tracks + 1) * LANE.toPx() - size.height + RULER.toPx()))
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
        if (tracks == 0) return@awaitEachGesture
        if (row in 0 until tracks) selectedTrack = row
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
            selectedTrack = row
            if (head) {
                if (mode == 1 && pos.x > left - 52.dp.toPx()) {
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
        LaunchedEffect(selectedTrack) { showKnobs(selectedTrack) }
        LaunchedEffect(Unit) {
            while (true) withFrameNanos { tick(density) }
        }
        BackHandler(home) { home = false }
        if (home) Home() else Column(Modifier.background(Black).safeDrawingPadding()) {
            Text("$name.po  |  $status", color = Muted, fontSize = 11.sp, modifier = Modifier.padding(horizontal = 10.dp))
            Box(Modifier.weight(1f).onSizeChanged { boxW = it.width; boxH = it.height }) {
            Row(Modifier.fillMaxSize()) {
            Column(Modifier.weight(1f).fillMaxHeight().onSizeChanged { area = it.height }) {
                Arranger(Modifier.weight(if (editing == null) 1f else 1.001f - split))
                if (editing != null) {
                    RollHandle(area)
                    Editor(Modifier.weight(split))
                }
            }
            if (showRack && !floating) Rack(Modifier.width(270.dp).fillMaxHeight())
            }
            if (showRack && floating) Rack(Modifier.offset { IntOffset(panelX.roundToInt(), panelY.roundToInt()) }
                .width(320.dp).heightIn(max = 290.dp))
                if (editing == null) Box(Modifier.align(Alignment.BottomEnd).padding(18.dp).size(60.dp)
                    .clip(RoundedCornerShape(19.dp)).background(Cerulean)
                    .clickable { showInstrumentPicker = true }, Alignment.Center) {
                    Text("+", color = Black, fontSize = 34.sp, fontWeight = FontWeight.Medium)
                }
            }
            if (editing != null) VibratoPanel()
            if (showKeys) Keyboard()
            BottomBar()
            if (showInstrumentPicker) InstrumentPicker(
                onDismiss = { showInstrumentPicker = false },
                onChoose = { spec -> addInstrumentTrack(spec); showInstrumentPicker = false }
            )
        }
    }

    private fun wireEffect(n: Note) = if (n.effect == 1) 1 or (n.vib shl 2) else n.effect
    private fun vibTargets() = notes.filter { it in selected && it.effect == 1 }
    private fun shape() = vibTargets().firstOrNull()?.vib?.takeIf { it != 0 } ?: pack(0, 50, 100, 50)
    private fun pack(s: Int, p: Int, e: Int, d: Int) = s or (p shl 7) or (e shl 14) or (d shl 21)
    private fun setVib(value: Int) = vibTargets().forEach { n ->
        val updated = n.copy(vib = value)
        notes[notes.indexOf(n)] = updated
        selected = selected - n + updated
    }

    // Start, Peak and End handles over the selected notes' vibrato depth; the Peak height is the depth.
    @Composable
    private fun VibratoPanel() {
        val first = vibTargets().firstOrNull() ?: return
        val (s, p, e, d) = List(4) { (shape() shr (7 * it)) and 127 }
        Column(Modifier.fillMaxWidth().background(Panel).padding(horizontal = 10.dp)) {
            Row(Modifier.fillMaxWidth(), Arrangement.SpaceBetween, Alignment.CenterVertically) {
                Text(if (first.bend.isNotEmpty()) "Custom pitch line overrides vibrato"
                    else if (first.vib == 0) "Vibrato: natural (drag to shape)"
                    else "Vibrato $s% → $p% → $e%, depth ${d * 2}%", color = Muted, fontSize = 11.sp)
                Chip("Reset") { pushUndo(); setVib(0); save() }
            }
            Canvas(Modifier.fillMaxWidth().height(80.dp).pointerInput(Unit) {
                val pad = 10.dp.toPx()
                var grabbed = 0
                detectDragGestures(
                    onDragStart = { at ->
                        val w = size.width - 2 * pad
                        val h = size.height - 2 * pad
                        val v = List(4) { (shape() shr (7 * it)) and 127 }
                        val handles = listOf(Offset(pad + w * v[0] / 100, pad + h),
                            Offset(pad + w * v[1] / 100, pad + h * (1 - v[3] / 100f)), Offset(pad + w * v[2] / 100, pad + h))
                        grabbed = (0..2).minByOrNull { (handles[it] - at).getDistance() } ?: 0
                        pushUndo()
                    },
                    onDragEnd = { save() }
                ) { change, _ ->
                    change.consume()
                    val v = List(4) { (shape() shr (7 * it)) and 127 }.toMutableList()
                    val x = ((change.position.x - pad) / (size.width - 2 * pad) * 100).roundToInt().coerceIn(0, 100)
                    if (grabbed == 0) v[0] = x.coerceAtMost(v[1])
                    else if (grabbed == 2) v[2] = x.coerceAtLeast(max(1, v[1]))
                    else {
                        v[1] = x.coerceIn(v[0], v[2])
                        v[3] = ((1 - (change.position.y - pad) / (size.height - 2 * pad)) * 100).roundToInt().coerceIn(0, 100)
                    }
                    setVib(pack(v[0], v[1], v[2], v[3]))
                }
            }) {
                val pad = 10.dp.toPx()
                val w = size.width - 2 * pad
                val h = size.height - 2 * pad
                fun point(u: Int): Offset {
                    val t = if (u <= s || u >= e) 0f else (if (u < p) (u - s).toFloat() / max(1, p - s)
                        else (e - u).toFloat() / max(1, e - p)).coerceIn(0f, 1f)
                    return Offset(pad + w * u / 100, pad + h * (1 - t * t * (3 - 2 * t) * d / 100f))
                }
                for (u in 0 until 100) drawLine(Cerulean, point(u), point(u + 1), 2.dp.toPx())
                listOf(Offset(pad + w * s / 100, pad + h), Offset(pad + w * p / 100, pad + h * (1 - d / 100f)),
                    Offset(pad + w * e / 100, pad + h)).forEach { drawCircle(Ice, 6.dp.toPx(), it) }
            }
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
            val lanes = listOf("Notes only" to 0, "Velocity" to 1, "Pan" to 2, "Expression" to 4, "Dynamics (silent for now)" to 8)
            var menu by remember { mutableStateOf(false) }
            Box {
                Chip((if (lane == 0) "Automation" else lanes.first { it.second == lane }.first) + " ▾", lane != 0) { menu = true }
                DropdownMenu(menu, { menu = false }) {
                    lanes.forEach { (label, value) ->
                        DropdownMenuItem(text = { Text(label) }, onClick = { lane = value; menu = false })
                    }
                }
            }
            if (lane == 4 || lane == 8) Chip(if (lane in linear) "Linear" else "Smooth") {
                pushUndo()
                if (lane in linear) linear.remove(lane) else linear.add(lane)
                save()
            }
            Chip("Pitch", pitchTool > 0) {
                pitchTool = if (pitchTool > 0) 0 else 1
                if (pitchTool > 0) {
                    val old = zy
                    zy = max(zy, 2.2f); panY *= zy / old
                    if (split < 0.85f) split = 0.85f
                }
            }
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
                        drawRoundRect(TrackColors[c.track % 4].copy(alpha = if (c.track in silent) 0.15f else 0.45f),
                            at, dim, CornerRadius(8f))
                        if (c.id == chosen) drawRoundRect(Ice, at, dim, CornerRadius(8f), style = Stroke(4f))
                        val spec = instrumentForTrack(c.track)
                        c.notes.forEach { n ->
                            if (n.start < c.len) drawRect(Ice,
                                Offset(at.x + n.start * sw, at.y + 4 + (spec.high - n.midi) * (dim.height - 10) / (spec.high - spec.low + 1)),
                                Size(max(2f, min(n.len, c.len - n.start) * sw - 1), 4f))
                        }
                        drawRect(Ice, Offset(at.x + dim.width - 8, at.y + 10), Size(3f, dim.height - 20))
                    }
                }
                clipRect(0f, top, left, size.height) {
                    for (t in 0 until tracks) {
                        val y = top + t * lane - ay
                        drawRect(Panel, Offset(0f, y), Size(left, lane - 2))
                        drawRect(TrackColors[t % 4], Offset(0f, y), Size(6.dp.toPx(), lane - 2))
                        drawText(measurer.measure("${instrumentForTrack(t).name} ${t + 1}", TextStyle(color = Color.White, fontSize = 13.sp)),
                            topLeft = Offset(14.dp.toPx(), y + 22.dp.toPx()))
                        val box = Offset(left - 48.dp.toPx(), y + 12.dp.toPx())
                        drawRoundRect(if (t in silent) Danger else Raised, box, Size(40.dp.toPx(), 40.dp.toPx()), CornerRadius(8f))
                        drawText(measurer.measure("M", TextStyle(color = Color.White, fontSize = 14.sp)),
                            topLeft = Offset(box.x + 14.dp.toPx(), box.y + 11.dp.toPx()))
                    }
                }
                if (clips.isEmpty() && tracks > 0) drawText(
                    measurer.measure("Tap a lane to add a clip. Double-tap the clip to write notes.",
                        TextStyle(color = Muted, fontSize = 13.sp)),
                    topLeft = Offset(left + 16.dp.toPx(), top + 22.dp.toPx()))
                clipRect(left = left) {
                    val line = x(playhead)
                    drawLine(Color.White, Offset(line, 0f), Offset(line, size.height), 3f)
                    drawCircle(Cerulean, 8.dp.toPx(), Offset(line, 7.dp.toPx()))
                }
            }
            if (tracks == 0) {
                Column(Modifier.align(Alignment.Center).padding(24.dp), horizontalAlignment = Alignment.CenterHorizontally,
                    verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text("Your project is empty", color = Color.White, fontSize = 19.sp, fontWeight = FontWeight.SemiBold)
                    Text("Add an instrument to create your first track.", color = Muted, fontSize = 13.sp)
                }
            }
            ClipBar(Modifier.align(Alignment.BottomCenter))
        }
    }

    @Composable
    private fun Chip(label: String, active: Boolean = false, enabled: Boolean = true, tint: Color = Raised, onClick: () -> Unit) {
        Box(
            Modifier.height(48.dp).widthIn(min = 48.dp).clip(RoundedCornerShape(6.dp))
                .background(if (active) Cerulean else tint)
                .clickable(enabled = enabled, onClick = onClick).padding(horizontal = 10.dp),
            Alignment.Center
        ) { Text(label, color = if (active) Black else if (enabled) Color.White else Muted, fontSize = 12.sp) }
    }

    @Composable
    private fun Transport(isPlay: Boolean) {
        val lit = isPlay && playing
        Box(
            Modifier.size(56.dp, 48.dp).clip(RoundedCornerShape(6.dp))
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
            Row(Modifier.weight(1f).horizontalScroll(rememberScrollState()), Arrangement.spacedBy(8.dp)) {
                Chip("☰ Files") { halt(); stamp++; home = true }
                Chip(if (tracks == 0) "Instrument" else instrument.name, showRack, enabled = tracks > 0) {
                    showRack = !showRack
                }
                Chip("Keys", showKeys) { showKeys = !showKeys; if (!showKeys) stopLive() }
                Chip("↶ Undo", enabled = undo.isNotEmpty()) { history(undo, redo) }
                Chip("↷ Redo", enabled = redo.isNotEmpty()) { history(redo, undo) }
            }
            Row(Modifier.padding(horizontal = 8.dp), Arrangement.spacedBy(8.dp)) {
                Transport(false)
                Transport(true)
            }
            Box(Modifier.weight(1f), Alignment.CenterEnd) {
                Row(Modifier.horizontalScroll(rememberScrollState()),
                    Arrangement.spacedBy(8.dp), Alignment.CenterVertically) {
                    Text(position(playhead.toInt().coerceAtLeast(0)), color = Ice, fontSize = 16.sp)
                    Chip("−") { edit { bpm = (bpm - 5).coerceAtLeast(40) } }
                    Text("$bpm BPM", fontSize = 13.sp)
                    Chip("+") { edit { bpm = (bpm + 5).coerceAtMost(240) } }
                    Chip("Export WAV", enabled = clips.any { it.notes.isNotEmpty() }) { exportWav() }
                }
            }
        }
    }

    @Composable
    private fun InstrumentPicker(onDismiss: () -> Unit, onChoose: (InstrumentSpec) -> Unit) {
        var category by remember { mutableStateOf(instrumentCategories.first()) }
        val categories = instrumentCategories
        val visible = INSTRUMENTS.filter { it.category == category }
        Dialog(onDismissRequest = onDismiss) {
            Surface(
                modifier = Modifier.fillMaxWidth().widthIn(max = 560.dp),
                color = Panel,
                shape = RoundedCornerShape(22.dp)
            ) {
                Column(Modifier.padding(18.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Column(Modifier.weight(1f)) {
                            Text("Add instrument", color = Color.White, fontSize = 20.sp, fontWeight = FontWeight.Bold)
                            Text("Choose a family, then add an instrument track.", color = Muted, fontSize = 12.sp)
                        }
                        Chip("✕", onClick = onDismiss)
                    }
                    Row(Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()),
                        horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        categories.forEach { item ->
                            Chip(item, active = category == item) { category = item }
                        }
                    }
                    Column(Modifier.fillMaxWidth().heightIn(max = 390.dp).verticalScroll(rememberScrollState()),
                        verticalArrangement = Arrangement.spacedBy(7.dp)) {
                        visible.forEach { spec ->
                            Row(
                                Modifier.fillMaxWidth().clip(RoundedCornerShape(12.dp)).background(Raised)
                                    .clickable { onChoose(spec) }.padding(horizontal = 14.dp, vertical = 12.dp),
                                verticalAlignment = Alignment.CenterVertically
                            ) {
                                Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(3.dp)) {
                                    Text(spec.name, color = Color.White, fontSize = 15.sp, fontWeight = FontWeight.Medium)
                                    Text(if (spec.implemented) "Sound engine available" else "Coming soon · track placeholder",
                                        color = if (spec.implemented) Cerulean else Muted, fontSize = 11.sp)
                                }
                                Text("＋", color = Cerulean, fontSize = 22.sp)
                            }
                        }
                    }
                    Text("${INSTRUMENTS.size} instruments · ${INSTRUMENTS.count { it.implemented }} sound engine currently available",
                        color = Muted, fontSize = 11.sp)
                }
            }
        }
    }

    @Composable
    private fun Home() {
        var tab by remember { mutableStateOf("Projects") }
        var field by remember { mutableStateOf(name) }
        var doomed by remember { mutableStateOf<File?>(null) }
        val files = remember(tab, stamp, name) {
            dir(tab).listFiles()?.filter { !it.name.endsWith(".tmp") }?.sortedByDescending { it.lastModified() }
                ?: emptyList()
        }
        Row(Modifier.fillMaxSize().background(Black).safeDrawingPadding().padding(12.dp),
            Arrangement.spacedBy(16.dp)) {
            Column(Modifier.width(210.dp).verticalScroll(rememberScrollState()), Arrangement.spacedBy(8.dp)) {
                Chip("‹ Back to song") { home = false }
                Chip("New project") { reset(unique("Untitled")); save() }
                Chip("Import .mid or .po") { importer.launch(arrayOf("*/*")) }
                Text("Project name", color = Muted, fontSize = 12.sp)
                BasicTextField(field, { field = it },
                    Modifier.fillMaxWidth().background(Raised, RoundedCornerShape(6.dp)).padding(14.dp),
                    singleLine = true, textStyle = TextStyle(color = Color.White, fontSize = 14.sp),
                    cursorBrush = SolidColor(Cerulean))
                Chip("Save as") { saveAs(field); field = name }
                Text(status, color = Muted, fontSize = 11.sp)
            }
            Column(Modifier.weight(1f), Arrangement.spacedBy(8.dp)) {
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    listOf("Projects", "MIDI", "Exports").forEach { Chip(it, tab == it) { tab = it; doomed = null } }
                }
                Column(Modifier.verticalScroll(rememberScrollState()), Arrangement.spacedBy(8.dp)) {
                    if (files.isEmpty()) Text("Nothing here yet.", color = Muted)
                    files.forEach { f ->
                        Row(Modifier.fillMaxWidth().background(Panel, RoundedCornerShape(8.dp)).padding(horizontal = 12.dp),
                            Arrangement.spacedBy(8.dp), Alignment.CenterVertically) {
                            Column(Modifier.weight(1f).clickable {
                                if (tab == "Projects") openProject(f) else if (tab == "MIDI") openMidi(f)
                            }.padding(vertical = 10.dp)) {
                                Text(f.name, fontSize = 14.sp)
                                Text("${f.length() / 1024 + 1} KB", color = Muted, fontSize = 11.sp)
                            }
                            Chip("Copy out") { outgoing = f; copier.launch(f.name) }
                            if (f.name != "$name.po") Chip(if (doomed == f) "Confirm delete" else "Delete", tint = Danger) {
                                if (doomed == f) { f.delete(); doomed = null; stamp++ } else doomed = f
                            }
                        }
                    }
                }
            }
        }
    }

    @Composable
    private fun SelectionBar(modifier: Modifier) {
        var articulationMenu by remember { mutableStateOf(false) }
        var portamentoMenu by remember { mutableStateOf(false) }
        var effectsMenu by remember { mutableStateOf(false) }
        val selectedArts = selected.map { it.art }.distinct()
        val selectedPortamento = selected.map { it.portamento }.distinct()
        val selectedEffects = selected.map { it.effect }.distinct()
        val articulationLabel = if (selectedArts.size > 1) "Articulation: Mixed ▾"
            else "Articulation: ${artName(selectedArts.firstOrNull() ?: -1)} ▾"
        val portamentoLabel = if (selectedPortamento.size > 1) "Portamento: Mixed ▾"
            else "Portamento: ${PORTAMENTO_OPTIONS.firstOrNull { it.second == (selectedPortamento.firstOrNull() ?: -1) }?.first ?: "Auto"} ▾"
        val effectsLabel = if (selectedEffects.size > 1) "Effects: Mixed ▾"
            else "Effects: ${EFFECT_OPTIONS.firstOrNull { it.second == (selectedEffects.firstOrNull() ?: 0) }?.first ?: "None"} ▾"
        Row(
            modifier.horizontalScroll(rememberScrollState()).padding(4.dp).background(Panel, RoundedCornerShape(8.dp))
                .border(1.dp, Cerulean, RoundedCornerShape(8.dp)).padding(4.dp),
            Arrangement.spacedBy(4.dp), verticalAlignment = Alignment.CenterVertically
        ) {
            Box {
                Chip(articulationLabel) { articulationMenu = true }
                DropdownMenu(expanded = articulationMenu, onDismissRequest = { articulationMenu = false }) {
                    (listOf("Smart" to -1) + ART_OPTIONS).forEach { (label, id) ->
                        DropdownMenuItem(
                            text = { Text(label, color = if (selectedArts.size == 1 && selectedArts.first() == id) Cerulean else Color.White) },
                            onClick = { transform { it.copy(art = id) }; articulationMenu = false }
                        )
                    }
                }
            }
            Box {
                Chip(portamentoLabel) { portamentoMenu = true }
                DropdownMenu(expanded = portamentoMenu, onDismissRequest = { portamentoMenu = false }) {
                    PORTAMENTO_OPTIONS.forEach { (label, id) ->
                        DropdownMenuItem(
                            text = { Text(label, color = if (selectedPortamento.size == 1 && selectedPortamento.first() == id) Cerulean else Color.White) },
                            onClick = { transform { it.copy(portamento = id) }; portamentoMenu = false }
                        )
                    }
                }
            }
            Box {
                Chip(effectsLabel) { effectsMenu = true }
                DropdownMenu(expanded = effectsMenu, onDismissRequest = { effectsMenu = false }) {
                    EFFECT_OPTIONS.forEach { (label, id) ->
                        DropdownMenuItem(
                            text = { Text(label, color = if (selectedEffects.size == 1 && selectedEffects.first() == id) Cerulean else Color.White) },
                            onClick = { transform { it.copy(effect = id) }; effectsMenu = false }
                        )
                    }
                }
            }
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
                Chip(label) { transform { it.copy(midi = (it.midi + d).coerceIn(instrument.low, instrument.high)) } }
            }
            Chip("✕") { selected = setOf() }
        }
    }

    @Composable
    private fun Editor(modifier: Modifier) {
        val density = LocalDensity.current
        val measurer = rememberTextMeasurer(64)
        // recomputed by the engine whenever a note, its pitch line or a playing control changes
        val trace by remember {
            derivedStateOf {
                if (instrument.implemented) pitchTrace(
                    notes.flatMap { listOf(it.midi, it.start + offset, it.len, it.vel, it.art, 64, 0, it.portamento, wireEffect(it)) }.toIntArray(),
                    bpm, liveKnobs(),
                    notes.flatMap { listOf((it.bend.size / 2).toFloat()) + it.bend }.toFloatArray(),
                    intArrayOf(instrument.engineIndex)
                ) else FloatArray(0)
            }
        }
        Box(modifier) {
            Canvas(Modifier.fillMaxSize().onSizeChanged { viewW = it.width }.pointerInput(Unit) { editorGestures() }) {
                val keys = KEYS.toPx()
                val top = RULER.toPx()
                val cw = cw()
                val rh = rh()
                val velocity = if (valueLane) VEL.toPx() else 0f
                val bottom = size.height - velocity
                val first = (panX / cw).toInt()
                val last = first + (size.width / cw).toInt() + 1
                fun x(step: Float) = keys + step * cw - panX
                fun y(m: Int) = top + (HIGH - m) * rh - panY
                clipRect(keys, top, size.width, bottom) {
                    for (m in LOW..HIGH)
                        drawRect(if (!instrument.playable(m)) Off else if (isBlack(m)) Panel else Raised, Offset(keys, y(m)), Size(size.width, rh - 1))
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
                    // one line per slurred phrase, exactly the pitch the engine plays
                    val line = Path()
                    var lastTime = -1f
                    var broken = true
                    for (n in 0 until trace.size step 2) {
                        val time = trace[n]
                        if (time.isNaN()) { broken = true; continue }
                        val px = x(time * bpm / 15f - offset)
                        val py = top + (HIGH - trace[n + 1]) * rh - panY + rh / 2
                        val joins = lastTime >= 0 && time >= lastTime - 0.03f && time - lastTime < 0.07f
                        if (broken && !joins) line.moveTo(px, py) else line.lineTo(px, py)
                        broken = false
                        lastTime = time
                    }
                    drawPath(line, Color.White, style = Stroke(if (pitchTool > 0) 4f else 2f))
                    if (pitchTool == 2) notes.filter { it in selected }.forEach {
                        val points = bendOf(it)
                        for (j in points.indices step 2) drawCircle(Ice, 6.dp.toPx(), Offset(
                            x(it.start + points[j] * it.len), y(it.midi) + rh / 2 - points[j + 1] / 100f * rh))
                    }
                    notes.forEach {
                        if (ART_CODES.containsKey(it.art)) { // manual articulation, attached to its note
                            val dot = Offset(x(it.start.toFloat()) + 10.dp.toPx(), y(it.midi) + rh / 2)
                            drawCircle(Black, 9.dp.toPx(), dot)
                            val code = measurer.measure(ART_CODES.getValue(it.art), TextStyle(color = Ice, fontSize = 8.sp))
                            drawText(code, topLeft = dot - Offset(code.size.width / 2f, code.size.height / 2f))
                        }
                    }
                    box?.let { drawRect(Cerulean.copy(alpha = 0.3f), it.topLeft, it.size) }
                }
                clipRect(0f, top, keys, bottom) {
                    for (m in LOW..HIGH) {
                        drawRect(if (!instrument.playable(m)) Color(if (isBlack(m)) 0xFF4A4D52 else 0xFF7C8086)
                            else if (isBlack(m)) Black else Color(0xFFD9DEE4), Offset(0f, y(m)), Size(keys, rh - 1))
                        if (!isBlack(m) && (rh > 16.dp.toPx() || m % 12 == 0)) {
                            val label = measurer.measure(name(m), TextStyle(color = Color.DarkGray, fontSize = 10.sp))
                            drawText(label, topLeft = Offset(keys - label.size.width - 8, y(m) + (rh - label.size.height) / 2))
                        }
                    }
                }
                drawRect(Raised, Offset.Zero, Size(size.width, top))
                drawRect(Panel, Offset(0f, bottom), Size(size.width, velocity))
                clipRect(left = keys) {
                    if (lane == 4 || lane == 8) {
                        val map = if (lane == 4) expr else dyn
                        val value = sampler(map, lane !in linear)
                        val tint = Cerulean.copy(alpha = if (map.isEmpty()) 0.3f else 1f)
                        fun py(v: Int) = size.height - velocity * v / 127f
                        for (i in max(0, first) until last) drawLine(tint, Offset(x(i.toFloat()), py(value(i))),
                            Offset(x(i + 1f), py(value(i + 1))), 2.dp.toPx())
                        map.forEach { (step, v) -> drawCircle(Ice, 5.dp.toPx(), Offset(x(step.toFloat()), py(v))) }
                    }
                    else if (valueLane) notes.sortedBy { it in selected }.forEach {
                        val from = if (lane == 2) size.height - velocity / 2 else size.height
                        val to = size.height - velocity * (if (lane == 2) it.pan else it.vel) / 127f
                        drawRect(if (it in selected) Ice else Cerulean,
                            Offset(x(it.start.toFloat()) + 2, min(from, to)), Size(6.dp.toPx(), max(3f, abs(from - to))))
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
            if (pitchTool > 0) PitchBar(Modifier.align(Alignment.TopCenter))
            if (selected.isNotEmpty() && box == null) SelectionBar(
                Modifier.align(Alignment.BottomCenter).padding(bottom = if (valueLane) VEL else 0.dp))
        }
    }

    // Live playing is native (Oboe): keys answer at once and follow the finger and rack while sounding.
    private external fun noteOn(midi: Int, vel: Int, art: Int, engineIndex: Int, knobs: FloatArray): Int
    private external fun noteOff(voice: Int)
    private external fun noteExpression(voice: Int, value: Float)
    private external fun controls(knobs: FloatArray)
    private external fun stopLive()
    private external fun pitchTrace(notes: IntArray, bpm: Int, knobs: FloatArray, bends: FloatArray, trackEngines: IntArray): FloatArray
    private fun wire(v: FloatArray) = floatArrayOf(v[0], v[1], v[4], v[5], v[6], knobs[7], space.toFloat())
    private fun liveKnobs() = wire(knobs.toFloatArray())
    private val trackSound = HashMap<Int, FloatArray>()
    private var shown = 0 // the track whose values knobs[] holds
    private fun soundOf(track: Int): FloatArray =
        if (track == shown) knobs.toFloatArray() else trackSound.getOrPut(track) { knobs.toFloatArray() }
    private fun showKnobs(track: Int) {
        if (track == shown) return
        val next = soundOf(track)
        trackSound[shown] = knobs.toFloatArray()
        for (i in 0..6) knobs[i] = next[i]
        shown = track
        controls(liveKnobs())
    }

    @Composable
    private fun Keyboard() {
        Box(Modifier.fillMaxWidth().height(84.dp).background(Black).horizontalScroll(rememberScrollState(with(LocalDensity.current) { (KEY * 18).roundToPx() }))) {
            var whites = 0
            val count = (LOW..HIGH).count { !isBlack(it) }
            val places = (LOW..HIGH).map { m -> val at = whites; if (!isBlack(m)) whites++; m to at }
            Box(Modifier.width(KEY * count).fillMaxHeight()) {
            places.sortedBy { isBlack(it.first) }.forEach { (m, at) ->
                key(m) {
                    var down by remember { mutableStateOf(false) }
                    val shape = if (isBlack(m)) Modifier.offset(x = KEY * at - 14.dp).size(28.dp, 50.dp)
                        else Modifier.offset(x = KEY * at).size(KEY - 2.dp, 84.dp)
                    val can = instrument.playable(m)
                    Box(shape.background(if (down) Cerulean else if (!can) Color(if (isBlack(m)) 0xFF4A4D52 else 0xFF7C8086)
                        else if (isBlack(m)) Black else Color(0xFFD9DEE4))
                        .border(1.dp, Line)
                        .pointerInput(Unit) {
                            if (can) awaitEachGesture {
                                val first = awaitFirstDown()
                                down = true
                                // lower on the key = stronger; then slide down to swell, up to fade
                                val voice = if (instrument.implemented) noteOn(
                                    m, (40 + 87 * first.position.y / size.height).toInt().coerceIn(40, 127),
                                    brush, instrument.engineIndex, liveKnobs()
                                ) else -1
                                try {
                                    while (true) {
                                        val change = awaitPointerEvent(PointerEventPass.Final).changes
                                            .firstOrNull { it.id == first.id } ?: break
                                        if (!change.pressed || change.isConsumed) break
                                        val slide = (change.position.y - first.position.y) / size.height
                                        if (voice >= 0 && abs(slide) > 0.05f) noteExpression(voice, (1f + slide).coerceIn(0.15f, 1.3f))
                                    }
                                } finally { if (voice >= 0) noteOff(voice); down = false }
                            }
                        }, Alignment.BottomCenter) {
                        if (m % 12 == 0) Text(name(m), color = Color.DarkGray, fontSize = 10.sp)
                    }
                }
            }
            }
        }
    }

    @Composable
    private fun PitchBar(modifier: Modifier) {
        Row(modifier.padding(4.dp).background(Panel, RoundedCornerShape(8.dp)).padding(4.dp),
            Arrangement.spacedBy(4.dp)) {
            Chip("Draw", pitchTool == 1) { pitchTool = 1 }
            Chip("Points", pitchTool == 2) { pitchTool = 2 }
            Chip(if (selected.isEmpty()) "Reset all" else "Reset pitch") {
                if (selected.isEmpty()) selected = notes.toSet()
                transform { it.copy(bend = emptyList()) }
            }
        }
    }

    private fun setArt(a: Int) {
        val current = if (selected.isEmpty()) brush else selected.first().art
        val value = if (a == current) -1 else a
        brush = value
        if (selected.isNotEmpty()) transform { it.copy(art = value) }
    }

    @Composable
    private fun Knob(i: Int, modifier: Modifier) {
        Column(modifier, horizontalAlignment = Alignment.CenterHorizontally) {
            Canvas(Modifier.size(48.dp).pointerInput(i) {
                detectDragGestures(onDragEnd = { save() }) { change, d -> // drag up or right to raise
                    change.consume()
                    knobs[i] = (knobs[i] + (d.x - d.y) / 180.dp.toPx()).coerceIn(0f, 1f)
                    controls(liveKnobs())
                    refreshPlayback()
                }
            }) {
                val ring = Stroke(5.dp.toPx())
                drawArc(Line, 135f, 270f, false, style = ring)
                drawArc(Cerulean, 135f, 270f * knobs[i], false, style = ring)
                val angle = (135f + 270f * knobs[i]) * PI.toFloat() / 180f
                drawLine(Color.White, center, center + Offset(cos(angle), sin(angle)) * (size.width * 0.34f), 3.dp.toPx())
            }
            Text("${KNOBS.getValue(i)}\n${(knobs[i] * 100).toInt()}", color = Muted, fontSize = 9.sp, lineHeight = 11.sp,
                textAlign = TextAlign.Center)
        }
    }

    @Composable
    private fun Rack(modifier: Modifier) {
        var menu by remember { mutableStateOf(false) }
        val art = if (selected.isEmpty()) brush else selected.first().art
        Column(modifier.background(Panel).border(1.dp, Cerulean)) {
            Row(Modifier.fillMaxWidth().background(Raised).pointerInput(Unit) {
                detectDragGestures { change, d ->
                    change.consume()
                    if (floating) {
                        panelX = (panelX + d.x).coerceIn(0f, max(0f, boxW - 120.dp.toPx()))
                        panelY = (panelY + d.y).coerceIn(0f, max(0f, boxH - 48.dp.toPx()))
                    }
                }
            }.padding(horizontal = 8.dp), Arrangement.spacedBy(6.dp), Alignment.CenterVertically) {
                Text(instrument.name, Modifier.weight(1f), color = Cerulean, fontSize = 15.sp, fontWeight = FontWeight.Bold)
                Chip(if (floating) "Dock" else "Float") { floating = !floating }
                Chip("✕") { showRack = false }
            }
            Column(Modifier.verticalScroll(rememberScrollState()).padding(8.dp), Arrangement.spacedBy(6.dp)) {
                Chip("Articulation: ${artName(art)} ▾") { menu = !menu }
                if (menu) Column(Modifier.fillMaxWidth().heightIn(max = 180.dp).background(Raised)
                    .verticalScroll(rememberScrollState())) {
                    (listOf("Smart" to -1) + ART_OPTIONS).forEach { (label, id) ->
                        Text(label, Modifier.fillMaxWidth().clickable { setArt(id); menu = false }.padding(12.dp),
                            color = if (art == id) Cerulean else Color.White, fontSize = 13.sp)
                    }
                }
                listOf(listOf(0, 1, 4), listOf(5, 6, 7)).forEach { row ->
                    Row { row.forEach { Knob(it, Modifier.weight(1f)) } }
                }
                Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                    listOf("Room", "Hall", "Cathedral").forEachIndexed { i, label ->
                        Chip(label, space == i) { space = i; controls(liveKnobs()); save() }
                    }
                }
            }
        }
    }

}
