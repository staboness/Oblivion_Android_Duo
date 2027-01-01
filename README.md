# Oblivion Duo

**Oblivion Duo** adapts [Toby Tomkinson's Android port of The Elder Scrolls IV: Oblivion](https://github.com/ttom795/Oblivion_Android) for dual-screen handhelds. Keep playing while you manage inventory on the lower display, pause to inspect your character, or play with the original single-screen interface.

The original Android port is by [Toby Tomkinson (ttom795)](https://github.com/ttom795). [staboness](https://github.com/staboness) developed the dual-screen support and interface for this independent fork.

## [Download 0.4.5 for Android ARM64](https://github.com/staboness/Oblivion_Android_Duo/releases/tag/0.4.5)

Download [Oblivion-Duo-0.4.5.apk](https://github.com/staboness/Oblivion_Android_Duo/releases/download/0.4.5/Oblivion-Duo-0.4.5.apk). You need your own PC installation of **Oblivion 1.2.0.416**. The Steam edition is the verified target. Read [setup](#set-up-the-game) before launching.

Already using the public build? Install the new APK over it to keep your preferences.

The public **Oblivion Duo** app (`com.staboness.oblivionduo`) installs alongside **Oblivion** development builds. On first launch grant storage access, choose your game folder and check your save folder. Each app has its own launcher preferences. If you select the same folders, both apps can write the same saves, game configuration and plugin list. Back up your files and run only one copy at a time.

### What's in this release

- **Three display modes.** Use the live journal, the paused journal with a character preview, or the native single-screen interface. The launcher detects the lower display and remembers resolution and aspect ratio for the main display.
- **Controller support.** With one or two screens, navigate dialogue, shops, containers, books, crafting, persuasion and locks. Change gameplay bindings in **Options → Controls**. Choose automatic or manual Xbox, Nintendo and PlayStation button labels.
- **Journal and HUD.** Track health, magicka, fatigue, timed benefits and enchantment charge. Inspect items with a long press, use **Drop item** where available, and explore local and world maps with touch controls. The selected theme controls focus highlights in Character, Magic, Inventory and quest lists.
- **Files and themes.** Reorder active plugins, check dependencies, select an extra OBUI folder and choose Automatic or one of seven interface languages.

### What's new in 0.4.5

- Choose from eight built-in interfaces under **Duo → Theme**. Default Parchment retains the classic layout. Dark Brotherhood replaces Dark Parchment and keeps its saved selection. Try Arcane Glass, Obsidian, Moonstone, Navigator, Codex or Alchemy for different HUDs and journals.
- Enable **Display → Show FPS in game** to see frame rate and average frame time on the main screen. You can compare the system Vulkan driver with a compatible imported driver on Adreno devices.
- **Languages** changes the launcher and the built-in Duo interface together. The game still uses your own installed text and voice files.
- In the single-screen journal, LB/RB prompts sit at either end of the lower section strip.

**Known issue.** The live local map can briefly disappear and stutter while terrain refreshes.

See the [changelog](CHANGELOG.md) and [device checklist](docs/DEVICE_TEST_PLAN.md).

[Build from source](#build-from-source) · [Create an OBUI theme](docs/OBUI.md) · [OBUI types](docs/obui.d.ts) · [Licence](LICENSE.md)

## Two screens in play

- **Without pause** — the main display keeps the original game HUD. Character, Inventory, Magic and Map & Quests stay open below. Tap to change pages, pinch to zoom and drag to pan the map.
- **With pause** — the lower HUD gives way to the journal when you press the journal button. The upper display shows your character. In the world, the lower compass points toward active quest objectives and indicates which way to turn when they are behind you.
- **Actions** — tap an item or spell to use or select it. Confirm lower-map travel in the center of the lower display by touch or with A/B. Item quantities and other native dialogs stay on the main display.
- **Weapon charge** — enchanted weapon rows in the inventory show remaining charge.
- **Arcane Tools** — tap **Arcane Tools** on the lower display. Toggle God Mode or NoClip (TCL), restore attributes, recharge your weapon, repair equipped gear, add items, grant gold or lockpicks, or travel. Save first. Test cells and unnamed world coordinates are not guaranteed safe landing spots.
- **Catalog** — search active ESM and ESP records by display name, editor ID, plugin or Form ID. New content appears when the game loads the plugin. A file in Data alone does not activate a mod.
- **Themes** — the launcher exports a starter `default.obui` and `README.md` to `/sdcard/Oblivion UI/` after storage permission is granted. Updated untouched examples are also exported to `Oblivion UI/Starter kits/<app version>/`; existing files are never overwritten. Give your copy a unique manifest ID and filename, then tap **Duo → Reload themes**. The [OBUI guide](docs/OBUI.md) covers the API. Eight bundled themes: Default Parchment, Arcane Glass, Dark Brotherhood (replaces Dark Parchment), Obsidian, Moonstone, Navigator, Codex and Alchemy. The collection includes different HUD meters, journal navigation and matching Arcane Tools palettes; custom OBUI packages remain supported.

## Set up the game

Use an **arm64 Android device with Android 9 or later and Vulkan 1.1**. The second screen must be exposed to Android as a separate presentation display. Mirroring alone cannot show the journal independently.

1. Copy your own **2006 PC edition, version 1.2.0.416**, to a writable folder on the device. Oblivion Remastered uses a different game executable. Keep the full `Data/` directory, including `Data/Oblivion.esm`. Place both 32-bit DLLs, `binkw32.dll` and `d3dx9_27.dll`, beside `Oblivion.exe` at the top level.
2. Open Oblivion Duo, grant the requested storage access and choose **Select folder**. Pick the folder containing `Oblivion.exe`. The launcher checks the executable and required files before enabling **Play**.
3. Settings use seven tabs across the top. Tap a tab or press LB/RB to switch. Use the D-pad to move through the open page. On a dual-screen device, use the lower display for settings and press **Play** on the main display. On a single screen, use **Settings** beside the play button.
4. To keep the original in-game HUD and journal, turn off **Display → Use second screen**. With Duo enabled, choose **Duo → Theme**. The game falls back to its original interface if no secondary display is available.
5. The default save folder is `/sdcard/OblivionSaves`. Put your `.ess` files directly there or choose **Saves → Choose saves folder** before launching. Back up your saves before updating.

**Executable compatibility:** the current APK is validated against the Steam 1.2.0.416 build. GOG and retail executables have not yet been verified; the launcher rejects unknown hashes rather than risking a crash. See [Duo architecture and binary comparison](docs/DUO_ARCHITECTURE.md).

The APK includes the native runtime and statically recompiled code. Game data, the PC executable and the two DLL files must be provided separately. The app reads these files locally.

When the active plugin list is missing, the launcher creates `port/save/Documents/Oblivion/Plugins.txt` for installed official DLC with the required archives. Existing lists are preserved. **Animated main menu** is independent of **Skip startup videos**.

### Mods, themes and language

- **Mods** opens once **Game files** points to a valid installation. Check ESM/ESP files to enable them. Drag an enabled file by its handle, or highlight that handle with a controller and press left to move up or right to move down. Oblivion.esm stays first. Masters and dependencies must precede the files that use them.
- Choose **Apply load order** to save or **Discard changes** to reload the saved order. Duo checks headers and official DLC archives and backs up an existing list as `Plugins-*.bak` before replacing it. The game sees the chosen order on the next launch through virtual file dates. Files on storage retain their timestamps. An existing list stays under its original manager until you apply changes. Keep a separate save before changing mods.
- **Duo → Choose extra theme folder** includes an additional directory on internal storage or an SD card. The standard folder and packaged themes remain available. **Use standard folders only** forgets the extra path. Neither operation deletes files.
- **Languages** sets the launcher, stock HUD and journal together. Choose Automatic, English, Русский, Deutsch, Français, Español, Italiano or Polski. Automatic checks Oblivion.esm, then the device language, then English. The app uses the detected game language to decode PC records. Game content and voices come from your own files. See the [OBUI API](docs/OBUI.md) for custom themes.

### Optional Vulkan drivers

Open **Display → Vulkan driver → Import ZIP** and pick a trusted AdrenoTools package for Adreno on ARM64. The archive must contain a top-level `meta.json` and the matching `.so` library. Driver code runs with the app’s permissions. Import copies the files into private storage. Select the imported driver in the list to use it on the next launch. Choose **System** to switch back, or select a package and press **Remove** to delete its private copy.

System Vulkan is the default. The app checks package integrity and probes Vulkan 1.1. If initialization fails, or the game exits before presenting its first frame, the next launch uses System. The Display tab shows the GPU after a successful launch. APKs include [libadrenotools](https://github.com/bylaws/libadrenotools/tree/8fae8ce254dfc1344527e05301e43f37dea2df80) and its pinned dependency. Users supply their own driver packages.

## Controls

Controller actions and button hints work independently of the second display. In the native journal, LB/RB change sections, left/right switch pages and B closes the journal. In the live journal, the controller stays with the game while you use the lower touchscreen. A lower fast-travel prompt temporarily takes the controller until you answer.

The table uses Xbox defaults. The last active controller takes over. **Controls → Button prompts** in the launcher chooses Automatic, Xbox, Nintendo or PlayStation glyphs. The separate Nintendo toggle swaps A/B and X/Y.

Hold the **Android system Back key** for three seconds to exit the game. Save first. The controller Back/Select button still defaults to Wait.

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

In **Map & Quests**, select a history entry in **Active Quest** to open **Current Quests**. Choose an ongoing quest there to track it. **World Map** shows the destination when the game supplies one. Quest arrows remain separate from clusters of travel locations.

In all three modes, use **A** to interact or continue a quest notification. During looting, **X** takes everything when available and **B** exits. In paused Duo mode, scroll and tap the lower inventory to inspect your belongings. The upper screen handles transfers. In lockpicking, moving the right stick keeps controller prompts visible.

In any display mode, open **Options → Controls** with native gamepad actions enabled.

- Adjust with the D-pad or left stick. The main sensitivity slider uses the PC game's Mouse Sensitivity setting. Vertical speed is relative. On a settings row, **A** saves, **B** cancels and **X** opens PC controls.
- Choose **Button mapping**, select a gameplay action, tap **A**, release it and press a new button. Occupied buttons swap actions. Wait five seconds to cancel capture. **Y** saves, **X** restores defaults in the draft and **B** returns to the previous page. Press **B** again to discard the draft. Menu navigation stays fixed. The game stores bindings and stick settings in `port/save/gamepad.cfg`.
- In Wait or Sleep use left/right to adjust hours, **A** to confirm and **B** to cancel.

### Main display controls in all modes

Use the D-pad or left stick to move focus. The table uses Xbox names. The prompts follow the current controller layout.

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

Choose a mode in **Duo → Journal mode**.

- **Without pause** (default): the lower journal stays open during gameplay, with the original HUD on the primary display. Native dialogs and pause menus temporarily prevent journal actions. Enable **Disable native journal** to suppress the game's journal hotkey (including its controller binding and F1–F4 shortcuts).
- **With pause**: Tab opens the lower journal and displays the character preview on the primary display. The native journal shortcut is required and its disable option is unavailable.

Turning off the second screen keeps the original HUD and journal with controller support. The settings take effect on the next game launch.

The launcher automatically enables keyboard and mouse controls on Android emulators using ranchu or goldfish. Tab opens the journal unless its shortcut is disabled. E jumps, C casts and F8 releases or captures the mouse so you can reach the lower display.

## Local checks

Run the HUD and journal regression tests from the repository root with Node.js and a C++17 compiler. The native test uses simulated game data and does not need game files.

```sh
node --test tools/test_*.js
sh tools/test_launcher.sh  # JDK 17 and Android SDK Platform 34
cc -std=c11 -Iruntime tools/test_plugin_order.c runtime/oblivion_plugin_order.c -o /tmp/test-plugin-order && /tmp/test-plugin-order
c++ -std=c++17 -D__ANDROID__ -DGAME_OBLIVION -Iruntime tools/test_duo_hud.cpp \
  runtime/oblivion_hud_effects.cpp runtime/oblivion_menu_input.cpp runtime/oblivion_loot.cpp runtime/oblivion_journal_map.cpp \
  -o /tmp/test-duo-hud && /tmp/test-duo-hud
```

With SDL2 installed, run the extra host checks on macOS.

```sh
cc -std=gnu11 -DGAME_OBLIVION -Iruntime -ffunction-sections -O1 -Wl,-dead_strip \
  tools/test_guest_alloc.c runtime/heap.c -o /tmp/duo-alloc && /tmp/duo-alloc
cc -std=gnu11 -DGAME_OBLIVION -Iruntime -ffunction-sections -O1 -Wl,-dead_strip \
  tools/test_gamepad_ini.c runtime/skyrim_shims.c -o /tmp/duo-ini && /tmp/duo-ini
cc -std=gnu11 -DGAME_OBLIVION -D__ANDROID__ -Iruntime -ffunction-sections -O1 -Wl,-dead_strip \
  -I"$(sdl2-config --prefix)/include" $(sdl2-config --cflags) runtime/input.c tools/test_pad_devices.c $(sdl2-config --libs) \
  -o /tmp/duo-pads && /tmp/duo-pads
```

**Graphics → Log frame times (DuoPerf)** is off by default. Enable it before launch and use `adb logcat -s DuoPerf:I` during gameplay. Each roughly ten-second window reports FPS, median, p95 and p99 frame intervals plus average CPU time inside Present and the Duo frame hook. The hook includes journal, menu and tools work. GPU execution and WebView time need separate profiling. Pauses above three seconds reset the measurement window.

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

For the public package configuration, run `sh gradlew :app:assembleRelease :app:lintRelease -PduoRelease=true` from `android/`. The output is unsigned. Use a private release key outside Git to sign your own builds. To verify an official APK, put Android SDK Build Tools 36.0.0 on PATH and run `python3 tools/check_release.py /path/to/file.apk 0.2` from the repository root. This checks the public Duo certificate, version, permissions, native libraries and both bundled themes against this checkout.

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

The Elder Scrolls, Oblivion, Bethesda and related names and assets belong to their respective owners. This project is independent of Bethesda. Supply your own game files. Keep game files and generated sources out of Git and theme archives. The APK includes attribution notices under `assets/licenses/`.
