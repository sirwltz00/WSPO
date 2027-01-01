# Build status — violin legato and articulation update

- Added a dedicated eased legato/portamento hand-off. Portamento = 0 uses a 3 ms anti-discontinuity hand-off; intentional portamento uses interval-sensitive eased timing with deterministic +/-10% variation.
- Removed the automatic pitch scoop from legato auto-intonation and softened the left-hand transfer dip.
- Added deterministic G/D/A/E string profiles with distinct loop loss, spectral response, bow pressure/contact, torsional coupling, and rosin response.
- Added bounded note-to-note variation to bow speed, bow force, bow position, and texture.
- Refined tremolo bow reversal, trill pitch alternation, and per-note spiccato/staccato/pizzicato/col-legno variation.
- Piano-roll articulation lane removed; selected notes now expose an articulation dropdown in the selection bar. Smart clears the explicit articulation; multi-selection applies to all selected notes.
- Host C++ test suite passes.
- AddressSanitizer + UndefinedBehaviorSanitizer pass on the host render/test subset; the long held-key stress loop is covered by the regular test run but was too slow under sanitizers in this environment.
- Before/after 48 kHz stereo renders and RMS-matched A/B comparisons generated.

Not verified: Android Gradle/NDK build or physical-device audio. Gradle 8.9 download failed because network/DNS access to services.gradle.org was unavailable; no Android SDK was detected in this environment.
