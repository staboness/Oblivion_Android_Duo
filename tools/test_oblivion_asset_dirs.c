// cc -std=gnu11 -Iruntime tools/test_oblivion_asset_dirs.c runtime/oblivion_asset_dirs.c -pthread -o /tmp/test-asset-dirs
#include "oblivion_asset_dirs.h"
#include <assert.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static unsigned probes;
static int resolve(char *dir) {
    ++probes;
    if (!strcmp(dir, "data/fx")) strcpy(dir, "Data/FX");
    return access(dir, F_OK) == 0;
}

static DIR *lookup(const char *path) {
    char copy[1024];
    strcpy(copy, path);
    return oblivion_open_asset_dir(copy, resolve);
}

int main(void) {
    char tmp[] = "/tmp/duo-asset-dirs-XXXXXX";
    assert(mkdtemp(tmp) && !chdir(tmp));
    assert(!mkdir("Data", 0700));
    assert(!lookup("data/fx") && errno == ENOENT);
    assert(!lookup("data/fx") && errno == ENOENT);
    assert(probes == 1 && oblivion_asset_dirs_hits() == 1);
    assert(!lookup("Saves") && !lookup("Saves") && probes == 3);

    // A guest mutation invalidates outstanding misses immediately.
    assert(!mkdir("Data/FX", 0700));
    oblivion_asset_dirs_changed();
    DIR *dir = lookup("data/fx");
    assert(dir && probes == 4);
    closedir(dir);
    assert(!rmdir("Data/FX"));
    assert(!lookup("data/fx") && probes == 5);

    // External changes also become visible, even under continuous probing.
    assert(!mkdir("Data/FX", 0700));
    assert(!lookup("data/fx") && probes == 5);
    sleep(2);
    dir = lookup("data/fx");
    assert(dir && probes == 6);
    closedir(dir);
    assert(!rmdir("Data/FX") && !rmdir("Data"));
    assert(!chdir("/") && !rmdir(tmp));
    return 0;
}
