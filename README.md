# Oblivion Duo

**Oblivion Duo** adapts [Toby Tomkinson's Android port of The Elder Scrolls IV: Oblivion](https://github.com/ttom795/Oblivion_Android) for dual-screen handhelds. The game runs on the main display. The second display becomes a permanently available, touch-controlled journal.

The original Android port is by [Toby Tomkinson (ttom795)](https://github.com/ttom795). [staboness](https://github.com/staboness) developed the dual-screen support and interface for this independent fork.

**First preview.** The dual-screen layout has been tested in the Android Emulator with a 1280 × 960 secondary display. Testing on a physical Retroid Pocket Duo is still pending.

[Build from source](#build-from-source) · [Create an OBUI theme](docs/OBUI.md) · [OBUI types](docs/obui.d.ts) · [Licence](LICENSE.md)

## Two screens in play

- **Exploring** — the main display keeps the original game HUD, controls and camera.
- **Journal** — Character, Inventory, Magic and Map & Quests remain available on the second display throughout gameplay. Tap to change pages, pinch to zoom and drag to pan the map. No Tab or character preview is required.
- **Actions** — tap an item or spell to use or select it. When the game asks for confirmation or a quantity, answer on the main screen.
- **Weapon charge** — enchanted weapon rows in the inventory show remaining charge.
- **Arcane Tools** — tap **Arcane Tools** on the lower display. Toggle God Mode or NoClip (TCL), restore attributes, recharge your weapon, repair equipped gear, add items, grant gold or lockpicks, or travel. Save first. Test cells and unnamed world coordinates are not guaranteed safe landing spots.
- **Catalog** — search active ESM and ESP records by display name, editor ID, plugin or Form ID. New content appears when the game loads the plugin. A file in Data alone does not activate a mod.
- **Themes** — the launcher exports a starter `default.obui` and `README.md` to `/sdcard/Oblivion UI/` after storage permission is granted. Updated untouched examples are also exported to `Oblivion UI/Starter kits/<app version>/`; existing files are never overwritten. Give your copy a unique manifest ID and filename, then tap **Duo Settings → Reload themes from Oblivion UI**. The [OBUI guide](docs/OBUI.md) covers the API. Parchment and Dark Parchment stay bundled.

## Set up the game

Use an **arm64 Android device with Android 9 or later and Vulkan 1.1**. The second screen must be exposed to Android as a separate presentation display. Mirroring alone cannot show the journal independently.

1. Copy your own **2006 PC edition, version 1.2.0.416**, to a writable folder on the device. Oblivion Remastered uses a different game executable. Keep the full `Data/` directory, including `Data/Oblivion.esm`. Place both 32-bit DLLs, `binkw32.dll` and `d3dx9_27.dll`, beside `Oblivion.exe` at the top level.
2. Open Oblivion Duo, grant the requested storage access and choose **Select folder**. Pick the folder containing `Oblivion.exe`. The launcher checks the executable and required files before enabling **Play**.
3. On a dual-screen device, use the lower display for settings and press **Play** on the main display. On a single screen, use **Settings** beside the play button.
4. To keep the original in-game HUD and journal, turn off **Display → Use second screen**. With Duo enabled, choose **Duo Settings → Theme**. The game falls back to its original interface if no secondary display is available.
5. The default save folder is `/sdcard/OblivionSaves`. Put your `.ess` files directly there or choose **Saved games → Choose saves folder** before launching. Back up saves before testing a preview build.

**Executable compatibility:** the current APK is validated against the Steam 1.2.0.416 build. GOG and retail executables have not yet been verified; the launcher rejects unknown hashes rather than risking a crash. See [Duo architecture and binary comparison](docs/DUO_ARCHITECTURE.md).

The physical Retroid Pocket Duo preview has working native gameplay controls, walking/running, music and sound effects. The paused journal keeps the native aiming reticle, sneak indicator and target health in the world. The lower HUD shows timed benefits while they last. See the [hardware testing roadmap](docs/DEVICE_TEST_PLAN.md).

When the active plugin list is missing, the launcher creates `port/save/Documents/Oblivion/Plugins.txt` for installed official DLC with the required archives. Existing lists are preserved. **Animated main menu** is independent of **Skip startup videos**.

## Controls

Default Xbox-style labels are shown below. The journal also has button hints for Switch and PlayStation layouts.

| In the world | Action |
| --- | --- |
| Left / right stick | Move / look |
| A / B | Activate / open journal |
| X / Y | Ready or sheath / jump |
| LB / RB | Grab / cast |
| LT / RT | Block / attack |
| L3 / R3 | Toggle sneak / change camera |
| D-pad | Hotkeys 1–4 |
| Back / Start | Wait / pause |

In **With pause** mode, use **A** to interact or continue a quest notification. During looting, **X** takes everything when available and **B** exits. Scroll and tap the lower inventory to inspect your belongings. The upper screen handles transfers. Move the right stick to use the pointer again.

In **With pause**, select **Options → Controls** with the native gamepad. Adjust with the D-pad or left stick. **A** saves to `port/save/gamepad.cfg`, **B** cancels, **X** opens the original PC controls. In Wait or Sleep use left/right to adjust hours, **A** to confirm and **B** to cancel.

### Upper-screen controls in With pause

Use the D-pad or left stick to move focus. The right stick restores the pointer. The table uses Xbox names. The prompts follow the current controller layout.

| Menu | Buttons |
| --- | --- |
| Lockpicking | Left stick or D-pad left/right selects a pin. Flick up to lift it. A sets it, X tries automatically, B exits |
| Books and scrolls | LB previous, RB next, B close, X take when available |
| Dialogue | A advance or choose, left/right move to services, B leave when Goodbye is available |
| Trade and loot | LB player inventory, RB merchant or container, A select, B exit. X opens Haggle in trade or takes all in loot |
| Price and quantity | Left/right adjust, A confirm, B cancel |
| Repair and recharge | A select, B exit. Y repairs all when offered |
| Enchanting, sigil stones, alchemy and spellmaking | A select, X create, B back |
| Effect settings | Left/right adjust, LB/RB take larger steps on sliders, X accepts the effect or A on a slider, Y deletes when available, B cancels |
| Spell purchase and training | A select, B exit, X Haggle when offered |
| Persuasion | A starts a round or plays the highlighted wedge. Select a wedge with the D-pad or left stick. X rotates when available. Outside a round, Y bribes and B exits when allowed |

### Journal mode

Choose a mode in **Duo Settings → Journal mode**.

- **Without pause** (default): the lower journal stays open during gameplay, with the original HUD on the primary display. Native dialogs and pause menus temporarily prevent journal actions. Enable **Disable native journal** to suppress the game's journal hotkey (including its controller binding and F1–F4 shortcuts).
- **With pause**: Tab opens the lower journal and displays the character preview on the primary display. The native journal shortcut is required and its disable option is unavailable.

Both options are unavailable when the second screen is disabled; the original single-screen game remains unchanged. The settings take effect on the next game launch.

The launcher automatically enables keyboard and mouse controls on Android emulators using ranchu or goldfish. Tab opens the journal unless its shortcut is disabled. E jumps, C casts and F8 releases or captures the mouse so you can reach the lower display.

## Local checks

Run the HUD and journal regression tests from the repository root with Node.js and a C++17 compiler. The native test uses simulated game data and does not need game files.

```sh
node --test tools/test_*.js
sh tools/test_launcher.sh  # JDK 17 and Android SDK Platform 34
c++ -std=c++17 -D__ANDROID__ -DGAME_OBLIVION -Iruntime tools/test_duo_hud.cpp \
  runtime/oblivion_hud_effects.cpp runtime/oblivion_menu_input.cpp runtime/oblivion_loot.cpp \
  -o /tmp/test-duo-hud && /tmp/test-duo-hud
```

## Build from source

Use Python 3.10+, JDK 17, Android SDK Platform 34, Build Tools 34, CMake 3.22.1 and NDK `29.0.14206865`. Set `ANDROID_HOME` to the Android SDK directory. Set `JAVA_HOME` for the build shell if your default Java version differs.

On macOS or Linux, start in the repository root with a Python virtual environment active. Set `GAME` to your PC install directory. Regenerate after updating the discovery tools to include the exterior travel code. The first generation step produces a large local `gen/` directory.

```sh
GAME="/path/to/Oblivion"
python3 -m pip install capstone==5.0.9 pefile==2024.8.26
python3 tools/regen_gen.py "$GAME"
python3 tools/check_imports.py "$GAME/Oblivion.exe" "$GAME/d3dx9_27.dll" "$GAME/binkw32.dll"
cd android
sh gradlew :app:assembleDebug
```

The APK is at `android/app/build/outputs/apk/debug/app-debug.apk`. After changing only the UI, rerun the Gradle step. Use `-Pdual=true` for a separate install with package ID `com.tj.oblivion.dual`. The in-app display switch works in both builds.

On Windows, run `build_windows.bat "C:\Games\Oblivion"` from the repository root with `ANDROID_HOME` set. The script downloads a local JDK 17 if needed and writes `Oblivion-debug.apk` at the root.

## Compatibility and support

The port supports DLC and mods that work without OBSE. OBSE plugins, gamepad rumble and the 4 GB patch are unsupported. The original port lists [NorthernUI Hotkeys](https://www.nexusmods.com/oblivion/mods/51534) for hotkeys. Compatibility can vary with the installed UI and game files.

For a Duo issue, include the app version shown in the launcher, device, display sizes, theme, input method and steps to reproduce. The game folder contains `port/log.txt` for the latest run. Review logs for personal paths before sharing.

[Original port demonstration](https://www.youtube.com/watch?v=cWujRxtQTP0) · [Upstream community](http://discord.gg/df3cK2JCqs)

<details>
<summary>Original Android port · release archive and download statistics</summary>

[Upstream release notes](RELEASES.md) · [Original repository](https://github.com/ttom795/Oblivion_Android)

The original project hid earlier APKs because of their icon. The counts below refer to the original port.

<!-- DOWNLOAD_STATS_START -->
<picture><img src="https://img.shields.io/badge/Archived%20Downloads-9%2C105-blue" alt="Archived Downloads"></picture>

### Archived Releases

| Release | Downloads |
|---|---:|
| Version 0.2.7 | 1,719 |
| Version 0.2.6 | 856 |
| Version 0.2.5 | 1,119 |
| Version 0.2.4 | 614 |
| Version 0.2.3 | 1,860 |
| Version 0.2.2 | 1,944 |
| Version 0.1.4 | 381 |
| Version 0.1.3 | 377 |
| Version 0.1.2 | 211 |
| Test Version | 24 |

**Archived downloads: 9,105**
<!-- DOWNLOAD_STATS_END -->

</details>

## Credits and licence

Original Android port copyright © 2026 Toby Tomkinson. See [LICENSE.md](LICENSE.md) for the applicable terms and attribution requirements. Third-party components retain their own licences, including SDL2 in `android/app/jni/SDL2` and dxvk-native in `android/app/jni/dxvk`.

The Elder Scrolls, Oblivion, Bethesda and related names and assets belong to their respective owners. This project is independent of Bethesda. Supply your own game files. Do not redistribute game files or anything generated from them, including through public commits or theme archives.
