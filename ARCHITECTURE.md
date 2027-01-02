# WSPO sound engine layout

- `engine/dsp.h`: shared signal-processing blocks (delay, resonators, noise, curves, limiter).
- `engine/note.h`: note and shared control data.
- `engine/instrument_api.h`: stable interface every playable instrument must implement.
- `engine/generate_instrument_catalog.cmake`: scans instrument headers and creates the native instrument registry during CMake configuration.
- `engine/instrument_catalog.generated.h`: generated include/factory table. Do not edit by hand.
- `engine/instrument.h`: resolves stable instrument IDs to the generated native engines.
- `engine/renderer.h`: routes each project track to its selected engine; each instrument receives its own body bus before the shared room.
- `engine/realtime.h`: Oboe live keyboard engine, with per-instrument body buses and a shared room.
- `articulations/bowed_strings.h`: shared bowed-string performance behaviour (Smart, slurs, legato/portamento timing, bow gestures, and articulation envelopes).
- `instruments/violin.h`: violin acoustic model, isolated in `wspo::violin`.
- `instruments/viola.h`: viola acoustic model, isolated in `wspo::viola`.
- Other files in `instruments/` are design stubs until they implement the `wspo::Instrument` interface and declare the discovery metadata.
- `jni.cpp`: Android JNI bridge for rendering, pitch traces, live keyboard notes, and native instrument discovery.

## Automatic instrument discovery

The native catalogue is the source of truth for sound-engine availability. CMake scans `instruments/*.h` for the six `WSPO_INSTRUMENT_*` metadata macros. A header is only included as playable when it declares the complete contract and provides a class derived from `wspo::Instrument`. CMake generates the registry and its engine factories; the app queries that registry at startup.

The Kotlin catalogue keeps display entries for unfinished instruments. Implemented native entries overlay their native name, category, playable range, and engine index. Newly implemented IDs not already in the Kotlin display catalogue are appended from the native registry automatically.

## UI and audio routing

Project files store stable instrument IDs per track, not generated numeric indexes. At runtime, Kotlin resolves each track ID to the index reported by the native registry. Offline WAV rendering, pitch tracing, keyboard audition, and live Oboe playback all receive that selected engine index. The numeric index is never persisted, so registry ordering can change safely between builds.

Each instrument renders dry audio using its own acoustic model and body resonator. Multiple instrument stems are mixed only after their individual body processing; the room reverb remains shared.
