# Build status
Run and passed: `g++ -std=c++17 -O2 app/src/test/cpp/test.cpp -o /tmp/t && /tmp/t` (finite and bounded output; pitch at G3, D4, A4, E5, C6, E6; WAV header and length).

**Not run:** Gradle build, NDK/JNI compile, GitHub workflow, any device test. No APK was built here (no Android SDK). Kotlin code is uncompiled.
