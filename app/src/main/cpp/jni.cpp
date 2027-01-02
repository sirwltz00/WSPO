#include <jni.h>
#include "engine/realtime.h"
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
// Live playing (Oboe)
static wspo::Engine live;
extern "C" JNIEXPORT jint JNICALL
Java_com_waltzeria_wspo_MainActivity_noteOn(JNIEnv* env, jobject, jint midi, jint vel, jint art, jfloatArray knobs) {
    float k[10] = {};
    env->GetFloatArrayRegion(knobs, 0, 10, k);
    return live.noteOn(midi, vel, art, k);
}
extern "C" JNIEXPORT void JNICALL
Java_com_waltzeria_wspo_MainActivity_noteOff(JNIEnv*, jobject, jint voice) { live.noteOff(voice); }
extern "C" JNIEXPORT void JNICALL
Java_com_waltzeria_wspo_MainActivity_noteExpression(JNIEnv*, jobject, jint voice, jfloat x) { live.expression(voice, x); }
extern "C" JNIEXPORT void JNICALL
Java_com_waltzeria_wspo_MainActivity_controls(JNIEnv* env, jobject, jfloatArray knobs) {
    float k[10] = {};
    env->GetFloatArrayRegion(knobs, 0, 10, k);
    live.controls(k);
}
extern "C" JNIEXPORT void JNICALL
Java_com_waltzeria_wspo_MainActivity_stopLive(JNIEnv*, jobject) { live.stop(); }
extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_waltzeria_wspo_MainActivity_pitchTrace(JNIEnv* env, jobject, jintArray notes, jint bpm, jfloatArray knobs,
                                                jfloatArray bends) {
    std::vector<jint> n(env->GetArrayLength(notes));
    std::vector<float> b(env->GetArrayLength(bends));
    float k[10] = {};
    env->GetIntArrayRegion(notes, 0, jsize(n.size()), n.data());
    env->GetFloatArrayRegion(bends, 0, jsize(b.size()), b.data());
    env->GetFloatArrayRegion(knobs, 0, 10, k);
    auto p = wspo::pitchTrace(n.data(), int(n.size()), bpm, k, b.empty() ? nullptr : b.data());
    jfloatArray out = env->NewFloatArray(jsize(p.size()));
    if (out) env->SetFloatArrayRegion(out, 0, jsize(p.size()), p.data());
    return out;
}
