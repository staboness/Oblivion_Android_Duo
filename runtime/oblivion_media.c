/* Android bridge for the audio-only DirectShow graph interfaces used by
 * Oblivion. Files are resolved through the existing guest path mapping.
 * MediaPlayer decodes the user's own local files; no audio assets bundled. */
#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_audio_com.h"
#include <SDL2/SDL_system.h>
#include <jni.h>
#include <math.h>
#include <limits.h>
#include <sys/stat.h>

typedef struct {
    jobject player;
    pthread_mutex_t lock;
    unsigned views;
    int state, volume, balance, completed;
} MediaGraph;

static HComClass graph_class, control_class, position_class, audio_class, event_class;
static pthread_once_t class_once = PTHREAD_ONCE_INIT;
static pthread_mutex_t com_lock = PTHREAD_MUTEX_INITIALIZER;
static const uint8_t filter_graph_clsid[] = {
    0xb3,0xeb,0x36,0xe4,0x4f,0x52,0xce,0x11,0x9f,0x53,0x00,0x20,0xaf,0x0b,0xa7,0x70
};
static const uint8_t ds_iid_tail[] = {
    0xd4,0x0a,0xce,0x11,0xb0,0x3a,0x00,0x20,0xaf,0x0b,0xa7,0x70
};
static const uint8_t unknown_iid[] = {
    0,0,0,0,0,0,0,0,0xc0,0,0,0,0,0,0,0x46
};

static JNIEnv *media_env(void) { return (JNIEnv *)SDL_AndroidGetJNIEnv(); }
static int jni_ok(JNIEnv *env) {
    if (!env || !(*env)->ExceptionCheck(env)) return env != NULL;
    (*env)->ExceptionClear(env);
    return 0;
}
static jmethodID method(JNIEnv *env, jobject player, const char *name, const char *sig) {
    jclass cls = (*env)->GetObjectClass(env, player);
    jmethodID id = cls ? (*env)->GetMethodID(env, cls, name, sig) : NULL;
    if (cls) (*env)->DeleteLocalRef(env, cls);
    return jni_ok(env) ? id : NULL;
}
static int call_void(JNIEnv *env, jobject p, const char *name) {
    jmethodID id = p && env ? method(env, p, name, "()V") : NULL;
    if (!id) return 0;
    (*env)->CallVoidMethod(env, p, id);
    return jni_ok(env);
}
static int call_int(JNIEnv *env, jobject p, const char *name) {
    jmethodID id = p && env ? method(env, p, name, "()I") : NULL;
    if (!id) return -1;
    int v = (*env)->CallIntMethod(env, p, id);
    return jni_ok(env) ? v : -1;
}
static int playing(MediaGraph *g) {
    JNIEnv *env = media_env();
    jmethodID id = env && g->player ? method(env, g->player, "isPlaying", "()Z") : NULL;
    if (!id) return 0;
    int v = (*env)->CallBooleanMethod(env, g->player, id);
    return jni_ok(env) && v;
}
static int seek(MediaGraph *g, int ms) {
    JNIEnv *env = media_env();
    jmethodID id = env && g->player ? method(env, g->player, "seekTo", "(I)V") : NULL;
    if (!id) return 0;
    (*env)->CallVoidMethod(env, g->player, id, (jint)ms);
    return jni_ok(env);
}
static void release_player(MediaGraph *g) {
    if (!g->player) return;
    JNIEnv *env = media_env();
    if (env) {
        call_void(env, g->player, "release");
        (*env)->DeleteGlobalRef(env, g->player);
    }
    g->player = NULL;
    g->state = g->completed = 0;
}
static void gain(MediaGraph *g) {
    JNIEnv *env = media_env();
    jmethodID id = env && g->player ? method(env, g->player, "setVolume", "(FF)V") : NULL;
    if (!id) return;
    float amp = g->volume <= -10000 ? 0.0f : powf(10.0f, g->volume / 2000.0f);
    float l = amp * (g->balance > 0 ? powf(10.0f, -g->balance / 2000.0f) : 1);
    float r = amp * (g->balance < 0 ? powf(10.0f, g->balance / 2000.0f) : 1);
    (*env)->CallVoidMethod(env, g->player, id, l, r);
    jni_ok(env);
}

/* Convert Windows UTF-16 paths to UTF-8 before normal guest path resolution. */
static int path_from_wide(uint32_t wide, char *out, size_t cap) {
    if (!wide) return 0;
    size_t n = 0;
    for (unsigned i = 0; i < 1024; ++i) {
        unsigned ch = M16(wide + i * 2u);
        if (!ch) { out[n] = 0; return n != 0; }
        if (ch >= 0xd800 && ch <= 0xdbff) {
            unsigned next = M16(wide + (++i) * 2u);
            if (next < 0xdc00 || next > 0xdfff) return 0;
            ch = 0x10000 + ((ch - 0xd800) << 10) + next - 0xdc00;
        } else if (ch >= 0xdc00 && ch <= 0xdfff) return 0;
        if (n + 4 >= cap) return 0;
        if (ch < 0x80) out[n++] = (char)ch;
        else if (ch < 0x800) {
            out[n++] = (char)(0xc0 | (ch >> 6)); out[n++] = (char)(0x80 | (ch & 63));
        } else if (ch < 0x10000) {
            out[n++] = (char)(0xe0 | (ch >> 12)); out[n++] = (char)(0x80 | ((ch >> 6) & 63)); out[n++] = (char)(0x80 | (ch & 63));
        } else {
            out[n++] = (char)(0xf0 | (ch >> 18)); out[n++] = (char)(0x80 | ((ch >> 12) & 63));
            out[n++] = (char)(0x80 | ((ch >> 6) & 63)); out[n++] = (char)(0x80 | (ch & 63));
        }
    }
    return 0;
}
static int render_file(MediaGraph *g, uint32_t wide) {
    char win[1024], path[1024], absolute[PATH_MAX];
    struct stat st;
    if (!path_from_wide(wide, win, sizeof win) ||
        !rt_host_path(win, path, sizeof path) || !realpath(path, absolute) ||
        stat(absolute, &st) || !S_ISREG(st.st_mode)) return 0;
    JNIEnv *env = media_env();
    if (!env) return 0;
    release_player(g);
    jclass cls = (*env)->FindClass(env, "android/media/MediaPlayer");
    if (!jni_ok(env) || !cls) return 0;
    jmethodID ctor = (*env)->GetMethodID(env, cls, "<init>", "()V");
    jobject p = ctor ? (*env)->NewObject(env, cls, ctor) : NULL;
    (*env)->DeleteLocalRef(env, cls);
    if (!jni_ok(env) || !p) return 0;
    g->player = (*env)->NewGlobalRef(env, p);
    (*env)->DeleteLocalRef(env, p);
    if (!g->player || !jni_ok(env)) return 0;
    /* Use the real local path, never a network URL. */
    jmethodID source = method(env, g->player, "setDataSource", "(Ljava/lang/String;)V");
    jstring file = (*env)->NewStringUTF(env, absolute);
    if (source && file) (*env)->CallVoidMethod(env, g->player, source, file);
    int ok = source && file && jni_ok(env);
    if (file) (*env)->DeleteLocalRef(env, file);
    if (ok) ok = call_void(env, g->player, "prepare");
    if (!ok) { release_player(g); return 0; }
    gain(g);
    static unsigned opens;
    if (__atomic_fetch_add(&opens, 1, __ATOMIC_RELAXED) < 20)
        LOG("audio: DirectShow local media prepared (%d ms)", call_int(env, g->player, "getDuration"));
    return 1;
}

#define G ((MediaGraph *)audio_com_host(ARG(0)))
SHIM(media_query) {
    uint32_t iid = ARG(1), out = ARG(2);
    if (!iid || !out) RET(0x80070057u, 3);
    HComClass *type = NULL;
    if (guid_eq(iid, unknown_iid)) type = &graph_class;
    else if (!memcmp(MEM + iid + 4, ds_iid_tail, sizeof ds_iid_tail)) {
        switch (M32(iid)) {
            case 0x56a868a9: type = &graph_class; break;
            case 0x56a868b1: type = &control_class; break;
            case 0x56a868b2: type = &position_class; break;
            case 0x56a868b3: type = &audio_class; break;
            case 0x56a868b6: type = &event_class; break;
        }
    }
    if (!type) { M32(out) = 0; RET(E_NOINTERFACE_, 3); }
    MediaGraph *g = G;
    pthread_mutex_lock(&com_lock);
    M32(out) = audio_com_new(type, g);
    if (M32(out)) g->views++;
    pthread_mutex_unlock(&com_lock);
    RET(M32(out) ? 0 : 0x8007000eu, 3);
}
SHIM(media_addref) { pthread_mutex_lock(&com_lock); uint32_t n = audio_com_addref(ARG(0)); pthread_mutex_unlock(&com_lock); RET(n, 1); }
SHIM(media_release) {
    MediaGraph *g = G; uint32_t n;
    pthread_mutex_lock(&com_lock);
    int destroy = audio_com_release(ARG(0), &n) && --g->views == 0;
    pthread_mutex_unlock(&com_lock);
    if (destroy) { release_player(g); pthread_mutex_destroy(&g->lock); free(g); }
    RET(n, 1);
}
#define STUB(n) SHIM(notimpl##n) { RET(E_NOTIMPL_, n); }
STUB(1) STUB(2) STUB(3) STUB(4) STUB(5) STUB(6) STUB(9)
#undef STUB

SHIM(graph_render) {
    MediaGraph *g = G; pthread_mutex_lock(&g->lock);
    int ok = render_file(g, ARG(1));
    pthread_mutex_unlock(&g->lock);
    RET(ok ? 0 : E_FAIL_, 3);
}
SHIM(control_render) {
    MediaGraph *g = G; pthread_mutex_lock(&g->lock);
    int ok = render_file(g, ARG(1));
    pthread_mutex_unlock(&g->lock);
    RET(ok ? 0 : E_FAIL_, 2);
}
SHIM(control_run) {
    MediaGraph *g = G; pthread_mutex_lock(&g->lock);
    if (g->completed) seek(g, 0);
    int ok = call_void(media_env(), g->player, "start");
    if (ok) { g->state = 2; g->completed = 0; }
    pthread_mutex_unlock(&g->lock);
    RET(ok ? 0 : E_FAIL_, 1);
}
static void pause_graph(MediaGraph *g, int state) {
    pthread_mutex_lock(&g->lock);
    if (playing(g)) call_void(media_env(), g->player, "pause");
    g->state = state;
    pthread_mutex_unlock(&g->lock);
}
SHIM(control_pause) { pause_graph(G, 1); RET(0, 1); }
SHIM(control_stop) { pause_graph(G, 0); RET(0, 1); }
SHIM(control_state) {
    MediaGraph *g = G; pthread_mutex_lock(&g->lock);
    if (ARG(2)) M32(ARG(2)) = g->state;
    pthread_mutex_unlock(&g->lock);
    RET(0, 3);
}
static double seconds_arg(CPU *c) {
    uint64_t bits = ARG(1) | ((uint64_t)ARG(2) << 32);
    double d; memcpy(&d, &bits, sizeof d); return d;
}
static void store_seconds(uint32_t out, double d) { if (out) memcpy(MEM + out, &d, sizeof d); }
SHIM(position_duration) {
    MediaGraph *g = G; pthread_mutex_lock(&g->lock);
    int ms = call_int(media_env(), g->player, "getDuration");
    pthread_mutex_unlock(&g->lock);
    store_seconds(ARG(1), ms > 0 ? ms / 1000.0 : 0);
    RET(ms >= 0 ? 0 : E_FAIL_, 2);
}
SHIM(position_set) {
    MediaGraph *g = G; double d = seconds_arg(c);
    if (!isfinite(d) || d < 0 || d > INT_MAX / 1000.0) RET(0x80070057u, 3);
    pthread_mutex_lock(&g->lock);
    int ok = seek(g, (int)(d * 1000)); if (ok) g->completed = 0;
    pthread_mutex_unlock(&g->lock);
    RET(ok ? 0 : E_FAIL_, 3);
}
SHIM(position_get) {
    MediaGraph *g = G; pthread_mutex_lock(&g->lock);
    int ms = call_int(media_env(), g->player, "getCurrentPosition");
    pthread_mutex_unlock(&g->lock);
    store_seconds(ARG(1), ms > 0 ? ms / 1000.0 : 0);
    RET(ms >= 0 ? 0 : E_FAIL_, 2);
}
SHIM(position_zero) { store_seconds(ARG(1), 0); RET(0, 2); }
SHIM(position_rate) { store_seconds(ARG(1), 1); RET(0, 2); }
SHIM(position_can_seek) { if (ARG(1)) M32(ARG(1)) = (uint32_t)-1; RET(0, 2); }
SHIM(audio_set_volume) {
    MediaGraph *g = G; int v = (int)ARG(1);
    pthread_mutex_lock(&g->lock); g->volume = v < -10000 ? -10000 : v > 0 ? 0 : v; gain(g);
    pthread_mutex_unlock(&g->lock); RET(0, 2);
}
SHIM(audio_get_volume) {
    MediaGraph *g = G; pthread_mutex_lock(&g->lock); if (ARG(1)) M32(ARG(1)) = g->volume;
    pthread_mutex_unlock(&g->lock); RET(0, 2);
}
SHIM(audio_set_balance) {
    MediaGraph *g = G; int v = (int)ARG(1);
    pthread_mutex_lock(&g->lock); g->balance = v < -10000 ? -10000 : v > 10000 ? 10000 : v; gain(g);
    pthread_mutex_unlock(&g->lock); RET(0, 2);
}
SHIM(audio_get_balance) {
    MediaGraph *g = G; pthread_mutex_lock(&g->lock); if (ARG(1)) M32(ARG(1)) = g->balance;
    pthread_mutex_unlock(&g->lock); RET(0, 2);
}
SHIM(event_get) {
    MediaGraph *g = G; pthread_mutex_lock(&g->lock);
    int complete = g->state == 2 && !g->completed && !playing(g);
    if (complete) {
        int pos = call_int(media_env(), g->player, "getCurrentPosition");
        int len = call_int(media_env(), g->player, "getDuration");
        complete = len > 0 && pos >= len - 150;
    }
    if (complete) { g->completed = 1; g->state = 0; }
    pthread_mutex_unlock(&g->lock);
    if (!complete) RET(0x80004004u /* E_ABORT */, 5);
    if (ARG(1)) M32(ARG(1)) = 1; /* EC_COMPLETE */
    if (ARG(2)) M32(ARG(2)) = 0;
    if (ARG(3)) M32(ARG(3)) = 0;
    RET(0, 5);
}
SHIM(event_free) { RET(0, 4); }

#define UNKNOWN shim_media_query, shim_media_addref, shim_media_release
#define DISPATCH UNKNOWN, shim_notimpl2, shim_notimpl4, shim_notimpl6, shim_notimpl9
static const ShimFn graph_fns[] = { UNKNOWN,
    shim_notimpl3, shim_notimpl2, shim_notimpl2, shim_notimpl3,
    shim_notimpl4, shim_notimpl2, shim_notimpl2, shim_notimpl1,
    shim_notimpl3, shim_notimpl2, shim_graph_render, shim_notimpl4,
    shim_notimpl2, shim_notimpl1, shim_notimpl1 };
static const ShimFn control_fns[] = { DISPATCH,
    shim_control_run, shim_control_pause, shim_control_stop, shim_control_state,
    shim_control_render, shim_notimpl3, shim_notimpl2, shim_notimpl2, shim_control_stop };
static const ShimFn position_fns[] = { DISPATCH,
    shim_position_duration, shim_position_set, shim_position_get, shim_position_duration,
    shim_notimpl3, shim_position_zero, shim_notimpl3, shim_notimpl3,
    shim_position_rate, shim_position_can_seek, shim_position_can_seek };
static const ShimFn audio_fns[] = { DISPATCH,
    shim_audio_set_volume, shim_audio_get_volume, shim_audio_set_balance, shim_audio_get_balance };
static const ShimFn event_fns[] = { DISPATCH,
    shim_notimpl2, shim_event_get, shim_notimpl3, shim_notimpl2, shim_notimpl2, shim_event_free };
#undef UNKNOWN
#undef DISPATCH

static void init_classes(void) {
#define INIT(k, name, f) hcom_class_init(&(k), name, f, sizeof f / sizeof f[0])
    INIT(graph_class, "IGraphBuilder", graph_fns);
    INIT(control_class, "IMediaControl", control_fns);
    INIT(position_class, "IMediaPosition", position_fns);
    INIT(audio_class, "IBasicAudio", audio_fns);
    INIT(event_class, "IMediaEvent", event_fns);
#undef INIT
}
int oblivion_media_create(uint32_t clsid, uint32_t iid, uint32_t *out) {
    if (!clsid || !iid || !out || !guid_eq(clsid, filter_graph_clsid) ||
        M32(iid) != 0x56a868a9 || memcmp(MEM + iid + 4, ds_iid_tail, sizeof ds_iid_tail)) return 0;
    extern int oblivion_audio_enabled(void);
    if (!oblivion_audio_enabled()) return 0;
    pthread_once(&class_once, init_classes);
    MediaGraph *g = calloc(1, sizeof *g);
    if (!g) return 0;
    pthread_mutex_init(&g->lock, NULL); g->views = 1;
    pthread_mutex_lock(&com_lock); *out = audio_com_new(&graph_class, g); pthread_mutex_unlock(&com_lock);
    if (!*out) { pthread_mutex_destroy(&g->lock); free(g); return 0; }
    return 1;
}
#endif
