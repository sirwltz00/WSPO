# Note-level Portamento and Effects

## Piano-roll selection popup

Selecting one or more notes exposes three note properties:

- **Articulation** — how the instrument is played. Vibrato and Tremolo are no longer offered here.
- **Portamento** — Auto, Slow, Medium, or Fast. Auto is the default for new notes.
- **Effects** — None, Vibrato, or Tremolo. These are layered over the selected articulation.

## Portamento behavior

Portamento is stored on the destination note of a connected phrase. Auto uses the destination note duration and interval:

- Short notes start around 25%.
- Sustained notes rise toward 50%.
- Large pitch jumps use approximately 35–40%.

The explicit presets override Auto: Slow = 65%, Medium = 45%, Fast = 25%. The percentages feed the bowed-string glide-time curve; they are not global mixer controls.

## Effects behavior

Vibrato and Tremolo are per-note effects. The existing bowed-string algorithms remain in place. Vibrato uses the existing pitch-bend generator; Tremolo uses the existing bow-stroke volume modulation and bow-reversal behavior. They no longer replace the note's articulation.

The internal `VIBRATO` and `TREMOLO` enum slots are intentionally retained because the Violin `STYLE` table is indexed by that enum. They are hidden from the app's articulation menus. The Smart articulation resolver now chooses Sustain for long unaccented notes instead of choosing Vibrato.

## Project compatibility

New notes store the portamento preset and effect in their note record. Existing project files still load. Legacy notes marked with the old Vibrato or Tremolo articulation are migrated to Sustain plus the corresponding effect. Old global portamento knob values are ignored; new notes use Auto.

## Verification

The native C++ regression test passes, including per-note effect and Auto/preset portamento checks. The Android Gradle/Kotlin build could not be run in this environment because Gradle 8.9 was not cached and `services.gradle.org` could not be resolved.
