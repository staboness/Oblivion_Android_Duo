# Previous releases

## Version 0.2.6

Tag: `0.2.6` · Downloads: 856

# Oblivion for Android 0.2.6

APK: `Oblivion-0.2.6.apk` (arm64-v8a, Android 9+, Vulkan 1.1).

Discord: http://discord.gg/df3cK2JCqs

## Changed
- New Third Person has been removed due to conflict with NUI.
- NorthernUI's camera options are now in the launcher under Files > Mods:
  - Third-person camera: Oblivion, Skyrim or Free
  - 360-degree movement (off by default, causes snapping issues)
  - Camera inertia

## Fixed
- Custom GPU drivers failed to load on devices running Android 16 or older, so the game fell back to the system driver. This caused graphical artifacts on some devices and a freeze when opening the local map.
- Swiping on the world and local map moved the cursor instead of panning the map.
- Crash when swimming to the Shivering Isles entrance island.
- Crash when returning to the game after pressing Home or locking the screen.

### Note

Hotkeys require the [NorthernUI Hotkeys](https://www.nexusmods.com/oblivion/mods/51534) addon.

Please attach `port/log.txt` from your Oblivion folder to any bug report.


## Version 0.2.7

Tag: `0.2.7` · Downloads: 1718

# Oblivion for Android 0.2.7

APK: `Oblivion-0.2.7.apk` (arm64-v8a, Android 9+, Vulkan 1.1).

Discord: http://discord.gg/df3cK2JCqs

## New
- Frame generation and Checkerboard rendering
- More game settings in the launcher, grouped into the following categories:
  - Quality
  - View distance and fading
  - Distant objects
  - Water and reflections
  - Shadows and decals

## Changed
- Performance work. Most of it went into the main game thread, which is what limits the frame rate:
  - The game's own multithreading options (particles, face animation, temporary effects, lip-sync loading) are always on.
  - Faster versions of the game's memory allocator, strings, maths and critical sections.
  - The GPU skips saving render results that are never read back.
- Map panning speed no longer depends on the frame rate.

## Fixed
- NorthernUI ignored the settings in `NorthernUI.ini` and reset them to its defaults, including the camera mode and map pan speed. This also applied to the last 0.2.6 build.
- (Hopefully) stutters on variable refresh-rate devices.

### Note

Hotkeys require the [NorthernUI Hotkeys](https://www.nexusmods.com/oblivion/mods/51534) addon.

Please attach `port/log.txt` from your Oblivion folder to any bug report.


## Version 0.2.4

Tag: `0.2.4` · Downloads: 614

# Oblivion for Android 0.2.4

APK: `Oblivion-0.2.4.apk` (arm64-v8a, Android 9+, Vulkan 1.1).

Discord: http://discord.gg/df3cK2JCqs

<p align="center">
  <img width="768" height="432" alt="Screenshot_20261203-201504" src="https://github.com/user-attachments/assets/4b030b6e-5301-4d00-9d4e-885f062e3bc7" />
</p>

## New
- New Third Person mod integrated, alongside (limited) Pluggy and CameraCommands. Configuration can be done via the Mods tab.

## Changed
- **New launcher:**
  - It has the same layout as Skyrim with Files, Graphics, and Input/Output tabs.
  - The launcher is now translated into Spanish, Portuguese, Chinese, Japanese, Polish and Russian. It picks your phone's language on first start, and you can change it with the globe button.
- `port/log.txt` is now written from the moment the app opens. If the game closed unexpectedly, the next start records why and saves the crash report next to the log.

## Fixed
- Black screen after minimising the game and coming back
- Saves with Russian (Cyrillic) names could not be saved or loaded.
- OBSE mods that load their settings with `RunBatchScript` (for example Realistic Leveling) reported their INI file as missing.
- The game would not start on Adreno 505 and other older GPUs.
- When the GPU cannot start the renderer, a message now explains it instead of the game closing immediately.
- (Hopefully) crash at start on Android 17.

Please attach `port/log.txt` from your Oblivion folder to any bug report.


## Version 0.2.5

Tag: `0.2.5` · Downloads: 1119

# Oblivion for Android 0.2.5

APK: `Oblivion-0.2.5.apk` (arm64-v8a, Android 9+, Vulkan 1.1).

Discord: http://discord.gg/df3cK2JCqs

## Changed
- On the world and local map, swiping now pans the map like the right stick (with NorthernUI on). In other menus, swiping still moves the cursor.
- New Third Person no longer switches into its camera by itself when you walk outside. Use the P button to change the view.

## Fixed
- Crash when choosing a class during character creation.
- Russian (1C) voice files were not found in the game's archives or in Cyrillic-named folders, so characters had no voice.
- Character animations stuttered or froze while using the New Third Person camera with the stick or the touch stick.
- Changing the aspect ratio in the launcher had no effect in game.

Please attach `port/log.txt` from your Oblivion folder to any bug report.


## Version 0.2.3

Tag: `0.2.3` · Downloads: 1860

# Oblivion for Android 0.2.3

APK: `Oblivion-0.2.3.apk` (arm64-v8a, Android 9+, Vulkan 1.1).

Discord: http://discord.gg/df3cK2JCqs

## Changed
- NorthernUI's run speed (iSensitivityRun) defaults to 65 on new installs.
- The app is now marked as a game, so game launchers and app groupings pick it up.
- If you install your own version of NorthernUI, its files are kept: the app only adds its bundled NorthernUI files when you don't have your own, and never overwrites files you put in Data.

## Fixed
- Crash after 15 to 30 minutes of play (sound cleanup).
- Crash when opening alchemy/brewing gear.
- Detail presets not switching properly, and not sticking after settings were changed in-game. The preset label now matches what the game is using.
- Gyro and look settings chosen in the in-game panel being reset by the launcher at every start.
- Triggers and stick directions can be bound as buttons in Controller mapping, and binding a button to a different action stops it doing its old action.
- In-game settings (Invert Y, sensitivity, controls, video options) are now saved when the app goes to the background, not only when you quit from the game's menu.

### Note

Hotkeys require the [NorthernUI Hotkeys](https://www.nexusmods.com/oblivion/mods/51534) addon.

Please attach `port/log.txt` from your Oblivion folder to any bug report.


## Version 0.1.4

Tag: `0.1.4` · Downloads: 381

# Oblivion for Android 0.1.4

APK: `Oblivion-0.1.4.apk` (arm64-v8a, Android 9+, Vulkan 1.1).

## New
- GOG version supported: the GOG release of Oblivion 1.2.0.416 now works as well as the Steam one. Its game data is identical to Steam's, so it plays the same.

## Fixed
- 2 fps with the frame cap on fast phones (reported on a Snapdragon G1 Gen 2). The frame cap could "spin" the CPU instead of waiting, which dropped the game to about 2 fps with short bursts every few seconds.
- Physical keyboard and mouse: Keys now do only their normal PC action.
- Full-screen mode/black bar no longer shows on certain devices

Please attach `port/log.txt` from your Oblivion folder to any bug report.


## Version 0.2.2

Tag: `0.2.2` · Downloads: 1944

# Oblivion for Android 0.2.2

APK: `Oblivion-0.2.2.apk` (arm64-v8a, Android 9+, Vulkan 1.1).

Discord: http://discord.gg/df3cK2JCqs

<img width="768" height="432" alt="Screenshot_20261122-185401" src="https://github.com/user-attachments/assets/5df527d2-73b5-48c5-a4d3-83a32c865901" />

## New
- GOG version supported **updated**: *Both* the GOG releases of Oblivion 1.2.0.416 now work - there were slight differences in the .exe between the Deluxe and GOTY edition, and they've both been tested and confirmed to work correctly.
- Native gamepad support through integration of NorthernUI.
- As implied by the above - OBSE! Limited to mods that don't use .dll files.

### **Controls (NorthernUI)**

| Button                   | Action                |
| ------------------------ | --------------------- |
| Left stick / right stick | Move / look           |
| A                        | Activate              |
| B                        | Journal               |
| X                        | Ready / sheath weapon |
| Y                        | Jump                  |
| LB                       | Grab objects          |
| RB                       | Cast spell            |
| LT                       | Block                 |
| RT                       | Attack                |
| L3                       | Toggle sneak          |
| R3                       | Change camera         |
| D-pad                    | Hotkeys 1 to 4        |
| Back / Start             | Wait / pause          |

Hotkeys require the [NorthernUI Hotkeys](https://www.nexusmods.com/oblivion/mods/51534) addon.

## Fixed
- Black bar at the bottom of the screen on certain devices.


Please attach `port/log.txt` from your Oblivion folder to any bug report.


## Version 0.1.3

Tag: `0.1.3` · Downloads: 377

# Oblivion for Android 0.1.3

APK: `Oblivion-0.1.3.apk` (arm64-v8a, Android 9+, Vulkan 1.1).
SHA-1 `e74c55c378825480eedb6b2c781946bc4bef3555`

## Fixed
- Mali GPUs: geometry no longer explodes into streaks on Mali GPUs (Exynos, Dimensity, Tensor, Kirin), which lack the clip-distance feature.

## Performance
- Each thread keeps its own cache of recently freed small blocks and reuses them without taking the global heap lock. In testing, an allocate-and-free went from about 34 ms to 5 ms. Freeing the same block twice is still detected and logged though.
- A thread that re-enters a lock it already holds now just counts up the way Windows does, instead of going through the real lock each time.
- Memory copies: the base memcpy routine, about 10% of all CPU, now runs as Android's native copy.
- The game reads the clock hundreds of thousands of times a second. QueryPerformanceCounter, GetTickCount and timeGetTime now read the processor's hardware timer instead of making a system call.
- A missing Data folder is now remembered after the first check - no repeated path search and log line each time.

Please attach `port/log.txt` from your Oblivion folder to any bug report.


## Test Version

Tag: `Testing` · Downloads: 24

# Oblivion for Android

Testing version only.

## Version 0.1.2

Tag: `0.1.2` · Downloads: 211

# Oblivion for Android 0.1.2

APK: `Oblivion-0.1.2.apk` (arm64-v8a, Android 9+, Vulkan 1.1).
SHA-1 `11e4c6ad4b1b2fd5078c5d2dc776977cebd03d8a`

## Launcher
- Files: pick the game folder (internal storage, SD card or USB), choose and order data files, and pick a GPU driver - the system driver or a custom Turnip/Adreno driver.
- The graphics tab has all of Oblivion's own video options are under Base game settings: preset (Low, Medium, High, Ultra High or Custom), resolution and aspect, antialiasing, texture size, Bloom/HDR, distant land, buildings and trees, water reflections and ripples, actor shadows, self-shadows, grass and canopy shadows, and shadow filtering.
- Input: touch controls, controller button mapping, Nintendo A/B layout, gyro aim and no-analog-stick controls.

## Controls (controller)
| Button | Action |
|---|---|
| Left stick / right stick | Move / look |
| A | Activate |
| B | Menu / journal |
| X | Ready weapon |
| Y | Jump |
| LB | Run (hold Shift; walks while Always Run is on) |
| RB | Cast spell |
| LT / RT | Block / attack |
| L3 / R3 | Sneak / change camera |
| D-pad | Hotkeys 1 to 4 |
| Back / Start | Wait / pause |

### Fixed from previous 0.1 build
- 0.1.0 failed to start (a missing audio library was still listed).
- Crash at startup ("guest fail-fast c0000409") while setting up sound.
- Random crash about a minute into gameplay caused by the music player (heap corruption).
- Crash with "no recompiled code at 007a28e0": four game functions weren't recompiled because of how the original compiler laid out error-handling code.

Please attach `port/log.txt` from your Oblivion folder to any bug report.

