# Retroid Pocket Duo — hardware testing roadmap

Baseline: Oblivion Duo 0.1.40, physical Retroid Pocket Duo (Android 16, Xbox controller style), 1920×1080 main display and 1280×960 secondary display. First test: 2026-12-29. The owner confirmed the lower journal and its controller navigation work. Saves can be loaded and created.

## Duo 0.4.3 — 2027-01-01

Installed signed ARM64 build 69 over build 68 on the Retroid Pocket Duo. The installed APK matched the signed file. The save files, plugin list, INI and controller configuration retained their hashes. The game was left closed. The two previously staged Mr. Purple ZIPs and the matching temporary copies on the Mac were removed by hash.

Host checks passed for the native HUD and journal with ASan and UBSan, Java launcher and plugin suites, 14 JavaScript cases, APK signature, alignment, notices, JNI symbols and both OBUI archives. Lint reported 0 errors and 75 warnings. An isolated Android archive test used synthetic data without loading any driver or using the game folder. Run it with `sh tools/test_drivers.sh <adb-serial>`. The Mac emulator did not boot. Physical UI and live driver checks remain with the owner.

1. In Display, import a trusted AdrenoTools ARM64 ZIP. Verify the driver is listed and System stays selected until an explicit choice. Select the driver and restart the launcher. The private copy should work without the original ZIP.
2. Launch, check the game and both displays, then return to the launcher. Verify the GPU label, the same selection and `DuoVulkan` diagnostics. Check System and Remove separately. An incompatible driver or interrupted start before presentation must leave System selected for the next launch.
3. Switch Languages in Single and Duo. Confirm the tab and other settings survive the refresh. Compare English and Russian UI with unchanged game files. Check the stock HUD, Arcane Tools, inventory detail, maps and a travel request in both stock themes. Inspect the longest labels in each locale.
4. In Single open Inventory and Magic on 4:3 and 16:9. LB/RB should flank the section strip at the bottom, B should sit to its right and A should stay beside the selected item. Check that the health bar and compass remain readable.

## Duo 0.4.2 — 2027-01-01

The owner verified that 0.4.1 restored Settings in Single and that loot prompts and the A button next to inventory and spell rows were correct. The compass goal appeared in live Duo. The owner still saw a brief upper cursor and travel question, a flash on journal changes and an occasional missing local map during movement. Android presentation intervals and utilization samples for Single and live Duo are stored locally. No DuoPerf lines or separate paused run were captured.

Build 68 was installed over 67 without launching. The device APK matched the signed release build. Hashes of the saves, plugin list, INI and controller configuration were unchanged. Both bundled themes passed packaging checks. The host tests passed, including ASan and UBSan for the native HUD tests. Lint reported 0 errors and 78 warnings.

**Device checks pending**

- [ ] In Single at 4:3 and 16:9, switch journal sections with LB/RB and cycle inventory categories with the D-pad. Check for flashes, repeated presses, a stray cursor or misplaced hints. A should follow the row and B should close the journal.
- [ ] Drag each stock map with one finger. Dragging back over a pin must not activate it. Tap a discovered world marker, cancel the native prompt, then move the pointer with the right stick. Repeat with letterboxing.
- [ ] From both lower maps in Duo, choose a discovered world destination with touch and the controller. Check the first frame for the native mouse and prompt. Confirm or cancel using only the lower prompt. Check a normal upper message and loot afterwards.
- [ ] Check the compass goal in both themes and on both lower layouts. Confirm red for a door, green for a local goal and correct directions behind the player.

## Duo 0.4 — 2027-01-01

Installed build 66 over build 65 on Retroid Pocket Duo without starting the app. The installed APK matched the signed build byte for byte by SHA-256. All seven files in the saves folder and the checked Oblivion.ini, Plugins.txt and gamepad.cfg matched their pre-update hashes. Gameplay testing remains open.

The owner confirmed live Duo controls and launcher navigation on 0.3. Local movement still stuttered at position updates. The same issue was not apparent on the world map. The lower travel question appeared and could be canceled, but its sheet was oversized and the HUD flashed during dismissal. The quest arrow was missing before and after a door transition.

**Automated checks**

- Android ARM64 release build 66 and lint passed with 0 errors and 78 warnings. The signed package passed identity, alignment, content and OBUI source consistency checks.
- All 13 JavaScript tests passed. Fixtures covered the compass in a live journal, mixed route colors, clearing a goal, travel cancellation without a viewport reset and 129 local pin positions with a resize. The world map fixture still exercises 180 updates without reclustering.
- Native fixtures with ASan and UBSan covered compass tile visibility, the door flag, stale map snapshots, travel suspension, interior rotation, map boundaries and 180 moving samples without a scheduled terrain refresh. Launcher, plugin, save, allocation, INI and virtual controller host checks passed.

**Owner feedback on 0.4**

The owner confirmed that the travel buttons work and the lower HUD no longer flashes on cancellation. The upper screen still briefly shows the pointer and the native question before the lower prompt appears.

**On the handheld**

- [ ] In live Duo, track a quest across a door. Compare both compasses before and after the transition. Verify red for the next door, green for the current area, edge arrows when facing away and removal after clearing the objective. Repeat with the paused-mode HUD.
- [ ] Walk and run with Local Map open inside and outside, then stop. Compare pin position and fog with the native map. Cross a grid edge, change cells, pan and zoom. Compare DuoPerf frame times against 0.3 and check the same route on World Map.
- [ ] In both themes and Duo modes, choose a short and a long destination name. Check the compact lower sheet and green A / red B on Xbox. Cancel with B and touch separately. The map should retain zoom and pan with no flash of the full HUD. Confirm a trip and try a blocked route separately.
- [ ] Switch launcher tabs by touch and LB/RB. Check the header, selected tab and focus in both themes. Load a previous save and verify the profile.

## Duo 0.3 — 2026-12-31

Installed code 65 over public code 64 on Retroid Pocket Duo. The installed APK matches the signed release. Seven saves, Oblivion.ini, Plugins.txt and gamepad.cfg matched their pre-update hashes. No game session was launched.

**Automated checks**

- Release build, signature, 16 KB alignment, package checks and both OBUI archives passed. Android lint reported 0 errors and 78 warnings.
- All 12 JavaScript tests passed. A map fixture performed 180 consecutive player changes without rewriting a location or recomputing clusters. Compass markers were checked around north, behind the player and after clearing the objective.
- C++ fixtures with ASan and UBSan covered simulated inputs in every mode, native journal section and page shortcuts, held buttons, travel prompt lifetime, stale map snapshots and timed benefits. Java and C checks covered the launcher, saves, DLC, load order, INI persistence, guest allocations and virtual controller changes.
- The local Android emulator stopped during startup. The physical display layout and frame pacing are still unverified.

**Check on the handheld**

- [ ] Open every launcher tab by touch and LB/RB. Check the focus ring and scrolling with the D-pad. Try both displays and 4:3 and 16:9.
- [ ] Before picking a game, check that Mods is disabled. With a valid installation, reorder two optional files by touch and controller, discard once and apply once. Verify the order after relaunch.
- [ ] In single-screen, live and paused modes, check reticle actions, dialogue, trading, loot, books, locks and the pause menu. Hold A/B across a transition. A single press should cause one action. Check the native journal when enabled.
- [ ] Follow a marked objective, turn through north, go through a door, change quests and clear the target. Compare long quest histories against the native journal.
- [ ] In both Duo modes, choose a discovered city on the lower map. Cancel and accept once each by touch and by controller. Only the lower screen should show the centered question. Try a blocked route and an unrelated native dialogue.
- [ ] Walk and run on both live maps, turn, zoom, cross a cell boundary and return. Check moving markers, fog, pan position, and frame-time spikes with DuoPerf. Repeat with a legacy theme.
- [ ] Check an existing save, manual save, autosave, sounds and language after updating.

**Later work**

Profile the game separately from map and WebView time. Measure CPU, GPU, frame-time percentiles, memory and temperature before changing renderer settings. Evaluate optional Vulkan drivers separately, with compatibility checks and a return to the system driver. No driver is bundled by this update.

## Duo 0.2 — 2026-12-31

Confirmed on the handheld before 0.3. Glass selection across sections, quiet Load and Save menus, lockpicking and the red Steal action all work. Quest layout looks correct. Compare a long active quest and a completed quest against the original journal for missing stages or text.

The release build uses version code 64. The signed APK updated build 62 on a Retroid Pocket Duo without starting the game. The installed APK matched the signed file. The save directory and the checked Plugins.txt, Oblivion.ini and gamepad.cfg matched their pre-install hashes.

**Passed before publication**

- Gradle release assembly, Android lint (0 errors, 79 warnings), release signing, alignment, package and permission checks, native libraries and both bundled OBUI packages.
- Eleven JavaScript tests. Browser fixtures checked the stock journal with sample text and a substitute icon at 576 × 432 in Parchment and 420 × 340 in Dark Parchment. Titles, date and body fit horizontally and the focus outline was replaced in the list rows.
- Java fixtures verified automatic detection for seven languages, explicit overrides, launcher settings, saves and DLC. A read-only sample from the installed base master was recognized as English. Plugin tests covered reorder-only changes, required masters, stale edits, backups and unchanged timestamps.
- Native fixtures verified Load and Save focus over 180 idle frames each, held input, confirmation and navigation. In both paused and live map fixtures, two unnamed targets survived 260 ordinary locations and disappeared when hidden. The plugin file-time tests covered unmanaged paths. Additional checks covered memory boundaries, INI persistence, controller switching and disconnects.

**Still to check during gameplay**

- [x] Load and Save no longer repeat the page sound.
- [ ] In both Duo modes, select a current quest with a target, switch quests, zoom and pan the world map, then try a quest without a target.
- [ ] Confirm language selection after restarting. Try a localized PC installation and verify names, spells and quest text.
- [ ] Check the locked Plugins section with no game folder. Test touch and controller reorder, cancel, then apply on a separate mod setup. Verify in-game override precedence and check existing saves with the original load order.

## Duo 0.1.61 — 2026-12-31

The debug update from 0.1.60 to 0.1.61 preserved all seven save files, 19 sampled launcher preferences, Plugins.txt, Oblivion.ini and gamepad.cfg. The initial public ARM64 build (code 62) was installed alongside it. Its installed base.apk matched the signed artifact. Build 63 keeps the same package and certificate, with a higher Android version code and a plain 0.1.61 label in the launcher and main menu. The installed and new signing certificates match. The Java, JavaScript and native HUD tests passed again. Installation of build 63 over build 62 remains a device check.

| Test | Result | Scope |
| --- | --- | --- |
| Android build and Lint | Passed build, 0 errors, 79 warnings | Non-debuggable release, Android API 28+, ARM64. Warnings include old SDK guards and fixed UI text. |
| Package | Passed | Release certificate, alignment, app ID, permissions, native libraries, notices, both OBUI archives and their sources. No loose PC binaries or game data archives. |
| JavaScript | 11 passed | HUD, timed benefits, journal rows and gestures, maps and markers, seven caption languages. Simulated DOM. |
| Java | Passed | Save migration and collisions, themes, graphics, INI, Back timing, active plugins, dependencies, backups and item IDs. |
| C++ | Passed with ASan and UBSan | Mode selection and display loss, 4:3 and 16:9 prompt fixtures, timed effects, menus, lockpicking, bindings, snapshots and frame statistics. |
| Native C | Passed | Two virtual controllers, drift and disconnect, INI writes and guest allocation boundaries. |
| Installed data | Read-only checks passed | 28 file headers and 11 active entries. No dependency problems reported in that sample. |

### Player checks for this exact APK

- [ ] Grant storage access and select the game folder in **Oblivion Duo**. Check saves before and after a restart. Keep a separate save for mod tests.
- [ ] **With pause**. Bind an action, cancel and retry, save with Y, reload. Check the actual action, camera sensitivity and prompt. Try a lock, talk to a merchant, trade, leave dialogue and listen to music and effects.
- [ ] **Without pause**. Switch weapons and spells while walking. Pan and zoom both maps. Toggle Disable native journal and check the journal shortcut.
- [ ] **Single screen**. Confirm that the native HUD and journal return. Check 4:3 and 16:9. Reconnect a USB or paired controller and test focus after sleep.
- [ ] Try the light and dark themes, long translated text, plugin preview without applying and a custom theme. Verify a short Android Back press, then save before holding Back for three seconds.

No gameplay, runtime performance measurements or screenshots were taken on the public APK. The host WebKit preview did not start. Visual checks are still required.

## Duo 0.1.60 — controller regression checks

The debug build updated 0.1.59 on the Duo. The launcher opened. The seven save files and sampled launcher preferences matched the pre-update checks.

Host fixtures passed with address and undefined behavior sanitizers. A separate local run exercised the recompiled lock update and pin selection with simulated input and stubbed animation and audio. Both aspect ratios covered five pins in both directions. The owner confirmed the four reported symptoms were fixed on the Duo.

- [x] 54 — Horizontal movement between lock pins works.
- [x] 59 — The right stick no longer removes lockpicking prompts.
- [x] 58 — A greeting no longer repeats the topic navigation sound.
- [x] 55 — The pointer stays hidden after leaving dialogue.

## Duo 0.1.59 — device results

The signed debug build installed over 0.1.58 on the Retroid Pocket Duo. The launcher opened. Save hashes and sampled launcher preferences matched across the update.

Host fixtures cover A/B/X positions and button dispatch at 4:3 and 16:9, pin movement, one lift per upward flick, cursor restoration and hiding the pointer before the first frame. The timing of an actual lock still needs a device check.

The owner confirmed glass inventory focus and cursor hiding on dialogue entry. The pick lifted one pin but could not move sideways. The right stick hid prompts. The owner heard repeated topic sounds and saw the cursor after leaving dialogue. Follow-up checks are listed under 0.1.60.

- [ ] 56 — Toggle NoClip twice in Arcane Tools. Verify collision, ON/OFF and the state after reloading.

## Duo builds 0.1.54–0.1.58 (2026-12-30)

- **0.1.54** — Prompt positions use the fitted game viewport and measured labels. Controls is the only entry to the gamepad panel. The owner confirmed aspect-ratio placement in the menus tested before 0.1.58.
- **0.1.55** — Main display modes, graphics presets and controller focus in the launcher. Emulator input is detected automatically.
- **0.1.56** — The owner confirmed the Duo version is visible in the game's main menu.
- **0.1.57** — Crime prompts cover pickpocketing as well as owned objects. The launcher highlights the selected dropdown row. Both changes still need owner verification.
- **0.1.58** — The signed debug build installed over 0.1.57. Save hashes and the sampled launcher settings matched across the update. The game activity opened on the Duo in With pause mode. All in-game testing is manual for this build.

The host tests use synthetic tiles and record input dispatches. They cover book boundaries, barter and loot separation, hidden and stale targets, held buttons, nested dialogs, service pickers, the four persuasion directions and cursor restoration. They cannot validate the original game's animations, scrolling, transaction results or NPC reactions.

### Owner checks for 0.1.58

Use the original upper-screen menus. Check prompts against label positions at 4:3 and 16:9. Start with Xbox controls. Check the equivalent shoulder and face-button labels on other layouts when available.

- [x] Owner confirmed red Steal, book controls, buying and selling, Haggle, switching trade inventories, repair, enchanting, nested menus and persuasion.
- [ ] Check the distance between the reticle and the interaction prompt.
- [ ] Advance a line, choose a topic and navigate to the service icons. Check that Goodbye is unavailable in mandatory dialogue.
- [ ] Test quantity cancellation, holding A during a transaction, loot inventory switching, recharge, training, spell purchase and name entry separately.

## Hardware notes for 0.1.51–0.1.53

- Verified the animated title, logo and controller badge on Duo. The owner confirmed the DLC models loaded. The latest autosave lists the base game and ten official plugins.
- 0.1.53 installed over 0.1.52. Save checksums matched after the update.
### Owner feedback on 0.1.53 (2026-12-30)

- [x] The pointer disappears in the main and pause menus. Controls opens the gamepad panel and keeps its settings. The character preview looks correct at 4:3.
- [x] The experimental audio switch is gone. Music and sound effects play.
- [x] Manual save, autosave and load notifications appear on the upper screen.
- [x] Controller navigation and prompts work in nested Options, Load and Save menus. The buttons work in Wait and Sleep.
- [ ] Verify a regular gameplay notification separately from saving and loading.
- [x] The owner confirmed the revised general prompt placement. The new service menus and the theft prompt have separate checks above.
- [ ] Reproduce the red theft hand with a Take prompt while sneaking near an NPC. Expect red Steal for the owned item.
- [ ] Check that changing the upper display aspect ratio leaves the lower world map aligned. See [TODO.txt](../TODO.txt).

## P0 — Native controller input

- [x] Added an independent native gameplay action backend, validated on physical Duo. Physical keyboard/mouse remains independent for desktop and emulator testing; retain the compatibility fallback pending full validation.
- [x] Reviewed [NorthernUI](https://github.com/DavidJCobb/NorthernUI) as a reference for menu navigation, controller prompts and pointer visibility. Duo uses its own SDL and native menu integration. No mod DLL or artwork is included.
- [x] Running and controller buttons confirmed on physical Duo in 0.1.42; retain the independent native gameplay action path. Verify all remaining layouts and dialogue navigation.
- [ ] Verify D-pad navigation, A confirm and B back without using the pointer in single-screen inventory, multi-choice message boxes and dialogue.
- [ ] Prevent double input or leaked actions when the paused Duo journal owns the controller. Check Xbox and Retro controller styles, live and paused Duo journal, and single-screen mode. Keep button hints matched to the actual input layout.

### 0.1.50 hardware preview

- [x] Verified on Retroid Pocket Duo in With pause mode using Xbox style. A confirms a quest update. A Loot appears on a fallen creature. The native container shows X beside Take All and B beside Exit, with no pointer in pad mode. The lower display shows the player's inventory and carry weight.
- [ ] Verify actual transfers with X, holding B across dismissal, entering a second container and using the right stick after a lower-screen tap. Verify a two-button quest update and a disabled Goodbye button.
- [ ] Repeat on a PlayStation controller and the swapped Nintendo layout. Verify no prompts leak into single-screen or Without pause.

### 0.1.41–0.1.46 hardware preview

- Direct gameplay actions at the engine's control-query hook, with right-stick look supplied at the camera input query and a 65% run threshold (60% release).
- Original PC menu compatibility now sends A confirmation, B back, D-pad directional keys and hold-to-move cursor. Existing paused Duo journal ownership remains separate.
- Controls → Native gamepad actions (experimental) can be disabled to use the previous compatibility backend, which now also supports running.
- Audio now starts without a launcher toggle. Use the in-game audio settings.

## P1 — Audio and missing feedback

- [x] Restore music and sound effects on physical Duo (0.1.46).
- [ ] Validate restored audio in sustained play and every journal mode. 0.1.44: owner confirmed music on the physical Duo. 0.1.45: custom MMIO procedure reads WAVs through the game archive loader; owner confirmed UI sounds, but drawing a weapon crashed during a DirectSound 3D view release. 0.1.46: isolated audio COM objects and PCM allocations from guest heap free lists; guarded sizes and buffer lifetime, and kept successful music/WAV paths. Owner confirmed the new build works on hardware, with nonzero DirectSound mixer output during combat. Dialogue, track transitions, background/resume, and longer sessions still need confirmation. Do not copy game assets into the APK.
- [ ] Verify the native crosshair and enemy/target health indicator on the primary display during gameplay in **With pause** Duo mode. Keep them hidden while the paused journal character preview is open; leave Without pause and single-screen modes unchanged. Verify crosshair visibility, ranged/melee targeting, target changes, combat and death.
- [ ] Test the native sneak eye in both hidden and detected states in paused Duo mode.
- [ ] Check the benefits strip below the compass in both themes. Test one timed buff through pause/resume and expiry, a passive enchantment, a harmful effect and an empty list. Confirm a fresh save clears any stale effects.
- [ ] Verify native interaction feedback and the activation button below the reticle. Check target name/action prompts when approaching doors, objects and NPCs. Validate against real game state and ensure ordinary single-screen UI is unchanged.
- [ ] Loot a chest and a corpse in With pause mode. Verify the player inventory on the lower display, current carry weight, filters and details. Transfer a stack on the upper display and check both inventories. Check that barter remains native.
- [ ] Touch the lower HUD, scroll the journal, close it, then use both sticks, triggers, D-pad and face buttons. Verify both displays route game input to SDL, including after Arcane Tools text editing and suspend/resume.
- [ ] Check NPC population in a fresh save and at different in-game times. One NPC did appear during the first test; a persistent spawn bug has not been established.

## P2 — Dialogue presentation

- [ ] Keep the original dialogue on the upper screen. Check controller focus, A on the current choice and B when the game allows Goodbye. Keep the lower screen unchanged during dialogue.
- [ ] Verify ordinary dialogue, persuasion, barter and exit transitions; preserve original one-screen behavior and native confirmations where appropriate.

## P3 — Performance and memory

Treat optimization as a continuing engineering priority. Use the working 0.1.46 physical-device build as the regression baseline; do not lower graphics quality silently or assume that a more powerful device will hide a bottleneck.

- [ ] Establish repeatable benchmarks on Duo: a city, exterior travel, indoor combat, a busy inventory, both map views and dialogue. Measure FPS, median and 95th/99th-percentile frame times, CPU/GPU load, process memory, temperatures, battery drain and loading times. Repeat after warm-up and during a longer session.
- [ ] Profile guest execution, native renderer/DXVK, shader compilation, asset streaming, audio, journal snapshots and WebView rendering separately. Optimize measurable bottlenecks before changing architecture.
- [ ] Reduce unnecessary updates, allocations, copies, draw calls, JNI crossings and synchronization. Reuse resources and preserve responsive HUD, maps, music, input and menu transitions in both Duo modes.
- [ ] Optimize texture/mesh/shader caches and memory budgets; evaluate frame pacing, sustainable performance and optional quality presets with explicit user control. Prioritize smooth gameplay on weaker hardware and avoid thermal throttling.
- [ ] Investigate larger guest address space / 4 GB patch compatibility. Audit guest pointers, heap and virtual address ranges, reserved regions, executable hashes and runtime assumptions first. The 64-bit Android host alone does not remove 32-bit guest address-space limits. Validate separately with large mod lists; do not promise 4 GB support until tested.
- [ ] Run before/after benchmarks on physical Duo, and later other Android handhelds. Keep profiling instrumentation optional, and reject regressions in stability or visual fidelity.

## P4 — Mods and compatibility

- [ ] Improve support for user-installed ESM/ESP files, BSA archives and loose assets; preserve overrides, dependencies, load order, save compatibility and DLC.
- [ ] Verify custom items, spells, equipment, quest data, map markers, sounds and icons in all Duo displays. Read actual active game data instead of fixed catalogs.
- [ ] Investigate OBSE-compatible functionality and approved open-source plugin integration; document incompatible Windows-native plugins rather than claiming universal support. No redistribution of game files, protected mod assets or unpublished upstream binaries.
- [ ] Validate GOG and other supported PC executable variants locally before updating the executable allowlist.

## P5 — Controller prompts and localization

- [ ] Add a shared semantic action-to-button mapping and glyph API for Xbox, Nintendo/Retro, PlayStation, keyboard/mouse and remapped controls. Confirm prompts match real bindings in native menus, Duo menu, interactions, dialogue, confirmation dialogs and tutorials.
- [ ] Detect active input and layout, update hints when the user changes controllers or remaps a binding, and retain an explicit layout override. Expose appropriate labels/glyphs to OBUI themes.
- [ ] Internationalize launcher, settings, HUD, journal, Arcane Tools and in-game prompts. Support all official languages of the installed Oblivion edition; verify available language variants and font coverage.
- [ ] Use the installed game's localized names, descriptions and text; translate our added interface strings through external locale resources with fallback. Check long labels, non-Latin glyphs, plural forms and layouts on both displays. Avoid packaging the game's proprietary localization assets.

## Project direction

Maintain Oblivion Duo as an independently developed adaptation of the original Android recompile. Keep accurate upstream credits and license notices, document our own contributions, and publish source changes only. Prefer self-contained modules and documented public OBUI interfaces; do not depend on unpublished upstream implementation details.

## Release gates

- [ ] Test all three display/journal modes on physical hardware, not only an emulator.
- [ ] Increment version for implementation changes; preserve existing saves and custom OBUI packages.
- [ ] Keep APKs and game files out of the Git tree. Attach the signed APK and its SHA-256 file to the GitHub release.

### 0.4.4 — local Interface Collection build

Installed the signed `Oblivion-Duo-0.4.4-themes.apk` on Retroid Pocket Duo (ADB Success) without launching the game. Existing version and package/signing identity retained. Build passed; lint and regression suites were not run for this local iteration.

Owner's manual checklist:
- Select each of the eight bundled themes, change the theme again, restart and verify preference persistence. Verify that Default Parchment looks unchanged.
- Verify HUD resource changes, enchantment charge, compass and real timed effects. Navigator rotates its scale with the player; quest markers use real bearings. General location pins require additional bridge data.
- In both dual-screen modes, check journal navigation, row selection, inspection, drop, map zoom/expand, travel, Arcane Tools and narrow-screen layout. Check single-screen launch and existing external OBUI packages.
- Verify no overlap or clipping with large stats, long translated text, empty equipment or lists. Visual acceptance remains pending.

## 2027-01-02 — 0.4.4, вторая правка тем OBUI

Пользователь подтвердил внешний вид Obsidian. После его замечаний обновлены остальные шесть тем. Номер приложения остался 0.4.4 (70). Проверен синтаксис изменённых скриптов, собрана и подписана локальная сборка release без lint. Установка поверх текущей версии на Retroid Pocket Duo прошла успешно. Игра не запускалась. Визуальную проверку выполняет владелец.

- 125. Moonstone, Duo. Проверить симметрию фасок и глубину плит на HUD, шкалы в углублениях, заголовок журнала и контур фокуса в Arcane Tools.
- 126. Navigator, Duo. При повороте проверить центр стрелки, круглый обод, вращение шкалы и квестовых меток. На неполном ресурсе проверить оттенок и деления шкал.
- 127. Codex, Duo. Проверить переплёт, открытие глав стрелками и отсутствие лишних цифр под заголовком и у строк.
- 128. Alchemy, Duo. В журнале проверить уровень сфер без полосок. На HUD сверить стекло, блики и деления компаса.
- 129. Arcane Glass и Dark Brotherhood, Duo. Сверить отделку компаса, вкладок, оружия и заряда с референсами.

## 0.4.5 · 2027-01-02

The signed ARM64 release passed `tools/check_release.py`. The package reports version code 71. The release certificate, alignment, permissions, native libraries, license notices and all eight OBUI archives were checked. APK SHA-256 `7eee245e59827eaed096c7eb04d43010d5e43c4429e23ebd480353da390448c9`.

Device testing remains pending. Install over 0.4.4 and check that the theme, driver and language selections persist. Check the revised collection in both Duo modes and the FPS counter in all three modes.

## 2027-01-02 · Local 0.4.5 (71) after the public release

The local UI build passed JavaScript syntax and signed APK checks. Installed over 0.4.4 on Retroid Pocket Duo and confirmed version 0.4.5 (71). The app stayed closed. Public assets are unchanged.

- 131. Arcane Glass. Check translucency, diagonal highlights, the focused row, resource meters and Arcane Tools against light parchment.
- 132. Moonstone and Codex. In both Duo modes, change sections with the arrows and shoulder buttons. Look for one title row with no indicator strip. Verify wraparound, looting and returning from the map.
- 133. Compare visible item and spell counts with the earlier build. Check the four-column All view, long names, charge, stolen and equipped markers, scrolling and long press.

### 0.4.5 (71) · Local journal update

JS syntax and signed package checks passed. Installed on Retroid Pocket Duo over the preceding local 0.4.5 build without opening the game. The published release was left intact.

- 134. In Dark Brotherhood, check the four bottom tabs, crimson selection and section icons in both Duo modes. Check shoulder navigation while paused, live compass, loot and the expanded map. Compare the classic HUD with the previous build.
- 135. In Alchemy, check that the title and four circular controls fit in one row. Try a long localized section name, tap each icon and check the available height for spells and inventory items.

## 0.5 (72) · 2027-01-02

Installed over the local 0.4.5 build on Retroid Pocket Duo before publication. The installed APK matches the signed package by SHA-256. No game session was started after installation.

- 26, 120. The earlier CPU log had 678 frames between the nominal 60 s and 90 s watchdog readings. The main SDL thread used about 90% of one core. The report lacks exact wall time and DuoPerf percentiles. Do not treat this sample as a controlled FPS baseline.
- On the device, the old and new FindFirstFileA implementations returned the same 878 misses. Replay used the same requests, logging disabled, and a cold cache every 58 requests to approximate two-second batches. Median elapsed time across three runs fell from 1,753 to 314 ms, with 643 probes skipped. This measures file lookup only.
- Cache expiry, invalidation and save exclusion passed. Short copies matched the lifted routine in 20,480 cases including overlapping ranges, register and stack state. HUD and frame interval fixtures passed.
- 103. Enable **Graphics → Log frame times**, play the same warmed-up route with the same driver, resolution and journal mode, then keep the DuoPerf lines from `port/log.txt` before restarting. Compare FPS and p95/p99, main thread CPU, Present, Duo and directory skips. Check loose mods, footsteps, combat sounds and dialogue.
- 118. The earlier 0.4.5 session reported a destroyed mutex in libhwui after the quit request. Keep exit testing separate from combat performance.
- 131–136. Check the revised journal themes and that upgrading from the public 0.4.5 preserves settings.

## 0.5.1 · DuoPerf

Сборка 73 установлена поверх 0.5. Игру не запускали. Проверку проводит игрок.
Включить DuoPerf в графике и провести обычную сессию в Market District и за городом, с боем и без.
Проверить новый port/duoperf-*.jsonl и краткую сводку в port/log.txt. Для оценки влияния записи повторить тот же маршрут с выключенным DuoPerf.

Время в JSONL идёт по монотонным часам в микросекундах. Сводка за 10 секунд считает 1% low по средней длительности самого медленного процента кадров с округлением вверх. Паузы свыше 3 секунд видны в сырых данных отдельно от сводки. Счётчики событий за секунду могут пересекаться. Проверить dropped, writer_cpu и probe. Лимит одного файла 64 МиБ. GPU измеряется по отдельным графическим буферам команд после штатного сигнала fence. Таймеры UI отражают подготовку и отправку в WebView. Состояние боя −1 означает недостаток данных. Значения датчиков −1 и null означают отсутствие доступа. Поле sampled_core отражает выборки процесса, полная загрузка ядра доступна только при чтении /proc/stat. Адреса f_* служат для последующей привязки выборок к функциям движка.

## 0.5.2 (74) · 2027-01-02 · Vertex upload experiment

Built and installed a local update over 0.5.1 on Duo. Left the game closed. Gameplay results pending.

- #26. Only rendering change is the native copy loop for common vertex attributes, with fallback to the original routine. Compare the same Market District view with profiling and graphics options unchanged. In the longer 0.5.1 recording, non-combat windows with at least 1,200 draws per frame averaged 24.0 FPS (41.62 ms wall, 38.34 ms main CPU). Light windows below 400 averaged 72.6 FPS. Draw counts measure scene workload, not NPC counts. Check moving characters and equipment for visual defects. Keep combat and loading spikes separate.
- #140. The upper display now leaves the native breath meter under game control. Dive and resurface in both Duo modes. Check that the meter clears and the rest of the HUD stays on the lower display.

## 0.5.3 (75) · 2027-01-02 · Frame limit

- #26 and #145. The owner still observed 24 FPS in the crowded scene with 0.5.2. The latest profile and runtime logs were copied to local storage for later analysis.
- #144. The launcher test covered Off, 30, 40, 45 and 60 FPS and out-of-range values. On hardware, choose a light scene that exceeds each target with the limiter off. Reopen the launcher to check persistence, then compare the same view at each limit in Single, Duo live and Duo paused. Keep VSync unchanged. Check that the selected limit applies with the counter hidden and DuoPerf disabled as well.
- #146. Built and signed the ARM64 release. Device update and gameplay tests remain open.
