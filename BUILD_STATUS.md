# Build status (instrument/articulation split)
Rendered audio is bit-for-bit identical to before the split. C++ host tests pass; every header compiles alone; the engine compiles with Clang for ARM64 Linux.
**Not run:** Gradle/NDK Android build, jni.cpp compile (no jni.h here), device test. Kotlin unchanged.
