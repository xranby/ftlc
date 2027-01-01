// MIT License, see LICENSE
#include <jni.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct thing { int n[2]; char *name; };

JNIEXPORT jlong JNICALL Java_Natives_make(JNIEnv *env, jclass c, jstring name) {
    struct thing *t = calloc(1, sizeof *t);
    const char *s = (*env)->GetStringUTFChars(env, name, NULL);
    t->name = strdup(s);
    (*env)->ReleaseStringUTFChars(env, name, s);
    return (jlong)(intptr_t)t;
}
JNIEXPORT jstring JNICALL Java_Natives_name(JNIEnv *env, jclass c, jlong at) {
    return at ? (*env)->NewStringUTF(env, ((struct thing *)(intptr_t)at)->name) : NULL;
}
JNIEXPORT jint JNICALL Java_Natives_sum(JNIEnv *env, jclass c, jintArray a, jboolean on, jbyte b, jchar ch, jshort s, jfloat f,
                                        jdouble d, jstring text) {
    jint v[3];
    (*env)->GetIntArrayRegion(env, a, 0, 3, v);
    return v[0] + v[1] + v[2] + on * 10 + b + ch + s + (jint)(f * 100) + (jint)(d * 10000) + (*env)->GetStringLength(env, text) * 100000;
}
JNIEXPORT jint JNICALL Java_Natives_mine(JNIEnv *env, jobject self, jint more) {
    jfieldID own = (*env)->GetFieldID(env, (*env)->GetObjectClass(env, self), "own", "I");
    return (*env)->GetIntField(env, self, own) + more;
}
JNIEXPORT void JNICALL Java_Natives_fill(JNIEnv *env, jclass c, jbyteArray to, jint from, jint n) {
    const jbyte some[4] = {9, 8, 7, 6};
    (*env)->SetByteArrayRegion(env, to, from, n, some);
}
JNIEXPORT jobjectArray JNICALL Java_Natives_pair(JNIEnv *env, jclass c, jobject a, jobject b) {
    jobjectArray two = (*env)->NewObjectArray(env, 2, (*env)->FindClass(env, "java/lang/Object"), a);
    (*env)->SetObjectArrayElement(env, two, 1, b);
    return two;
}
JNIEXPORT void JNICALL Java_Natives_refuse(JNIEnv *env, jclass c, jstring why) {
    const char *s = (*env)->GetStringUTFChars(env, why, NULL);
    (*env)->ThrowNew(env, (*env)->FindClass(env, "java/lang/IllegalStateException"), s);
    (*env)->ReleaseStringUTFChars(env, why, s);
}
