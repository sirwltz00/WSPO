# Build status (0.14, hardening)
Passed here: C++ host tests including NaN/DC, legato click and live-vs-offline level; live engine simulation under ThreadSanitizer; engine compiles against Oboe headers for ARM64; Kotlin type check with desktop Compose stand-ins; 92 pitch cases stable.
**Not run:** Gradle/NDK build, jni.cpp compile, device test, listening test.
Not done from the expansion prompt: the 24 instruments, family physics engines, ID registry, measured body IR, MainActivity split.
