#include <jni.h>
#include "engine/realtime.h"

namespace {
std::vector<jint> ints(JNIEnv* e, jintArray a) {
    std::vector<jint> v(a ? size_t(e->GetArrayLength(a)) : 0);
    if (!v.empty()) e->GetIntArrayRegion(a, 0, jsize(v.size()), v.data());
    return v;
}
std::vector<float> floats(JNIEnv* e, jfloatArray a) {
    std::vector<float> v(a ? size_t(e->GetArrayLength(a)) : 0);
    if (!v.empty()) e->GetFloatArrayRegion(a, 0, jsize(v.size()), v.data());
    return v;
}
wspo::Params params(JNIEnv* e, jfloatArray a) {
    auto v = floats(e, a);
    return wspo::Params::from(v.data(), v.size());
}
void arrayParams(JNIEnv* e, jfloatArray a, float (&k)[wspo::Params::COUNT]) {
    wspo::Params d;
    float base[wspo::Params::COUNT] = {d.dynamics, d.expression, d.bowPressure, d.bowPosition,
                                      d.brightness, d.reverbAmount, 0};
    auto v = floats(e, a);
    for (size_t i = 0; i < wspo::Params::COUNT; ++i) k[i] = i < v.size() ? v[i] : base[i];
}
// Pitch points must hold, for each note, a count followed by that many pairs.
const float* checked(const std::vector<float>& b, size_t notes) {
    size_t p = 0;
    for (size_t i = 0; i < notes; ++i) {
        if (p >= b.size() || !(b[p] >= 0 && b[p] <= 4096)) return nullptr;
        p += 1 + 2 * size_t(b[p]);
    }
    return notes && p <= b.size() ? b.data() : nullptr;
}
jfloatArray toJava(JNIEnv* e, const std::vector<float>& v) {
    jfloatArray out = e->NewFloatArray(jsize(v.size()));
    if (out) e->SetFloatArrayRegion(out, 0, jsize(v.size()), v.data());
    return out;
}
wspo::Engine live;
}

#define WSPO(type, name) extern "C" JNIEXPORT type JNICALL Java_com_waltzeria_wspo_MainActivity_##name

WSPO(jobjectArray, nativeInstrumentCatalog)(JNIEnv* env, jobject) {
    const auto& catalog = wspo::instrumentCatalog();
    jclass stringClass = env->FindClass("java/lang/String");
    if (!stringClass) return nullptr;
    jobjectArray out = env->NewObjectArray(jsize(catalog.size()), stringClass, nullptr);
    if (!out) return nullptr;
    for (size_t i = 0; i < catalog.size(); ++i) {
        const auto& item = catalog[i];
        const std::string row = std::string(item.id) + "\t" + item.name + "\t" + item.category + "\t"
            + std::to_string(item.low) + "\t" + std::to_string(item.high) + "\t" + std::to_string(i);
        jstring value = env->NewStringUTF(row.c_str());
        if (value) {
            env->SetObjectArrayElement(out, jsize(i), value);
            env->DeleteLocalRef(value);
        }
    }
    env->DeleteLocalRef(stringClass);
    return out;
}

WSPO(jbyteArray, renderWav)(JNIEnv* env, jobject, jintArray notes, jint bpm, jint sr,
                            jfloatArray knobs, jfloatArray bends, jintArray curve,
                            jintArray trackEngines) {
    auto n = ints(env, notes), c = ints(env, curve), t = ints(env, trackEngines);
    auto b = floats(env, bends);
    auto kv = floats(env, knobs);
    auto w = wspo::renderWav(n.data(), int(n.size()), bpm > 0 ? bpm : 120,
        sr > 0 ? sr : 48000, params(env, knobs), checked(b, n.size() / 9),
        c.data(), int(c.size()), t.data(), int(t.size()),
        kv.size() > 7 ? kv.data() + 7 : nullptr, kv.size() > 7 ? int(kv.size()) - 7 : 0);
    jbyteArray out = env->NewByteArray(jsize(w.size()));
    if (out) env->SetByteArrayRegion(out, 0, jsize(w.size()), reinterpret_cast<const jbyte*>(w.data()));
    return out;
}

WSPO(jfloatArray, autoBend)(JNIEnv* env, jobject, jint midi, jint start, jint len,
                            jint art, jint bpm, jfloat depth, jfloat rate, jint engineIndex) {
    const int selected = engineIndex >= 0 && engineIndex < wspo::instrumentCount()
        ? engineIndex : wspo::defaultInstrumentIndex();
    return toJava(env, wspo::instrument(selected).autoBend(midi, start, len,
        art < 0 ? wspo::SMART : art, bpm > 0 ? bpm : 120, depth, rate));
}

WSPO(jintArray, slurs)(JNIEnv* env, jobject, jintArray notes, jint bpm) {
    auto n = ints(env, notes);
    auto from = wspo::slurs(n.data(), int(n.size()), bpm > 0 ? bpm : 120);
    jintArray out = env->NewIntArray(jsize(from.size()));
    if (out) env->SetIntArrayRegion(out, 0, jsize(from.size()), from.data());
    return out;
}

WSPO(jfloatArray, pitchTrace)(JNIEnv* env, jobject, jintArray notes, jint bpm,
                              jfloatArray knobs, jfloatArray bends, jintArray trackEngines) {
    auto n = ints(env, notes), t = ints(env, trackEngines);
    auto b = floats(env, bends);
    return toJava(env, wspo::pitchTrace(n.data(), int(n.size()), bpm > 0 ? bpm : 120,
        params(env, knobs), checked(b, n.size() / 9), t.data(), int(t.size())));
}

WSPO(jint, noteOn)(JNIEnv* env, jobject, jint midi, jint vel, jint art,
                   jint engineIndex, jfloatArray knobs) {
    float k[wspo::Params::COUNT];
    arrayParams(env, knobs, k);
    return live.noteOn(midi, vel, art, engineIndex, k);
}
WSPO(void, noteOff)(JNIEnv*, jobject, jint voice) { live.noteOff(voice); }
WSPO(void, noteExpression)(JNIEnv*, jobject, jint voice, jfloat x) { live.expression(voice, x); }
WSPO(void, controls)(JNIEnv* env, jobject, jfloatArray knobs) {
    float k[wspo::Params::COUNT]; arrayParams(env, knobs, k); live.controls(k);
}
WSPO(void, stopLive)(JNIEnv*, jobject) { live.stop(); }
