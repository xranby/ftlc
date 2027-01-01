/*
 * MIT License, see LICENSE
 *
 * For native methods in C or C++ that are compiled together with the Java program, see FTLC_JAVA_NATIVE:
 *   ftlc ... -include plugins/java/ftlc_jni.h natives.c Program.java
 * ftlc sees the whole program, and a call by a pointer finds the functions of that pointer's type. Those of the JNI are made
 * by the plugin, with types of its own: a cast to the type says that there may be others.
 */
#ifndef FTLC_JNI_H_
#define FTLC_JNI_H_

#include <jni.h>

#ifdef __cplusplus
#define FTLC_JNI_TYPE(name) decltype(JNINativeInterface_::name)
#else
#define FTLC_JNI_TYPE(name) __typeof__(((struct JNINativeInterface_*)0)->name)
#endif
#define FTLC_JNI_ALL(X) \
    X(GetVersion) X(FindClass) X(GetSuperclass) X(Throw) X(ThrowNew) X(ExceptionOccurred) X(ExceptionDescribe) \
    X(ExceptionClear) X(FatalError) X(PushLocalFrame) X(PopLocalFrame) X(NewGlobalRef) X(DeleteGlobalRef) \
    X(DeleteLocalRef) X(IsSameObject) X(NewLocalRef) X(EnsureLocalCapacity) X(AllocObject) X(GetObjectClass) \
    X(IsInstanceOf) X(GetMethodID) X(CallObjectMethodA) X(CallBooleanMethodA) X(CallByteMethodA) X(CallCharMethodA) \
    X(CallShortMethodA) X(CallIntMethodA) X(CallLongMethodA) X(CallFloatMethodA) X(CallDoubleMethodA) X(CallVoidMethodA) \
    X(GetFieldID) X(GetObjectField) X(GetBooleanField) X(GetByteField) X(GetCharField) X(GetShortField) X(GetIntField) \
    X(GetLongField) X(GetFloatField) X(GetDoubleField) X(SetObjectField) X(SetBooleanField) X(SetByteField) \
    X(SetCharField) X(SetShortField) X(SetIntField) X(SetLongField) X(SetFloatField) X(SetDoubleField) \
    X(GetStaticMethodID) X(CallStaticObjectMethodA) X(CallStaticBooleanMethodA) X(CallStaticByteMethodA) \
    X(CallStaticCharMethodA) X(CallStaticShortMethodA) X(CallStaticIntMethodA) X(CallStaticLongMethodA) \
    X(CallStaticFloatMethodA) X(CallStaticDoubleMethodA) X(CallStaticVoidMethodA) X(NewString) X(GetStringLength) \
    X(GetStringChars) X(ReleaseStringChars) X(NewStringUTF) X(GetStringUTFLength) X(GetStringUTFChars) \
    X(ReleaseStringUTFChars) X(GetArrayLength) X(NewObjectArray) X(GetObjectArrayElement) X(SetObjectArrayElement) \
    X(NewBooleanArray) X(NewByteArray) X(NewCharArray) X(NewShortArray) X(NewIntArray) X(NewLongArray) X(NewFloatArray) \
    X(NewDoubleArray) X(GetBooleanArrayElements) X(GetByteArrayElements) X(GetCharArrayElements) X(GetShortArrayElements) \
    X(GetIntArrayElements) X(GetLongArrayElements) X(GetFloatArrayElements) X(GetDoubleArrayElements) \
    X(ReleaseBooleanArrayElements) X(ReleaseByteArrayElements) X(ReleaseCharArrayElements) X(ReleaseShortArrayElements) \
    X(ReleaseIntArrayElements) X(ReleaseLongArrayElements) X(ReleaseFloatArrayElements) X(ReleaseDoubleArrayElements) \
    X(GetBooleanArrayRegion) X(GetByteArrayRegion) X(GetCharArrayRegion) X(GetShortArrayRegion) X(GetIntArrayRegion) \
    X(GetLongArrayRegion) X(GetFloatArrayRegion) X(GetDoubleArrayRegion) X(SetBooleanArrayRegion) X(SetByteArrayRegion) \
    X(SetCharArrayRegion) X(SetShortArrayRegion) X(SetIntArrayRegion) X(SetLongArrayRegion) X(SetFloatArrayRegion) \
    X(SetDoubleArrayRegion) X(MonitorEnter) X(MonitorExit) X(GetJavaVM) X(GetStringRegion) X(GetPrimitiveArrayCritical) \
    X(ReleasePrimitiveArrayCritical) X(GetStringCritical) X(ReleaseStringCritical) X(NewWeakGlobalRef) \
    X(DeleteWeakGlobalRef) X(ExceptionCheck) X(GetDirectBufferAddress) X(GetDirectBufferCapacity)
#define X(name) typedef char ftlc_jni_##name[sizeof((FTLC_JNI_TYPE(name))(void*)1)];
FTLC_JNI_ALL(X)
#undef X

#endif /* FTLC_JNI_H_ */
