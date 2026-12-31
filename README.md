# WSPO (MVP core)
Offline Android violin piano roll. Sound is a bowed-string waveguide (`app/src/main/cpp/violin.h`), with no samples.

## Get the APK with GitHub Actions
1. Create a new GitHub repository.
2. Extract the ZIP and push its contents (including `.github`) to the repository root on `main`.
3. Open **Actions → Android**; a push starts it, or choose **Run workflow**.
4. When it succeeds, download the **WSPO-debug-APK** artifact and unzip it.
5. Open the APK on your phone and allow installs from that app if Android asks.

Local build: JDK 17 and Android SDK, then `./gradlew :app:assembleDebug`.

## Use
- Tap empty grid: add a note. Tap a note: select it. Drag it: move. Drag its right end: resize (new notes copy that length).
- Hold a note: delete. Hold empty grid and drag: box select. Hold empty grid and lift: paste.
- Selection bar: copy, delete, quantize, transpose. Drag in the velocity lane to set velocities. Undo/redo, snap and tempo are in the top bar.
- Pinch horizontally or vertically to zoom; drag empty grid to pan. The song grows as notes are added.
- Play pauses and resumes at the player line; Stop returns to the start. Tap or drag the ruler to move the line.
- Transport and tools are at the bottom.

## Project window
Tap an empty lane to add a clip. Tap a clip for Edit, Cut at line, Duplicate, Delete. Drag to move, drag its right end to resize, hold to delete. Double-tap a clip or track name to open the piano roll; drag its handle down to close. Hold a track name to mute. Audio clips are not implemented.

## Files
Projects are `.po` files (JSON) in `Android/data/com.waltzeria.wspo/files/Projects`, autosaved after each edit. `MIDI` and `Exports` sit beside it. Uninstalling the app deletes these folders; use **Copy out** for backups. MIDI import snaps to 1/16, skips drums, moves out-of-range notes by octaves and reads the first tempo only.

## Violin
16 articulations, chosen per note in the Articulation tab or the Violin rack (one per note; unassigned plays as Sustain). Smart picks from length, velocity, tempo and neighbours. Legato and Runs slur onto a touching earlier note on the same track. The Keys button shows a playable keyboard. Sound settings are saved with the project and apply from the next Play or key press.

## Model
Two delay lines, a lossy bridge filter, a friction curve for stick-slip and three body resonances. Each note is an independent voice. Fixed bow position and vibrato; tested G3 to E6. It sounds like a synthetic bowed string, not a commercial violin model.

## Not yet implemented
Oboe real-time engine, instrument controls, zoom, multiple or named projects, project files, 24-bit/float and 44.1 kHz export, export progress and cancel, audio focus, mixer, diagnostics, sample project, Kotlin tests.
