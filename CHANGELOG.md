# Oblivion Duo changelog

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
