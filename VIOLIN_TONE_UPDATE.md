# WSPO violin tone update

## Scope

This revision changes only `app/src/main/cpp/instruments/violin.h`.
The articulation family in `app/src/main/cpp/articulations/bowed_strings.h` is unchanged, so note-length behavior, Smart resolution, bow gestures, vibrato generation, and articulation selection remain as provided by the uploaded source.

## Acoustic design decisions

### 1. Low-frequency body signature

The body model now has explicit, intentionally restrained modes around:

- 278 Hz: A0 air / f-hole resonance.
- 408 Hz: weak CBR body mode.
- 475 Hz and 548 Hz: B1- and B1+ corpus modes.

These are representative violin values, not measurements of a particular physical instrument. The CBR is deliberately much quieter than B1-/B1+ because its mechanical visibility does not imply strong acoustic radiation.

### 2. Bridge and upper-mid response

The former collection of many narrow randomized resonances has been replaced by a more legible response:

- A broad 2.46 kHz bridge-hill feature.
- A separate broad 3.5 kHz bridge-related feature.
- A restrained irregular modal cloud above 4 kHz, with declining gain as frequency rises.

The two broad bridge features are modeled separately from the narrow corpus modes. This avoids turning the whole upper-midrange into a collection of unrelated ringing peaks.

### 3. Gentler spectral contour

The previous 24-band cascade used large alternating boosts and cuts. It has been replaced with five broad, low-Q contour bands. The result keeps a direct string component while gently shaping the body response and reducing excess upper-treble energy.

### 4. Register-aware string damping

The final string low-pass now moves smoothly with pitch: lower notes retain a rounder upper spectrum, while the upper register keeps somewhat more high-partial energy. It is a continuous register model, not a hard switch at string boundaries.

### 5. Stereo body variation

The left and right modal banks have very small, fixed differences in frequency and level. These are intended to suggest slightly different radiation paths, not chorus or audible pitch wobble.

## Research basis

- The University of Modena and Reggio Emilia's *Physics, Waves, Music* violin page describes bow-hair/string stick-slip motion, harmonic-rich string motion, and the bridge/body as a resonator and impedance adaptor: https://fisicaondemusica.unimore.it/Violino_en.html
- George Bissinger, *Structural acoustics model of the violin radiativity profile* (JASA, 2008), identifies A0 near 280 Hz, B1-/B1+ around 500 Hz, bridge-hill energy around 2.4 kHz, a bridge-filter feature around 3.5 kHz, and declining radiativity above about 4 kHz: https://doi.org/10.1121/1.3006957
- Jim Woodhouse, *On the “Bridge Hill” of the Violin* (Acta Acustica united with Acustica, 2005), relates the broad response near 2.5 kHz to bridge resonance and body response around the bridge feet: https://doi.org/10.3813/AAA.918021
- Özge Akar and Kai Willner, *Investigation of the Helmholtz Motion of a Violin String: A Finite Element Approach* (Journal of Vibration and Acoustics, 2020), examines stick-slip motion, Helmholtz corner modulation, Schelleng ripples, and friction-curve effects: https://doi.org/10.1115/1.4047417
- Schoonderwaldt, Guettler, and Askenfelt, *Schelleng in Retrospect* (ISMA, 2007), discusses how bow force, bow velocity, bow-bridge distance, and friction shape the stable Helmholtz-motion region: https://knutsacoustics.com/files/schelleng-in-retrospect.pdf

## Validation and limitations

- C++ host test suite: PASS.
- Pitch, bend, expression, articulation range, polyphony, and held-note checks: PASS.
- Rendered test phrases: sustained register sweep and détaché register sweep, both before and after.
- Android Gradle/NDK build and physical-device listening test: not run in this environment.
- The mode frequencies are generic reference values. They are a useful starting model, not a claim that every violin has the same resonance frequencies or response balance. Final tuning should be done by listening to the renders and, ideally, comparing against measured spectra from real violin recordings.

## Lower-register refinement

The next pass addresses the lower-string sound without treating the G/D strings as simply quieter or applying a global dark EQ:

- Added a gentle 225 Hz high-pass to the *direct bridge-radiation path* only. The A0/B1 modal paths remain separate, so the body can still radiate strongly around its low signature modes while the G-string fundamental is not passed through at full strength.
- Added a broad, restrained ~1.2 kHz nasal/wood response and slightly deepened the 1.75 kHz valley in the body contour.
- Rebalanced the waveguide loop damping and output roll-off smoothly across G/D/A/E registers. This is intentionally milder than the first damping experiment, retaining the bridge-hill harmonics rather than simply low-passing the G string into dullness.

The G3 fundamental is expected to be less prominent relative to its body-supported partials, consistent with published descriptions of the weak radiativity around the open G-string fundamental and stronger A0/B1 radiation. This is a generic violin response model, not an attempt to duplicate a particular maker's instrument.
