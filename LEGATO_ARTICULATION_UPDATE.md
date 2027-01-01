# WSPO — violin legato, articulation, and string-identity update

## Design target

The goal is a controllable, physically informed bowed-string line: connected notes should share the bow/string state, while portamento remains an intentional expressive control rather than an automatic effect on every legato note. This takes cues from publicly documented bowed-string performance controls; it is not a reproduction of SWAM's proprietary implementation and does not establish SWAM-level sound quality.

## Legato and portamento

- A slurred chain continues to use the same phrase-level string delays, friction state, bow motion, and envelope. The next note does not restart the bow attack.
- The previous automatic downward legato pitch scoop was removed. Legato's auto-intonation now starts centered, with only a very small independent drift.
- At Portamento = 0, the new pitch is handed over in 3 ms to avoid a digital discontinuity; it is not swept across the interval.
- With Portamento enabled, pitch follows a smoother-step curve. Duration depends on the interval and control amount, and each transition receives a deterministic +/-10% duration variation. The seed is based on note identity, so the same project renders repeatably.
- The left-hand pressure hand-off is a shallow, short dip; the bow remains engaged throughout the phrase.
- String crossing is now based on the selected default string profile, rather than interval size alone. The old string can continue ringing while the bow transfers to the new string.

## String-specific tone

The violin no longer uses only one broad register contour. It has four deterministic default string profiles (G, D, A, E), each with its own loop loss, spectral brightness, bow-pressure scale, contact-point scale, torsional coupling, and rosin response. This is a practical default fingering map, not a complete model of every possible violin fingering or position.

Small deterministic note-to-note performance variation is applied to bow speed (+/-10%), bow force (+/-5%), bow contact point, and texture. Variation is bounded and repeatable, rather than changing randomly every render.

## Other articulation behavior

- Spiccato contact time and staccato hold time vary slightly by note.
- Tremolo uses a smoother asymmetric bow reversal instead of a clipped reversal curve.
- Trill alternations use short eased finger changes instead of hard square-wave pitch jumps.
- Pizzicato and col legno vary their excitation point and decay slightly.
- Muted, ponticello, and tasto colors inherit the per-string spectral profile and the subtle per-note color variation.

## Piano-roll UI

- The Piano Roll toolbar no longer has an Articulation lane/button.
- When one or more notes are selected, the selection bar shows an **Articulation** dropdown.
- The dropdown applies the selected articulation to every selected note. **Smart** clears the explicit articulation and returns the note to automatic resolution.
- If selected notes have different articulations, the button displays **Mixed** until an articulation is chosen.
- The instrument rack's articulation selector remains as the default/keyboard audition brush; it is separate from the selected-note editor.

## Verification

- Host C++ tests pass, including pitch accuracy, pitch bends, expression, articulation range, polyphony, held notes, connected legato chains, string-profile selection, and +/-10% portamento timing bounds.
- AddressSanitizer and UndefinedBehaviorSanitizer pass on the host render/test subset; the separate long held-key stress loop is covered by the regular test run but was too slow under sanitizers in this environment.
- Before/after WAVs use identical note data and synthesis settings at 48 kHz stereo; A/B composites are RMS-matched.
- Android Gradle/NDK build was not verified in this environment: Gradle 8.9 could not be downloaded because network/DNS access to `services.gradle.org` was unavailable, and no Android SDK was detected.

## Research references

- Audio Modeling, SWAM Violin product page: physical-model instrument and real-time note-transition/portamento controls: https://www.audiomodeling.eu/strings/swam-violin/
- Audio Modeling, SWAM Solo Strings v3.0.3 User Manual, pp. 67–68: slurred vs cross-string legato, the distinction between legato and portamento, and dynamic transitions: https://static.audiomodeling.com/manuals/strings/SWAM%20Solo%20Strings%20-%20User%20Manual%20-%20v3.0.3.pdf
- Audio Modeling, SWAM Solo Strings v3.0.3 User Manual, p. 33: random bow amount, random finger, and dynamic transitions: same manual, p. 33.
