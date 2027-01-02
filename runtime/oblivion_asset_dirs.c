#include "oblivion_asset_dirs.h"
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <time.h>

// Bound both the space and lifetime of misses. Never cache empty directories,
// individual files, save paths, permissions errors or failed archive reads.
enum { SLOTS = 128, KEY_SIZE = 256, TTL_MS = 2000 };
static struct {
    char name[KEY_SIZE];
    uint64_t expires;
    unsigned generation;
} missing[SLOTS];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static unsigned generation, hits;

void oblivion_asset_dirs_changed(void) {
    pthread_mutex_lock(&lock);
    ++generation;
    pthread_mutex_unlock(&lock);
}

unsigned oblivion_asset_dirs_hits(void) {
    return __atomic_load_n(&hits, __ATOMIC_RELAXED);
}

DIR *oblivion_open_asset_dir(char *dir, int (*resolve)(char *)) {
    // Keep exact case in the key. Loose mods can use different case on disk.
    size_t len = strlen(dir);
    struct timespec ts;
    if (len >= KEY_SIZE || strncasecmp(dir, "Data/", 5) || strstr(dir, "..") ||
            clock_gettime(CLOCK_MONOTONIC, &ts)) {
        resolve(dir);
        return opendir(dir);
    }

    uint64_t now = (uint64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
    unsigned hash = 2166136261u;
    for (size_t i = 0; i < len; ++i) hash = (hash ^ (unsigned char)dir[i]) * 16777619u;
    unsigned slot = hash % SLOTS;
    pthread_mutex_lock(&lock);
    unsigned epoch = generation;
    int skip = missing[slot].generation == epoch && now < missing[slot].expires &&
               !strcmp(missing[slot].name, dir);
    pthread_mutex_unlock(&lock);
    if (skip) {
        __atomic_fetch_add(&hits, 1, __ATOMIC_RELAXED);
        errno = ENOENT;
        return NULL;
    }

    // resolve may fix the spelling. Do not hold the cache lock across storage I/O.
    char key[KEY_SIZE];
    memcpy(key, dir, len + 1);
    resolve(dir);
    DIR *d = opendir(dir);
    if (!d && errno == ENOENT) {
        pthread_mutex_lock(&lock);
        if (epoch == generation) {
            memcpy(missing[slot].name, key, len + 1);
            missing[slot].expires = now + TTL_MS;
            missing[slot].generation = epoch;
        }
        pthread_mutex_unlock(&lock);
        errno = ENOENT;
    }
    return d;
}
