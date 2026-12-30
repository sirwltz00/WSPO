package com.waltzeria.wspo

import android.media.*
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts.CreateDocument
import androidx.compose.foundation.*
import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.unit.dp
import org.json.JSONArray
import org.json.JSONObject
import kotlin.concurrent.thread

data class Note(val midi: Int, val start: Int, val len: Int, val vel: Int = 90)

private const val SR = 48000
private const val STEPS = 64 // 4 bars of 16th notes

class MainActivity : ComponentActivity() {
    private external fun renderWav(notes: IntArray, bpm: Int, sr: Int): ByteArray

    private val notes = mutableStateListOf<Note>()
    private var bpm by mutableIntStateOf(120)
    private var length by mutableIntStateOf(4)
    private var playhead by mutableIntStateOf(-1)
    private var status by mutableStateOf("Tap a cell to add a note, tap a note to delete it")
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
        setContent { MaterialTheme(colorScheme = darkColorScheme()) { Surface(Modifier.fillMaxSize()) { Studio() } } }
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
        playhead = -1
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

    @Composable
    private fun Studio() {
        LaunchedEffect(Unit) {
            while (true) withFrameNanos {
                track?.let { t ->
                    val frame = t.playbackHeadPosition
                    if (frame >= t.bufferSizeInFrames) stop() else playhead = (frame.toLong() * bpm / (SR * 15L)).toInt()
                }
            }
        }
        Column(Modifier.safeDrawingPadding().padding(8.dp)) {
            Text("WSPO · Violin", style = MaterialTheme.typography.titleLarge)
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Button(onClick = { play() }, enabled = notes.isNotEmpty()) { Text("Play") }
                Button(onClick = { stop() }) { Text("Stop") }
                Button(onClick = { exporter.launch("WSPO.wav") }, enabled = notes.isNotEmpty()) { Text("Export") }
            }
            Row(verticalAlignment = Alignment.CenterVertically) {
                TextButton(onClick = { stop(); bpm = (bpm - 5).coerceAtLeast(40); save() }) { Text("−") }
                Text("$bpm BPM")
                TextButton(onClick = { stop(); bpm = (bpm + 5).coerceAtMost(240); save() }) { Text("+") }
                TextButton(onClick = { length = if (length == 16) 1 else length * 2 }) { Text("Length: $length/16") }
                TextButton(onClick = { stop(); notes.clear(); save() }) { Text("New") }
            }
            Text(status, style = MaterialTheme.typography.bodySmall)
            Roll(Modifier.weight(1f))
        }
    }

    @Composable
    private fun Roll(modifier: Modifier) {
        val names = listOf("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")
        val side = rememberScrollState()
        Row(modifier.verticalScroll(rememberScrollState())) {
            Column { for (m in 88 downTo 55) Box(Modifier.size(44.dp, 36.dp), Alignment.Center) { Text("${names[m % 12]}${m / 12 - 1}") } }
            Column(Modifier.horizontalScroll(side)) {
                for (m in 88 downTo 55) Row {
                    for (s in 0 until STEPS) {
                        val hit = notes.firstOrNull { it.midi == m && s >= it.start && s < it.start + it.len }
                        val color = when {
                            hit != null -> if (s == hit.start) Color(0xFFFFB74D) else Color(0xFFB57F35)
                            s == playhead -> Color(0xFF4A6A8A)
                            s % 16 == 0 -> Color(0xFF45454D)
                            s % 4 == 0 -> Color(0xFF35353C)
                            else -> Color(0xFF242429)
                        }
                        Box(Modifier.size(36.dp).padding(1.dp).background(color).clickable {
                            stop()
                            if (hit != null) notes.remove(hit) else {
                                val next = notes.filter { it.midi == m && it.start > s }.minOfOrNull { it.start } ?: STEPS
                                notes.add(Note(m, s, minOf(length, next - s)))
                            }
                            save()
                        })
                    }
                }
            }
        }
    }
}
