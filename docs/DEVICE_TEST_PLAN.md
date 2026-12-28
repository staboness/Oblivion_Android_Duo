# Retroid Pocket Duo — hardware testing roadmap

Baseline: Oblivion Duo 0.1.40, physical Retroid Pocket Duo (Android 16, Xbox controller style), 1920×1080 main display and 1280×960 secondary display. First test: 2026-12-29. The owner confirmed the lower journal and its controller navigation work. Saves can be loaded and created.

## P0 — Native controller input

- [x] Added an independent native gameplay action backend, validated on physical Duo. Physical keyboard/mouse remains independent for desktop and emulator testing; retain the compatibility fallback pending full validation.
- [ ] Investigate integration of NorthernUI (prefer the vanilla-style NorthernUIAway if permitted and supported). The upstream release notes announce native NorthernUI controller support beginning with 0.2.2, but the public repository through 0.2.9 (`eea3060`) does not publish that integration. The current Duo runtime cannot load ordinary Windows x86 OBSE DLLs. Obtain the author's published implementation/permission, or build an independently designed compatible backend. Do not extract proprietary release binaries.
- [x] Running and controller buttons confirmed on physical Duo in 0.1.42; retain the independent native gameplay action path. Verify all remaining layouts and dialogue navigation.
- [ ] Native main menu, pause menu, inventory when single-screen, message boxes and dialogue: D-pad navigation, A confirm, B back, no virtual mouse required. RT currently confirms by mouse click on native menus; Duo journal navigation already works.
- [ ] Prevent double input or leaked actions when the paused Duo journal owns the controller. Check Xbox and Retro controller styles, live and paused Duo journal, and single-screen mode. Keep button hints matched to the actual input layout.

### 0.1.41–0.1.46 hardware preview

- Direct gameplay actions at the engine's control-query hook, with right-stick look supplied at the camera input query and a 65% run threshold (60% release).
- Original PC menu compatibility now sends A confirmation, B back, D-pad directional keys and hold-to-move cursor. Existing paused Duo journal ownership remains separate.
- Controls → Native gamepad actions (experimental) can be disabled to use the previous compatibility backend, which now also supports running.
- Audio → Enable game audio (experimental) enables the existing DirectSound mixer and can be disabled if a game/audio crash occurs. NorthernUI has **not** been installed or integrated.

## P1 — Audio and missing feedback

- [x] Restore music and sound effects on physical Duo (0.1.46).
- [ ] Validate restored audio in sustained play and every journal mode. 0.1.44: owner confirmed music on the physical Duo. 0.1.45: custom MMIO procedure reads WAVs through the game archive loader; owner confirmed UI sounds, but drawing a weapon crashed during a DirectSound 3D view release. 0.1.46: isolated audio COM objects and PCM allocations from guest heap free lists; guarded sizes and buffer lifetime, and kept successful music/WAV paths. Owner confirmed the new build works on hardware, with nonzero DirectSound mixer output during combat. Dialogue, track transitions, background/resume, and longer sessions still need confirmation. Do not copy game assets into the APK.
- [ ] Restore the native crosshair and enemy/target health indicator on the primary display during gameplay in **With pause** Duo mode. Keep them hidden while the paused journal character preview is open; leave Without pause and single-screen modes unchanged. Verify crosshair visibility, ranged/melee targeting, target changes, combat and death.
- [ ] Restore/show the actual sneak and detection indicator (hidden/detected) in paused-Duo mode.
- [ ] Restore native interaction feedback: target name/action prompts when approaching doors, objects and NPCs. Validate against real game state and ensure ordinary single-screen UI is unchanged.
- [ ] Check NPC population in a fresh save and at different in-game times. One NPC did appear during the first test; a persistent spawn bug has not been established.

## P2 — Dialogue presentation

- [ ] Design a Duo conversation panel showing live dialogue topics and available responses, with gamepad and touch confirmation/back. Keep the world/character view on the upper screen and integrate with OBUI theme tokens.
- [ ] Verify ordinary dialogue, persuasion, barter and exit transitions; preserve original one-screen behavior and native confirmations where appropriate.

## Release gates

- [ ] Test all three display/journal modes on physical hardware, not only an emulator.
- [ ] Increment version for implementation changes; preserve existing saves and custom OBUI packages.
- [ ] Push source code only. No APKs or game files on GitHub.
