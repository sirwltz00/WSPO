# Build status (0.5, compile fix)
Fixed: a line break inside a string literal that stopped compileDebugKotlin.
Passed here: Kotlin type check of MainActivity.kt (compiler 2.2.21, language version 2.0) against desktop Compose libraries and android-34, with small stand-ins for androidx.activity and androidx.core.
**Not run here:** the Gradle/Android build itself, and any device test.
