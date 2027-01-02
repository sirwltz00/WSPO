# Implementing a WSPO instrument

WSPO discovers playable instruments from C++ headers at CMake configure time. Merely adding a filename is not enough: the header must implement the native `wspo::Instrument` contract and include the metadata below.

## Required interface

Include `../engine/instrument_api.h`. Implement a class in a dedicated namespace, for example `namespace wspo::flute`, derived from `::wspo::Instrument`:

- `resonator(int sampleRate)` returns that instrument's body/acoustic resonator.
- `render(...)` generates the offline phrase audio.
- `perform(...)` generates live held-note audio through `wspo::Sink`.
- `autoBend(...)` returns the instrument-specific automatic pitch curve.

The `Instrument` interface is in `engine/instrument_api.h`. The violin and viola headers are complete reference implementations. Keep instrument-specific types and helper functions in the instrument's own namespace so they can coexist with other engines.

## Required discovery metadata

Append the following macros to the header, replacing the example values:

```cpp
#define WSPO_INSTRUMENT_ID "flute"
#define WSPO_INSTRUMENT_NAME "Flute"
#define WSPO_INSTRUMENT_CATEGORY "Woodwinds"
#define WSPO_INSTRUMENT_LOW 60
#define WSPO_INSTRUMENT_HIGH 96
#define WSPO_INSTRUMENT_ENGINE ::wspo::flute::Engine
```

The engine class named in `WSPO_INSTRUMENT_ENGINE` must be a concrete class derived from `wspo::Instrument`. IDs must be unique and should match the header filename without `.h`. The category should match an existing picker family when possible.

CMake scans the headers and generates the include/factory registry. Do not edit `engine/instrument_catalog.generated.h` manually. The Android app queries the generated native catalogue and uses the reported engine index for track routing; project files continue to store the stable ID string.

The engine must produce audio in both offline `render` and live `perform` paths. The body resonator must be instrument-specific; the shared room is applied after instrument stems are mixed.
