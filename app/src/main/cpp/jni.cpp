#include <jni.h>
#include "violin.h"
extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_waltzeria_wspo_MainActivity_renderWav(JNIEnv* env, jobject, jintArray notes, jint bpm, jint sr) {
    jsize n = env->GetArrayLength(notes);
    std::vector<jint> v(n);
    env->GetIntArrayRegion(notes, 0, n, v.data());
    auto w = wspo::renderWav(v.data(), n, bpm, sr);
    jbyteArray out = env->NewByteArray(jsize(w.size()));
    if (out) env->SetByteArrayRegion(out, 0, jsize(w.size()), reinterpret_cast<const jbyte*>(w.data()));
    return out;
}
