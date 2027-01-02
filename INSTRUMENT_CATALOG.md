# Instrument catalogue

The instrument picker in `app/src/main/java/com/waltzeria/wspo/MainActivity.kt` mirrors the headers in `app/src/main/cpp/instruments/`.

| Category | Instruments |
| --- | --- |
| Bowed strings | Cello, Double Bass, Viola, Violin |
| Brass | Euphonium, French Horn, Trombone, Trumpet, Tuba |
| Keyboards | Electric Piano, Organ, Piano |
| Percussions | Bass Drum, Cymbals, Mallets, Snare Drum, Timpani |
| Plucked strings | Acoustic Guitar, Bass Guitar, Electric Guitar, Harp |
| Woodwinds | Bassoon, Clarinet, Flute, Oboe |

New projects start with zero tracks. Use the `+` button to add an instrument track. Each project's `instrumentTracks` field stores the selected instrument ID for every track. Projects saved before this field existed are loaded with Violin tracks to preserve their previous behavior.

Violin is currently the only instrument with a working sound engine. The other headers are base-file placeholders; they can be selected and used to create tracks and clips, but their notes are skipped during playback/export until their engines are implemented. Add future headers to the Kotlin catalogue and assign them to one of the categories above.
