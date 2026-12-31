# Duo architecture

The port runs the recompiled x86 game on the native guest thread. Duo is an optional presentation of its journal and HUD, not the owner of the game's state.

## Controller and display ownership in 0.3

The activity owns one HudFeed for the primary prompts. Attaching or removing a Presentation only changes where the journal and HUD render. The menu filter consumes handled buttons through release. A native journal uses the game’s section and page actions. When the lower journal owns input, its SDL commands take precedence.

A lower map selection can claim the next native travel prompt. The bridge checks the menu stack and dialog identity before delegating an answer. JournalConfirmation renders in the existing display window. Live maps keep a complete snapshot for old themes and send a motion packet only when the rest of the snapshot is identical and the consumer has seen the corresponding full map.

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

Guest addresses, tile handles and engine calls must remain on the guest thread. JNI readers obtain immutable published data or revisioned bitmap snapshots. Commands carry a snapshot generation; WebView code never directly dereferences an engine address. Live and paused mode use the same snapshot interface. With one screen the game retains its own HUD and journal. The gamepad overlay remains available.

Custom packages implement the public callbacks in [OBUI.md](OBUI.md); the new stock script files are implementation details, not a new OBUI API requirement.

## Input and display changes in 0.1.61

The launcher writes the native pad enable bit and the optional glyph family to `controller.cfg`. A one-field file still means automatic glyphs. The gameplay profile in `gamepad.cfg` stores a version, the vertical multiplier, dead zone, invert flag, run threshold and a permutation of sixteen controller slots. The editor works on a copy. Failed writes leave the editor open. The original five-value format migrates the vertical-to-horizontal ratio. The PC setting `Controls/fMouseSensitivity` stays authoritative. The 0–100 slider maps to 0.0005–0.0100 and leaves an untouched value unrounded. Navigation inside menus uses fixed bindings.

The HUD has separate revisions for seven text fields and for WebView content. A reticle or menu-only change can repaint Android prompts without rebuilding the lower HUD. Consumers that skip samples still receive fields newer than their last read. A new player restores every field. `GameText` decodes displayed text independently of the selected journal translation. Plugin identities and internal editor IDs keep their original interpretation.

`LauncherPlugins` scans only on demand. `PluginSelection` reads bounded TES4 headers and MAST dependencies, checks required official BSA headers and writes an enabled list only after Apply. It rejects missing masters, cycles and stale drafts. Existing lists receive a backup before atomic replacement. Other mod managers may rely on file times, so the editor preserves them. The game's loaded file list remains the source of form ID slots for Arcane Tools.

## Executable compatibility

The launcher accepts only the two tested Steam 1.2.0.416 executable hashes. Version numbers alone are insufficient: the recompiler, native hooks, function tables and global addresses depend on the exact binary layout. The downloaded xOBSE source (`obse/loader_common/EXEChecksum.cpp`) identifies multiple GOG 1.2.0.416 builds and routes them to the same OBSE DLL; this is encouraging for shared addresses, but OBSE support does not establish static recompilation compatibility.

Compare a locally owned GOG executable against the working Steam executable:

```sh
python3 tools/compare_executables.py /path/to/steam/Oblivion.exe /path/to/gog/Oblivion.exe
```

This reports the image base, entry point, LargeAddressAware flag, section addresses, flags, mapped bytes and import slots without modifying either file. If differences are present, verify generated guest functions, vtables, data locations, imports and both recompiled DLLs. Only after running the game and exercising all three UI modes should the exact candidate hash be added to the allowlist. GOG has not been validated yet.

## Memory and native plugins

The launcher checks the exact EXE. The verified unpacked Steam reference has LargeAddressAware clear. The Android runtime in `runtime/main.c` reserves a 4 GiB virtual guest address space with 32-bit offsets. Reservation alone says nothing about available physical RAM. The ranges in `runtime/rt.h` are already partitioned.

| Use | Half-open range |
| --- | --- |
| Heap, 1 GiB | `0x20000000` to `0x60000000` |
| VirtualAlloc, 2 GiB | `0x60000000` to `0xE0000000` |
| Explicit pool reservations | `0x01000000` to `0x08000000` and `0x0A000000` to `0x10000000` |
| Host call stubs | Starting at `0xFF000000` |

The allocator tests exercise rounding, high addresses and reservation boundaries without allocating guest RAM. The application still rejects unverified patched binaries. A real large-mod test requires an audited executable, a save copy and measurements of both committed memory and peak resident memory.

The xOBSE sample has `OBSEPlugin_Query` and `OBSEPlugin_Load` entry points. The existing `load_library` in `runtime/kernel32.c` resolves known modules and returns synthetic handles for other names. It cannot execute arbitrary plugin DLLs or provide those interfaces. A mod with standard TES4 records may still require OBSE commands in its scripts. The plugin editor cannot infer that requirement from MAST alone. Before porting an individual feature, check source availability, permission to adapt it, required commands, callbacks, persistence and guest data layouts. Full OBSE compatibility remains unverified.
