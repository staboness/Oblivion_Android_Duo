/* Host fixture for the actual game INI writer. Use a private temporary directory. */
#include "rt.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

char g_game_dir[1024];
static char path[1100];
extern int oblivion_save_mouse_sensitivity(float gain);

int rt_host_path(const char *win, char *out, size_t size) {
    assert(strstr(win, "Documents\\My Games\\Oblivion\\Oblivion.ini"));
    assert(strlen(path) < size);
    snprintf(out, size, "%s", path);
    return 1;
}

int main(void) {
    char tmp[] = "/tmp/duo-ini-XXXXXX";
    assert(mkdtemp(tmp));
    snprintf(path, sizeof path, "%s/Oblivion.ini", tmp);
    FILE *f = fopen(path, "wb");
    assert(f);
    fputs("[Controls]\r\nbInvertY=1\r\n[Display]\r\niSize W=1440\r\n", f);
    assert(!fclose(f));
    assert(oblivion_save_mouse_sensitivity(.002f));
    assert(oblivion_save_mouse_sensitivity(.0043f));
    f = fopen(path, "rb");
    char data[1024] = {0};
    assert(f && fread(data, 1, sizeof data - 1, f));
    fclose(f);
    char *start = strstr(data, "[Controls]"), *entry = strstr(data, "fMouseSensitivity=");
    char *end = strstr(data, "[Display]");
    assert(start && entry && end && start < entry && entry < end);
    assert(!strstr(entry + 1, "fMouseSensitivity="));
    assert(strtof(strchr(entry, '=')+1, NULL) == .0043f);
    assert(strstr(start, "bInvertY=1") && strstr(end, "iSize W=1440"));
    unlink(path);
    rmdir(tmp);
    puts("Native INI persistence passed");
    return 0;
}
