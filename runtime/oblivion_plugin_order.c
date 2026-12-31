#include "oblivion_plugin_order.h"
#include <string.h>
#include <strings.h>

static char plugins[255][256];
static unsigned count;

void oblivion_order_reset(void) { count = 0; }

void oblivion_order_add(const char *name) {
    if (!name || count >= 255 || strchr(name, '/') || strchr(name, '\\')) return;
    size_t n = strlen(name);
    if (n <= 4 || n >= sizeof plugins[0]) return;
    if (strcasecmp(name + n - 4, ".esp") && strcasecmp(name + n - 4, ".esm")) return;
    memcpy(plugins[count++], name, n + 1);
}

time_t oblivion_plugin_time(const char *game_dir, const char *path, time_t original) {
    if (!count || !path || !game_dir) return original;
    if (*path == '/') {
        size_t n = strlen(game_dir);
        while (n && game_dir[n - 1] == '/') --n;
        if (!n || strncmp(path, game_dir, n) || path[n] != '/') return original;
        path += n + 1;
    }
    while (!strncmp(path, "./", 2)) path += 2;
    if (strncasecmp(path, "Data/", 5)) return original;
    const char *name = path + 5;
    while (*name == '/') ++name;
    if (strchr(name, '/')) return original;
    // Oblivion sorts by timestamp inside each master group. Use distinct
    // calendar days so rounding in its file APIs cannot produce ties.
    for (unsigned i = 0; i < count; ++i)
        if (!strcasecmp(name, plugins[i])) return (time_t)1136073600 + i * 86400;
    return original;
}
