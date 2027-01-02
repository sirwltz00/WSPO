# Build status (Viola integration and native instrument discovery)

**Passed:**
- Host DSP test suite compiled with `g++ -std=c++17 -O2` and passed.
- Added Viola coverage: verified C3/G3/D4/A4 string selection, non-silent rendering, and a different rendered tone from Violin.
- Compiled `jni.cpp` to an object against the JDK JNI headers and a minimal Oboe API stub to validate C++/JNI signatures and the live engine integration.
- Tested CMake header discovery with a temporary third implementation header; the generated registry detected it automatically, then returned to the two real engines after removal.

**Not verified in this environment:**
- Full Gradle/Android NDK APK build. The Gradle wrapper could not download Gradle because this environment has no network access, and no Android SDK/NDK is installed here.
- Playback on a physical Android device or subjective listening tests.

The native registry reports Viola and Violin as implemented. Other instrument headers remain placeholders until they implement the `wspo::Instrument` interface and discovery metadata.
