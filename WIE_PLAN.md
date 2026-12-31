# WSPO Instrument Engine: assessment and plan
Today: Compose UI in one large MainActivity.kt; `violin.h` holds both the engine and the violin; audio is rendered whole, then played with AudioTrack (no Oboe).
Reusable: `reverb.h` (shared bus), note pitch-point format, Expression lane, `InstrumentSpec` (range).
To refactor: split MainActivity; move notes, grouping, pitch curves and mixing out of `violin.h` into an engine core.
Module boundary: an instrument supplies its range, parameters, articulations and `renderVoice(phrase, controls, bus)`.
Phases: 1 split the C++ core from the violin; 2 block-based voices; 3 Oboe callback sharing those voices with export; 4 violin tuning by ear; 5 next instrument.
