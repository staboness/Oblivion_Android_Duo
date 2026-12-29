# Retroid Pocket Duo — hardware testing roadmap

Baseline: Oblivion Duo 0.1.40, physical Retroid Pocket Duo (Android 16, Xbox controller style), 1920×1080 main display and 1280×960 secondary display. First test: 2026-12-29. The owner confirmed the lower journal and its controller navigation work. Saves can be loaded and created.

## Hardware notes for 0.1.51–0.1.53

- Verified the animated title, logo and controller badge on Duo. The owner confirmed the DLC models loaded. The latest autosave lists the base game and ten official plugins.
- 0.1.53 installed over 0.1.52. Save checksums matched after the update. The new controller panel, red Steal prompt, native notifications and nested menu controls still need hardware feedback. See [TODO.txt](../TODO.txt).

## P0 — Native controller input

- [x] Added an independent native gameplay action backend, validated on physical Duo. Physical keyboard/mouse remains independent for desktop and emulator testing; retain the compatibility fallback pending full validation.
- [x] Reviewed [NorthernUI](https://github.com/DavidJCobb/NorthernUI) as a reference for menu navigation, controller prompts and pointer visibility. Duo uses its own SDL and native menu integration. No mod DLL or artwork is included.
- [x] Running and controller buttons confirmed on physical Duo in 0.1.42; retain the independent native gameplay action path. Verify all remaining layouts and dialogue navigation.
- [ ] Native main menu, pause menu, inventory when single-screen, message boxes and dialogue: D-pad navigation, A confirm, B back, no virtual mouse required. RT currently confirms by mouse click on native menus; Duo journal navigation already works.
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

- [ ] Design a Duo conversation panel showing live dialogue topics and available responses, with gamepad and touch confirmation/back. Keep the world/character view on the upper screen and integrate with OBUI theme tokens.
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
- [ ] Push source code only. No APKs or game files on GitHub.
