# Sound engine layout (app/src/main/cpp)

- `engine/dsp.h`: shared blocks (delay, resonators, noise, curves, limiter).
- `engine/note.h`: note data.
- `engine/renderer.h`: voice grouping, phrase rendering, room, WAV output.
- `articulations/bowed_strings.h`: bowed-string playing behavior (Smart, slurs, legato/portamento timing, bow gestures, vibrato, and articulation envelopes).
- `instruments/violin.h`: violin identity (G/D/A/E string profiles, string friction, waveguides, body resonances, spectral contour, and per-note acoustic response).
- `instruments/<24 others>.h`: documentation-only instrument stubs.
- `reverb.h`, `jni.cpp`: shared room and Android JNI integration.

## UI

`MainActivity.kt` owns the piano roll and selection editing. Articulation is assigned from the selected-note selection bar; the piano-roll value-lane toolbar is reserved for velocity, pan, and expression. The instrument rack's articulation control remains the keyboard/draw brush.

## Limits

The renderer still calls the violin directly; a second instrument needs an instrument interface. Articulation behavior is currently bowed-string focused. String selection is a deterministic default fingering, not a full alternate-fingering solver. Android packaging and physical-device audio still require a local Android SDK/NDK build.

## Live engine and WIE
engine/instrument.h defines Instrument, Resonator and Sink; the renderer and live engine reach the violin only through it.
engine/realtime.h plays keys through Oboe: up to 8 voice threads, about 11 ms synthesised ahead, mixed into one body and room in the audio callback. Song playback is still rendered first.

Controls travel as `Params` (engine/note.h). Live voices are a pool of 8 long-lived workers; the audio callback only reads their rings.
