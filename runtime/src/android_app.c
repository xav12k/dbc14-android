/* What the app's Java code calls in the runtime (com.dbc14.volvisionmods.WdActivity, the GALVAN app's game screen).
 * The GALVAN app's calls, answered by this (32-bit, Direct3D 9) runtime: the touch pad, keys, the finger-as-mouse, the
 * battery's temperature and the start screen's counters. GALVAN's unlock buttons have nothing to do here. */
#ifdef __ANDROID__
#include <jni.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

extern uint32_t g_frames;                                     /* frames presented (hle_xinput.c) */
void usf_touch_pad(int buttons, int lt, int rt, int lx, int ly, int rx, int ry, int present);
void usf_key(uint32_t vk, int down);
void usf_touch_mouse(int what, float fx, float fy);
int usf_cursor_shown(void);
volatile int usf_battery_tenths;                              /* the battery's temperature, tenths of a degree */

#define J(name) Java_com_dbc14_volvisionmods_WdActivity_##name

JNIEXPORT void JNICALL J(nativeSetPad)(JNIEnv *e, jclass k, jint buttons, jint lt, jint rt, jint lx, jint ly, jint rx, jint ry) {
    (void)e; (void)k;
    usf_touch_pad(buttons, lt, rt, lx, ly, rx, ry, 1);
}
JNIEXPORT void JNICALL J(nativeTap)(JNIEnv *e, jclass k, jfloat x, jfloat y) {
    (void)e; (void)k;
    usf_touch_mouse(1, x, y);
    usleep(60000);
    usf_touch_mouse(2, x, y);
}
JNIEXPORT void JNICALL J(nativeMouse)(JNIEnv *e, jclass k, jint what, jfloat x, jfloat y) {
    (void)e; (void)k;
    usf_touch_mouse(what, x, y);
}
JNIEXPORT void JNICALL J(nativeBattery)(JNIEnv *e, jclass k, jint tenths) {
    (void)e; (void)k;
    usf_battery_tenths = tenths;
}
JNIEXPORT jboolean JNICALL J(nativePointer)(JNIEnv *e, jclass k) {
    (void)e; (void)k;
    return usf_cursor_shown() ? JNI_TRUE : JNI_FALSE;
}
JNIEXPORT void JNICALL J(nativeLook)(JNIEnv *e, jclass k, jfloat dx, jfloat dy) {
    (void)e; (void)k; (void)dx; (void)dy;                     /* (the game is played with the pad: no mouse look) */
}
JNIEXPORT void JNICALL J(nativeKey)(JNIEnv *e, jclass k, jint vk, jboolean down) {
    (void)e; (void)k;
    if (vk) usf_key((uint32_t)vk, down ? 1 : 0);
}
static void *type_thread(void *arg) {                         /* a text for the game's own text box, as if typed */
    uint16_t *t = arg;
    for (int i = 0; t[i]; i++) {
        uint32_t c = t[i];
        uint32_t vk = c >= 'a' && c <= 'z' ? c - 32 : (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' ? c : 0;
        if (vk) { usf_key(vk, 1); usleep(20000); usf_key(vk, 0); usleep(25000); }
    }
    free(t);
    return NULL;
}
JNIEXPORT void JNICALL J(nativeType)(JNIEnv *e, jclass k, jstring text) {
    (void)k;
    jsize n = text ? (*e)->GetStringLength(e, text) : 0;
    if (n <= 0 || n > 400) return;
    uint16_t *t = calloc((size_t)n + 1, 2);
    if (!t) return;
    (*e)->GetStringRegion(e, text, 0, n, (jchar *)t);
    pthread_t th;
    if (pthread_create(&th, NULL, type_thread, t) == 0) pthread_detach(th); else free(t);
}
JNIEXPORT jintArray JNICALL J(nativeUnlock)(JNIEnv *e, jclass k, jint what) {
    (void)k; (void)what;
    jint v[3] = {0, 0, 0};                                    /* GALVAN's unlock buttons: not for this game */
    jintArray out = (*e)->NewIntArray(e, 3);
    if (out) (*e)->SetIntArrayRegion(e, out, 0, 3, v);
    return out;
}
/* the start screen's counters: { translated, cached, frames shown, 0, 0, 0, 0 }: the "starting" box goes at the first frame */
extern void usf_jit_counts(uint64_t *translated) __attribute__((weak));
JNIEXPORT jlongArray JNICALL J(nativeBootStats)(JNIEnv *e, jclass k) {
    (void)k;
    uint64_t tr = 0;
    if (usf_jit_counts) usf_jit_counts(&tr);
    jlong v[7] = {(jlong)tr, 0, (jlong)g_frames, 0, 0, 0, 0};
    jlongArray out = (*e)->NewLongArray(e, 7);
    if (out) (*e)->SetLongArrayRegion(e, out, 0, 7, v);
    return out;
}
JNIEXPORT jint JNICALL J(nativeFrames)(JNIEnv *e, jclass k) {
    (void)e; (void)k;
    return (jint)g_frames;
}
#else
typedef int usf_android_app_unused;
#endif
