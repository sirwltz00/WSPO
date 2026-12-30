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
Tap an empty cell to add a note, tap a note to delete it. `Length` sets new note length. The project autosaves in the app's private preferences (JSON, `schema: 1`). `Export` writes a 48 kHz 16-bit stereo WAV. Play renders the song first, then plays it.

## Model
Two delay lines, a lossy bridge filter, a friction curve for stick-slip and three body resonances. Each note is an independent voice. Fixed bow position and vibrato; tested G3 to E6. It sounds like a synthetic bowed string, not a commercial violin model.

## Not yet implemented
Oboe real-time engine, instrument controls, move/resize/select, velocity editing, undo, zoom, multiple or named projects, project files, 24-bit/float and 44.1 kHz export, export progress and cancel, audio focus, mixer, diagnostics, sample project, Kotlin tests.
