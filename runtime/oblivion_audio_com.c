#include "oblivion_audio_com.h"

#define AUDIO_OBJECTS 4096u
#define AUDIO_STRIDE 32u
typedef struct { void *owner; uint32_t refs; } AudioObject;
static AudioObject objects[AUDIO_OBJECTS];
static uint32_t arena;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static AudioObject *lookup(uint32_t guest) {
    if (!arena || guest < arena || guest - arena >= AUDIO_OBJECTS * AUDIO_STRIDE ||
        (guest - arena) % AUDIO_STRIDE) return NULL;
    AudioObject *o = &objects[(guest - arena) / AUDIO_STRIDE];
    return o->refs ? o : NULL;
}
uint32_t audio_com_new(HComClass *type, void *owner) {
    pthread_mutex_lock(&lock);
    if (!arena) arena = gvalloc(0, AUDIO_OBJECTS * AUDIO_STRIDE);
    uint32_t guest = 0;
    if (arena) {
        for (unsigned i = 0; i < AUDIO_OBJECTS; ++i) {
            if (objects[i].refs) continue;
            guest = arena + i * AUDIO_STRIDE;
            objects[i].owner = owner;
            objects[i].refs = 1;
            memset(MEM + guest, 0, AUDIO_STRIDE);
            M32(guest) = type->vtbl; M32(guest + 4) = 1;
            M32(guest + 8) = i;
            break;
        }
    }
    pthread_mutex_unlock(&lock);
    if (!guest) LOG("audio: COM object arena exhausted");
    return guest;
}
void *audio_com_host(uint32_t guest) {
    pthread_mutex_lock(&lock);
    AudioObject *o = lookup(guest);
    void *owner = o ? o->owner : NULL;
    pthread_mutex_unlock(&lock);
    return owner;
}
uint32_t audio_com_addref(uint32_t guest) {
    pthread_mutex_lock(&lock);
    AudioObject *o = lookup(guest);
    uint32_t refs = o ? ++o->refs : 0;
    if (o) M32(guest + 4) = refs;
    pthread_mutex_unlock(&lock);
    return refs;
}
int audio_com_release(uint32_t guest, uint32_t *left) {
    pthread_mutex_lock(&lock);
    AudioObject *o = lookup(guest);
    uint32_t refs = o ? --o->refs : 0;
    if (left) *left = refs;
    if (o) {
        M32(guest + 4) = refs;
        if (!refs) {
            o->owner = NULL;
            M32(guest) = 0xDEAD0001u;
        }
    }
    pthread_mutex_unlock(&lock);
    return o && !refs;
}
