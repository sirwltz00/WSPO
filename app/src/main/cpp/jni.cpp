#include <jni.h>
#include "engine/renderer.h"
#include <algorithm>
extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_waltzeria_wspo_MainActivity_renderWav(JNIEnv* env, jobject, jintArray notes, jint bpm, jint sr,
                                               jfloatArray knobs, jfloatArray bends, jintArray curve) {
    std::vector<jint> n(env->GetArrayLength(notes)), c(env->GetArrayLength(curve));
    std::vector<float> b(env->GetArrayLength(bends));
    float k[10] = {};
    env->GetIntArrayRegion(notes, 0, jsize(n.size()), n.data());
    env->GetIntArrayRegion(curve, 0, jsize(c.size()), c.data());
    env->GetFloatArrayRegion(bends, 0, jsize(b.size()), b.data());
    env->GetFloatArrayRegion(knobs, 0, 10, k);
    auto w = wspo::renderWav(n.data(), int(n.size()), bpm, sr, k, b.empty() ? nullptr : b.data(), c.data(), int(c.size()));
    jbyteArray out = env->NewByteArray(jsize(w.size()));
    if (out) env->SetByteArrayRegion(out, 0, jsize(w.size()), reinterpret_cast<const jbyte*>(w.data()));
    return out;
}
extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_waltzeria_wspo_MainActivity_autoBend(JNIEnv* env, jobject, jint midi, jint start, jint len, jint art,
                                              jint bpm, jfloat depth, jfloat rate) {
    auto p = wspo::autoBend(midi, start, len, art < 0 ? wspo::SMART : art, bpm, depth, rate);
    jfloatArray out = env->NewFloatArray(jsize(p.size()));
    if (out) env->SetFloatArrayRegion(out, 0, jsize(p.size()), p.data());
    return out;
}
extern "C" JNIEXPORT jintArray JNICALL
Java_com_waltzeria_wspo_MainActivity_slurs(JNIEnv* env, jobject, jintArray notes, jint bpm) {
    std::vector<jint> n(env->GetArrayLength(notes));
    env->GetIntArrayRegion(notes, 0, jsize(n.size()), n.data());
    auto from = wspo::slurs(n.data(), int(n.size()), bpm);
    jintArray out = env->NewIntArray(jsize(from.size()));
    if (out) env->SetIntArrayRegion(out, 0, jsize(from.size()), from.data());
    return out;
}
// A held key: blocks of 16-bit stereo go to Voice.write(), which returns 0 hold, 1 released, 2 stop.
extern "C" JNIEXPORT void JNICALL
Java_com_waltzeria_wspo_MainActivity_hold(JNIEnv* env, jobject, jint midi, jint vel, jint art, jint sr,
                                          jfloatArray knobs, jobject voice) {
    float k[10] = {};
    env->GetFloatArrayRegion(knobs, 0, 10, k);
    jmethodID write = env->GetMethodID(env->GetObjectClass(voice), "write", "([B)I");
    if (!write) return;
    jbyteArray pcm = env->NewByteArray(4096);
    std::vector<int16_t> s(2048);
    wspo::hold(midi, vel, art, sr, k, [&](std::vector<float>& block) {
        for (size_t i = 0; i < s.size(); ++i) s[i] = int16_t(std::clamp(block[i], -1.f, 1.f) * 32767);
        env->SetByteArrayRegion(pcm, 0, 4096, reinterpret_cast<const jbyte*>(s.data()));
        int state = env->CallIntMethod(voice, write, pcm);
        return env->ExceptionCheck() ? 2 : state;
    });
}
