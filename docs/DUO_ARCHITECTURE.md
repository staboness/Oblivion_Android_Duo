# Duo architecture

The port runs the recompiled x86 game on the native guest thread. Duo is an optional presentation of its journal and HUD, not the owner of the game's state.

## Boundaries

| Module | Responsibility |
| --- | --- |
| `runtime/oblivion_hud.cpp`, `oblivion_hud_effects.*` | Read player vitals, equipment and timed benefits. In paused Duo gameplay the native reticle owns aim, detection and target health. |
| `runtime/oblivion_loot.*` | Inspect the player’s inventory during native looting without changing the container or input owner. |
| `runtime/oblivion_hud_target.h` | Match the current reticle icon to target state and the installed game's action strings. |
| `runtime/oblivion_menu_input.*` | Resolve visible controls on the top menu, consume pad edges and recheck each pending click on the guest thread. Compute glyph positions from the same UI tiles. |
| `HudActionPrompt` | Draw the interaction verb and native menu glyphs on the primary display without intercepting touches. |
| `runtime/oblivion_journal_policy.*` | Select live or paused journal, disable native journal only when applicable. |
| `runtime/oblivion_journal.cpp` | Journal lifecycle, game-thread command dispatch, input, snapshots and JNI publication. |
| `runtime/oblivion_journal_data.*` | Native menu/row/detail reads, item and magic fields, dialog captions. |
| `runtime/oblivion_journal_map.*` | Map image metadata and marker extraction. |
| `runtime/oblivion_journal_map_render.cpp` | Native local-map rasterization and revisioned bitmap cache. |
| `runtime/oblivion_journal_render.cpp` | Paused journal character preview and background render. |
| `runtime/oblivion_journal_render_device.h` | Shared D3D device lookup and RAII surface ownership. |
| `runtime/oblivion_cheats.*` | Game-thread cheat commands and weapon charge. |
| `runtime/oblivion_pad.*` | Experimental gamepad action and look snapshots at engine input polls; native PC menus retain a separate cursor/navigation compatibility path. |
| `runtime/dsound.c`, `runtime/oblivion_audio_com.*` | DirectSound mixer, isolated audio COM reference ownership and PCM allocations. |
| `runtime/oblivion_shims.c`, `runtime/oblivion_media.c` | WAV reading through the game archive I/O procedure and Android DirectShow audio-only playback of installed local media. |
| Android `DuoJournal`, `OblivionHud` | Presentation lifecycle and native-to-WebView snapshots. |
| Android `GameFiles` | Exact executable build allowlist and game-folder validation. |
| Android `LauncherSettings`, `GameLaunch`, `LauncherDisplay` | Settings and INI persistence, launch preparation, secondary settings window. |
| Android `CheatMenu`, `ObuiLibrary` | Cheat UI, OBUI discovery and package loading respectively. |
| OBUI `journal.js` | Message port, resource strip, section navigation. |
| OBUI `journal-rows.js` | Table columns, item lists, selection and details. |
| OBUI `journal-map.js`, `journal-map-markers.js` | Artwork, viewport and gestures; independently managed map pins, shared sprite cache and zoom-dependent clusters. |
| OBUI `hud.js`, `hud-effects.js`, theme CSS | HUD presentation and theme tokens. |

Guest addresses, tile handles and engine calls must remain on the guest thread. JNI readers obtain immutable published data or revisioned bitmap snapshots. Commands carry a snapshot generation; WebView code never directly dereferences an engine address. Live and paused mode use the same snapshot interface. When dual screen is disabled, the native game UI is unchanged.

Custom packages implement the public callbacks in [OBUI.md](OBUI.md); the new stock script files are implementation details, not a new OBUI API requirement.

## Executable compatibility

The launcher accepts only the two tested Steam 1.2.0.416 executable hashes. Version numbers alone are insufficient: the recompiler, native hooks, function tables and global addresses depend on the exact binary layout. The downloaded xOBSE source (`obse/loader_common/EXEChecksum.cpp`) identifies multiple GOG 1.2.0.416 builds and routes them to the same OBSE DLL; this is encouraging for shared addresses, but OBSE support does not establish static recompilation compatibility.

Compare a locally owned GOG executable against the working Steam executable:

```sh
python3 tools/compare_executables.py /path/to/steam/Oblivion.exe /path/to/gog/Oblivion.exe
```

This reports image base, mapped section addresses, bytes and import slots without modifying either file. If differences are present, verify generated guest functions, vtables, data locations, imports and both recompiled DLLs. Only after running the game and exercising all three UI modes should the exact candidate hash be added to the allowlist. GOG has not been validated yet.
