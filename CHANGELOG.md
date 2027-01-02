# Oblivion Duo changelog

## [0.5.3](https://github.com/staboness/Oblivion_Android_Duo/releases/tag/0.5.3)

Android ARM64 · version code 75 · 2027-01-02

Choose **Display → Frame limit** in the launcher to cap the game at **30, 40, 45 or 60 FPS**. The selection is saved and applies on the next game launch. Leave it **Off** (the default) for the previous behavior. VSync and the FPS counter work independently of this setting.

- The frame limit works through DXVK in single-screen and both dual-screen modes. It can reduce swings when the game runs faster than the target. It cannot raise FPS in demanding scenes.
- The upper screen keeps the native breath meter when swimming underwater in Duo mode.
- Optional **Graphics → Log frame times (DuoPerf)** now writes a separate `port/duoperf-*.jsonl` for each session with frame times, CPU samples, rendering counters, scene changes and the selected frame limit. Sensor availability depends on the device.
- A native copy path handles common vertex attributes. Crowded areas can still run at low frame rates.

**Installation** — Download `Oblivion-Duo-0.5.3.apk` and install over an existing Oblivion Duo release to retain its settings. Android ARM64 only. Supply your own PC game files for Oblivion 1.2.0.416. The Steam edition is the verified target.

## [0.5](https://github.com/staboness/Oblivion_Android_Duo/releases/tag/0.5)

Android ARM64 · version code 72 · 2027-01-02

- **Crowded areas and combat.** Repeated checks for missing loose asset folders now use a short cache. The game spends less time looking for footsteps and impact sounds before reading them from its archives. Graphics settings and NPC behaviour stay unchanged.
- **Rendering and CPU.** The Direct3D bridge reuses common object lookups. The runtime reduces overhead on frequent engine calls and small memory copies.
- **Journal.** Dark Brotherhood moves its four sections to a burgundy bottom bar with new icons. Moonstone and Codex free up space for items and spells. Alchemy groups its circular controls more closely. Arcane Glass adds highlights and translucent panels.
- **Performance logs.** Enable **Graphics → Log frame times (DuoPerf)** before playing. The latest game session now records FPS, frame intervals, main thread CPU time and skipped directory checks in `port/log.txt`. Copy the log before launching the game again.

On Retroid Pocket Duo, replaying 878 file lookups took 0.31 seconds versus 1.75 seconds previously (median of three runs). The in-game FPS change still needs a matched gameplay comparison.

**Installation** — Install the APK over the previous Oblivion Duo build. You need your own PC game files for Oblivion 1.2.0.416. The Steam edition is the verified target.

**Known issues** — The live local map can briefly stutter during terrain updates. Some devices report a native error on exit.

## [0.4.5](https://github.com/staboness/Oblivion_Android_Duo/releases/tag/0.4.5) · 2027-01-02

Android ARM64, version code 71. Includes the 0.4.3 and 0.4.4 device builds and the revised theme collection.

- **Eight built-in themes.** Open **Duo → Theme** to choose Default Parchment, Arcane Glass, Dark Brotherhood, Obsidian, Moonstone, Navigator, Codex or Alchemy. Dark Brotherhood replaces Dark Parchment. Existing selections carry over.
- **New HUD and journal layouts.** Moonstone uses beveled stone tablets. Navigator pairs a rotating compass with graduated vertical meters. Obsidian has thin rings on a black background. Codex uses a bound journal without extra row numbers. Alchemy shows resource levels in glass orbs without duplicate bars.
- **FPS and frame time.** Enable **Display → Show FPS in game** for a live counter on the main display.
- **Optional Vulkan drivers.** On compatible Adreno devices, import a trusted AdrenoTools ZIP under **Display → Vulkan driver**. System Vulkan remains the default. The launcher remembers imported drivers and can switch back to System if startup fails. Supply your own driver packages.
- **Seven interface languages.** Choose English, Russian, German, French, Spanish, Italian or Polish under **Languages**, or leave detection on Automatic. This controls the launcher and built-in Duo interface. Game text and voices come from your PC files.
- **Single-screen journal.** LB/RB hints sit at the ends of the bottom section strip.

**Known issue.** In live Duo mode the local map may briefly disappear or stutter during terrain updates.

## 0.4.3 · Device test build · 2027-01-01

- Single-screen LB/RB hints follow the ends of the journal’s lower section strip.
- Display can import, select and remove AdrenoTools ZIPs. System Vulkan remains the default. The game checks the selected package before use and restores the selection after a successful frame.
- Languages sets the launcher and both stock OBUI themes together. The game’s detected language determines record decoding even when the interface uses another language.

## [0.4.2](https://github.com/staboness/Oblivion_Android_Duo/releases/tag/0.4.2) · 2027-01-01

Android ARM64, version code 68. This release includes the 0.4 changes below and the 0.4.1 launcher fix.

- **Single-screen settings.** Disabling the second display now leaves the launcher settings visible.
- **Touch maps.** Drag the native local and world maps and tap available markers. A drag ending on a marker does not trigger travel. Switching pages or opening a dialog cancels the gesture.
- **Native journal.** LB/RB and B follow the page and the lower frame. A remains beside the selected item or spell. Controller section changes use the native HUD buttons to reduce flicker.
- **Fast travel.** Suppress the upper pointer and native question from the first render pass while the lower map opens its confirmation.
- **Compass.** Both built-in themes add a gold rim and glass shading to the red and green quest arrows.

**Known issue.** In live Duo mode the local map can briefly become unavailable and stutter during terrain updates.

## 0.4 · 2027-01-01

Android ARM64, version code 66. The update uses the same package and signing certificate as 0.3.

- **Quest compass.** The live journal shares the HUD compass. The game's own route tells the lower screen whether to show a red arrow for a door or a green one for a nearby goal in the same location. Changing or clearing an objective updates the markers.
- **Local map.** Live movement updates just the player pin, with a correction for rotated interiors. The map refreshes when the native grid changes. Routine terrain and fog capture waits for a pause in movement. Frame times still need a handheld test.
- **Fast travel.** The question fits its contents at the center of the lower display. The buttons use the active OBUI palette and the same glyphs as the main HUD. Xbox shows a green A to confirm and a red B to cancel. The map stays visible while the game closes the dialog.
- **Launcher.** A shaded band and an accent line separate the tab strip from the active page.
- **Themes.** Added optional `live` and `questThroughDoors` fields and the `--quest-local` color. Existing themes can keep reading numeric `questBearings` and full map snapshots. Both bundled themes and the [OBUI guide](docs/OBUI.md) are updated.

## [0.3](https://github.com/staboness/Oblivion_Android_Duo/releases/tag/0.3) · 2026-12-31

Android ARM64, version code 65. Install over the public 0.2 package to keep launcher settings.

- **Controllers in every mode.** Single screen, live Duo and paused Duo share interaction prompts and menu controls. A press handled by a menu stays there until release. In the native journal, use LB/RB for sections and B to close.
- **Quest compass.** The lower HUD uses the game's active quest directions. Markers at the edges tell you which way to turn.
- **Fast travel.** Choose a location on the lower world map and answer in the center of that display by touch or controller. The game supplies the destination, question, answers and travel restrictions.
- **Live maps.** Player-only updates move the arrow without rebuilding location clusters or reloading the map. Older themes continue receiving complete snapshots. Frame times on hardware still need checking.
- **Launcher.** Switch between Game files, Saves, Display, Duo, Graphics, Controls and Mods by touch or with LB/RB. Mods unlocks once the game folder passes validation. Drag handles or use left/right to reorder enabled files. Apply or discard changes explicitly.

[Device checks and outstanding gameplay tests](docs/DEVICE_TEST_PLAN.md)

## [0.2](https://github.com/staboness/Oblivion_Android_Duo/releases/tag/0.2) · 2026-12-31

Android ARM64, version code 64. Install over the public package to retain settings.

- **Journal focus.** Character, Magic and quests now use the same glass highlight as Inventory in both bundled themes.
- **Quest entries.** The icon sits above a full-width title, date and description. Long entries wrap horizontally. Select an entry in **Active Quest** to open **Current Quests**, then select a quest there to track it.
- **World Map.** Unnamed objectives remain visible, even on crowded maps. They stay separate from location clusters and cannot trigger fast travel.
- **Load and Save.** The controller no longer sends repeated hover events when the preview clears focus. Holding a direction while entering the menu waits for a neutral input.
- **Language.** One selector controls journal captions and text decoding. **Automatic** checks the installed game first, then the device language. The original game files supply the actual translation.
- **Plugins.** A separate section unlocks when game files are ready. Drag enabled files by their handles or use left and right on the controller. Apply checks masters and dependencies and backs up the existing list. The game sees the new load order without changing file dates on storage.

[Device checks and outstanding gameplay tests](docs/DEVICE_TEST_PLAN.md)

## [0.1.61](https://github.com/staboness/Oblivion_Android_Duo/releases/tag/0.1.61) · 2026-12-31

First release of the independent Duo fork by staboness, based on Toby Tomkinson's Android port. The public package is `com.staboness.oblivionduo`. It can coexist with the development app. Choose the game and save folders on first launch.

Build 63 uses the plain **0.1.61** version in Android, the launcher and the game menu. It updates the previous public installation in place. Gameplay is unchanged.

### Included in the first public build

- Single-screen play and two journal modes. **Without pause** keeps the journal below the game. **With pause** shows a character preview above the journal and restores the lower HUD on close.
- Touch inventory, item details, dropping, equipment and stolen markers, spell selection, enchantment charge, timed benefits, map gestures and quest pages.
- Native movement, running and controller navigation for the paused Duo menus, including books, loot, dialogue, trade, crafting, repairs, persuasion and lockpicking.
- Music, sound effects, animated title screen, official DLC detection, configurable save directory, Arcane Tools and two bundled OBUI themes.

### Changed since 0.1.59

- Fixed lateral lockpick movement and disappearing hints when the right stick moves. Fixed repeated topic sounds during greetings and the cursor remaining on screen after dialogue.
- Added 16 rebindable gameplay actions. Occupied buttons swap. Menu navigation remains fixed. Camera sensitivity follows the game's Mouse Sensitivity setting with a separate vertical multiplier.
- Added last-active controller selection, disconnect fallback, manual button glyphs and three-second Android Back to exit. Save before using this shortcut.
- Added ESM/ESP selection with dependency checks, official archive checks and a backup before replacing an existing plugin list. The game still determines load order.
- Added an extra OBUI directory, seven languages for stock HUD and journal captions and separate Windows-1250, 1251 and 1252 game text decoding.
- Reduced redundant HUD transfers, added icon cache trimming, guarded large guest memory reservations and added optional frame-time logging. There is no measured FPS claim.
- Isolated the public app ID, signing certificate and USB permission callbacks. SDL uses Android gamepad events for paired controllers. Direct Steam BLE access and microphone capture are excluded.

### Verification and limits

The [regression report](docs/DEVICE_TEST_PLAN.md) distinguishes host tests, installation and player checks. The APK requires Android 9+, ARM64, Vulkan 1.1 and the original PC files described in [setup](README.md#set-up-the-game). Steam 1.2.0.416 is the verified executable. GOG, retail and other handhelds still need testing. OBSE, arbitrary DLL plugins, rumble and the 4 GB patch are unsupported. Journal localization covers the main captions only.

The upstream port's [release archive](RELEASES.md) uses its own version numbers.
