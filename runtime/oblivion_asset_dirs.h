#pragma once

#include <dirent.h>

#ifdef __cplusplus
extern "C" {
#endif

// FindFirstFileA probes loose files before falling back to the game's archives.
// The caller passes a writable, slash-separated game-relative directory.
DIR *oblivion_open_asset_dir(char *dir, int (*resolve)(char *));
void oblivion_asset_dirs_changed(void);
unsigned oblivion_asset_dirs_hits(void);

#ifdef __cplusplus
}
#endif
