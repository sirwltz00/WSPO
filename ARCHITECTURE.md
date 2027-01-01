# Sound engine layout (app/src/main/cpp)
    engine/dsp.h                 shared blocks: delay, resonators, noise, curves, limiter
    engine/note.h                note data
    engine/renderer.h            brings instrument, articulations and room together (offline and held keys)
    articulations/bowed_strings.h   Style/Technique interface, Smart, slurs, bow gestures, pluck, intonation
    articulations/{plucked_strings,woodwinds,brass,percussion,keyboards}.h   documentation only
    instruments/violin.h         violin values, friction, string, body, equaliser, voice
    instruments/<24 others>.h    documentation only
    reverb.h, jni.cpp            unchanged apart from jni's include

## Limits
The renderer still calls the violin directly; a second instrument will need an instrument interface.
The articulation list is bowed-only, in both C++ and Kotlin. Only jni.cpp, test.cpp and the five code headers are compiled.
