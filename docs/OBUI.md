# Make an Oblivion Duo theme

An **OBUI** is a ZIP archive with the extension `.obui`. Android reads its palette to style the launcher and loads its HTML, CSS and JavaScript into a WebView on the second screen. You can recolour the existing HUD and journal without writing JavaScript, or implement both views yourself.

This guide covers **format 1**. The [TypeScript declarations](obui.d.ts) describe the data a theme can receive and the commands it can send. The [shared theme](../android/app/src/main/obui/common) is a working implementation.

[First theme](#first-theme) · [Package rules](#package-rules) · [Palette](#palette) · [HUD](#hud) · [Journal](#journal) · [Commands](#commands) · [Images and maps](#images-and-maps) · [Testing](#testing)

## First theme

After the launcher has storage access, it creates **Oblivion UI** in internal storage. It puts a copy of the light theme and this README there. Existing files are left untouched. All eight built-in themes load from the APK. Dark Brotherhood keeps the original `dark` ID so existing selections carry over.

**Duo → Choose extra theme folder** adds one directory, including removable storage. The scanner reads direct children only. Bundled IDs take priority, followed by the standard folder and then the extra folder. Give each package a distinct ID. A missing SD card falls back to the packaged theme. Reinsert it and use **Reload themes**. Starter files are written only under the standard folder.

**1. Start with a working package.** Use the current starter from `Oblivion UI/Starter kits/<app version>/default.obui` (or the original root example if using an older release). Copy it to a new directory, unzip it and edit the files. Existing packages and guides are never overwritten. A file manager is enough. Here is an optional ADB workflow for macOS or Linux.

```sh
PACKS=$(mktemp -d)
VERSION=0.1.61 # replace with your installed app version
adb pull "/sdcard/Oblivion UI/Starter kits/$VERSION/default.obui" "$PACKS/"
THEME="$PACKS/ember"
python3 -m zipfile -e "$PACKS/default.obui" "$THEME"
echo "$THEME"
```

**2. Give it a unique identity.** Replace `manifest.json` in the extracted directory with the following content.

```json
{
  "formatVersion": 1,
  "id": "ember",
  "name": "Ember"
}
```

In `theme.css`, change the existing `--heading` to `#743820` and `--accent` to `#843b23`. Leave the other values in place. The tab text, launcher headings and Play button should change colour. Edit the extracted `hud.css` or `journal.css` if you want to change the layout too.

**3. Package and install.** Zip the contents of the theme directory directly, rename the archive to `ember.obui` and put it next to `default.obui`. If using ADB, run these commands in the same shell.

```sh
(cd "$THEME" && python3 -m zipfile -c "$PACKS/ember.obui" .)
python3 -m zipfile -l "$PACKS/ember.obui"
adb push "$PACKS/ember.obui" "/sdcard/Oblivion UI/ember.obui"
```

The listing should start at the archive root, with entries such as `index.html` and `manifest.json`. Open the launcher, enable **Display → Use second screen**, then select **Duo → Theme → Ember**. The launcher changes immediately. Start the game to test both views. After edits, repack the archive, copy it back and tap **Reload themes**. The filename is independent of the display name. Use only trusted packages because they contain JavaScript and can select inventory items. Keep the editable sources somewhere permanent before removing the temporary directory.

**Maintaining a theme in the repository.** For a palette that follows updates to the shared layout, copy [default/](../android/app/src/main/obui/default) to `android/app/src/main/obui/ember/`. Edit its two files and add `'ember'` to the `packObuiThemes` list in [app/build.gradle](../android/app/build.gradle). Run `cd android` and `sh gradlew :app:packEmberObui`. Gradle combines the shared files, theme directory and `parchment.webp`. The APK build runs these tasks automatically. Do not duplicate shared filenames in the theme directory. A standalone archive with its own markup can use the manual packaging method above without changing Gradle.

## Package rules

| Entry or limit | What the loader expects |
| --- | --- |
| `manifest.json` | UTF-8 JSON up to 64 KiB with integer `formatVersion: 1`, unique `id` matching `[a-z0-9][a-z0-9_-]*` and a non-blank display `name`. The launcher saves the ID. |
| `index.html` | Entry page at `https://obui.invalid/index.html`. Include your own stylesheet and script links. |
| `theme.css` | Required at the root. The native launcher reads it directly. Load it after the other stylesheets in your HTML. |
| Other files | Local resources such as JS, CSS, fonts, SVG and WebP. Use conventional lowercase extensions so Android can infer the MIME type. |
| Paths | Case-sensitive. Each segment uses ASCII letters, digits, dot, underscore or hyphen. Separate with `/`. Absolute paths, empty segments, `.`, `..` and duplicate file entries are rejected. |
| Size | At most 256 non-directory entries and 16 MiB total uncompressed, including the three required files. |

The loader reads `default.obui` first. Its ID is `parchment`. The built-in collection consists of the default and seven opt-in packages: `arcane-glass`, `dark` (Dark Brotherhood), `obsidian`, `moonstone`, `navigator`, `codex`, and `alchemy`. Their matching filenames and IDs are reserved. The old ID `dark-parchment` resolves to `dark` (Dark Brotherhood), so existing selections migrate automatically. Invalid extra packs and duplicate IDs are skipped. Unknown selections fall back to the default pack.

To rebuild only the bundled archives after editing shared files, run `sh gradlew :app:packDefaultObui :app:packDarkObui` from `android/`. The output directory is [assets/obui](../android/app/src/main/assets/obui).

The WebView blocks network loads and file/content access. Resources are served from the in-memory archive. Use external local scripts with `defer`, local CSS and relative URLs. Inline scripts, inline event handlers, remote fonts, network requests and CDN dependencies are blocked. The two virtual image routes below are reserved. The page has this content security policy.

```text
default-src 'none'; script-src 'self'; style-src 'self'; img-src 'self' data:; font-src 'self'
```

## Palette

Use the [light](../android/app/src/main/obui/default/theme.css) or [dark](../android/app/src/main/obui/dark/theme.css) palette as your starting point. Define each shared token once in `:root`. The launcher scans the text of `theme.css`, including comments. It reads literal `#RRGGBB` or `#RRGGBBAA` values with a trailing semicolon. It cannot evaluate `var()`, `color-mix()`, selectors or media queries. Missing native colours fall back to app resources.

| CSS token | Purpose |
| --- | --- |
| `--paper`, `--paper-image`, `--edge` | Page base, stretched texture and outer borders. The launcher also uses the paper colour for text on the primary button. |
| `--ink`, `--heading`, `--accent`, `--muted` | Body text, headings and controls, primary button and journal highlights, quieter text. |
| `--rule`, `--icon-paper` | Dividers, outlines and the background of icons and settings groups. |
| `--health`, `--magicka`, `--fatigue` | Resource colours. The native error and success colours also use health and fatigue. |
| `--value`, `--minor-tick` | Numeric readouts and minor compass marks in the web UI. |
| `--meter-track`, `--meter-edge`, `--glass-rim` | Empty bar, inner highlight and rim in the web UI. |

For a shared texture use `--paper-image: url("parchment.webp");` with the exact path from the archive root. The launcher decodes the first matching image and stretches it to the screen. A literal `background-blend-mode: multiply` in `theme.css` also tints the native backdrop. Use a bitmap such as WebP or PNG for that image.

The weapon slot uses `--charge` for the purple fill and numeric text, `--charge-track` for the empty bar, `--charge-texture` for the overlay (gradient or local image), `--charge-height` and `--charge-radius`. Change the slot geometry in `hud.css` and the inventory readout in `journal.css`.

The stock inventory uses `.journal-item` for item rows. The focused row has a transparent glass layer. Set `--selection-glow` in `theme.css` to tint its rim and shadow. Themes without it fall back to `--journal-wash`. The overlay ignores pointer input.

The stock web layout derives `--journal-paper`, `--journal-stroke`, `--journal-ornament`, `--journal-wash` and `--journal-shadow` in [hud.css](../android/app/src/main/obui/common/hud.css). These and the tab shape in [journal.css](../android/app/src/main/obui/common/journal.css) are local styling details. You can replace the DOM and CSS entirely if you implement the following callbacks.

## HUD

Register functions on `window` before the page finishes loading. Android checks for **both** `updateHud` and `updateIcon` once. If either is missing, HUD observation and the journal bridge do not start. Add `renderDuoJournal` to opt into the lower-screen journal. A HUD-only pack leaves the game's journal in place.

Android polls roughly every 100 ms and sends changed snapshots. Do not assume one call per frame or a new HUD update when the journal closes. A new WebView gets a fresh connection whenever the presentation is recreated.

### `window.setDuoLanguage(language)` (optional)

Since 0.1.61 the host calls this once after the page loads, before live data arrives. Supported values are `en`, `ru`, `de`, `fr`, `es`, `it` and `pl`. Use a fallback for other values. Stock packages keep static UI captions in `language.js`. In 0.2 the launcher resolves Automatic from the game files, falling back to the device language and then English. Since 0.4.3 the Languages tab also sets the launcher language. PC text decoding uses the detected file language when available and falls back to the interface choice. Render player names and mod text as text. Older themes that omit this callback continue to work.

### `window.updateHud(state)`

- `{ ready: false }` means live player data is unavailable. Show a placeholder and hide old stats.
- `{ ready: true, values, weapon, spell, charge?, effects?, questBearings?, questThroughDoors? }` contains the full HUD snapshot. `weapon` and `spell` are display strings and can be empty. Use fallback text for unequipped slots.

In **With pause** mode, `effects` lists the player's active timed benefits. Permanent bonuses and instant effects are excluded. Each entry has a display `name`, an `icon` path (possibly empty, see [Images and maps](#images-and-maps)) and `remaining` seconds rounded up. Use the supplied game time so countdowns freeze during a pause. Optional `magnitude` gives the adjusted strength of an effect with a numeric bonus. Clear the strip when the list is empty, the field is missing or the player becomes unavailable. The bundled themes show the soonest expiry first.

The optional `charge` object holds numeric `current` and `max` points for the equipped enchanted weapon. Hide the meter if absent. A current value of zero means an empty meter. The seven values below are unchanged.

| Index in `values` | Meaning |
| --- | --- |
| 0, 1 | Health, maximum Health |
| 2, 3 | Magicka, maximum Magicka |
| 4, 5 | Fatigue, maximum Fatigue |
| 6 | Compass bearing in degrees, from 0 inclusive to 360 exclusive. A value of −1 means unavailable. |

Values are numbers and can be fractional. Round only for display. Clamp bar ratios and guard against a zero maximum.

Since 0.3 the lower HUD can also receive `questBearings`, an array of absolute headings in degrees clockwise from north. An absent or empty array clears old markers. Place each marker relative to `values[6]` with `(goal - bearing + 540) % 360 - 180`. Negative values point left. The bundled themes use edge arrows beyond ±90 degrees. In 0.4, `questThroughDoors` is an optional array in the same order as `questBearings`. A true flag means the route passes through a load door (red, `--quest-goal`). A false flag means the target is in the current location (green, `--quest-local`). If the flags are missing, use the theme's original marker color. Clear markers when the HUD is unavailable.

### `window.updateIcon(slot, source)`

Slot `0` is the weapon and `1` is the spell. A non-empty source is a `data:image/png;base64,…` URL ready for `img.src`. An empty string clears the slot. The images arrive asynchronously when paths change. Initialise both slots with fallbacks and keep existing images across unrelated HUD updates.

The stock [hud.js](../android/app/src/main/obui/common/hud.js) also calls `window.updateJournalResources?.(values)` to update the compact journal vitals and bearing. This is a helper shared by the bundled scripts. Android calls only the two HUD callbacks and the optional journal callback.

### Minimal HUD-only example

Keep the manifest and palette from the quick start. Replace `index.html` with this page and put the script below in `main.js`. No special DOM IDs are required by Android.

```html
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Ember</title>
  <link rel="stylesheet" href="theme.css">
  <script defer src="main.js"></script>
</head>
<body>
  <p id="status">Oblivion Duo</p>
  <img id="weapon" width="48" height="48" alt="Weapon" hidden>
  <img id="spell" width="48" height="48" alt="Spell" hidden>
</body>
</html>
```

```js
const statusLine = document.getElementById('status');
const icons = ['weapon', 'spell'].map(id => document.getElementById(id));

window.updateHud = state => {
  if (!state.ready) {
    statusLine.textContent = 'Oblivion Duo';
    icons.forEach(icon => { icon.hidden = true; });
    return;
  }
  const [hp, max] = state.values;
  statusLine.textContent = [
    'Health ' + Math.round(hp) + '/' + Math.round(max),
    state.weapon || 'Unarmed',
    state.spell || 'No spell selected'
  ].join(' · ');
};

window.updateIcon = (slot, source) => {
  const icon = icons[slot];
  icon.hidden = !source;
  if (source) icon.src = source;
  else icon.removeAttribute('src');
};
```

Add `body { background: var(--paper); color: var(--ink); }` to `theme.css` to use the palette in this minimal page.

## Journal

In **With pause** mode, opening a container or looting a body publishes an Inventory snapshot with `loot: true`. Its rows are the player's belongings. The optional `weight` string displays carried weight and capacity. Show only inventory categories, scrolling and inspection. Use command 2 for a category and 4 for details. Native controls on the primary display handle transfers and quantity prompts. The game ignores equip, drop, section changes and Arcane Tools requests in this view.

### `window.renderDuoJournal(state)`

Android sends a full snapshot on change. Outside a loaded game the payload is `{}`. During gameplay the journal stays active; a native pause or dialogue temporarily blocks its actions. Test `Number.isInteger(state.section)` because Character has ID `0`. Keep the last HUD state available underneath the journal. Touch input on the lower game display is enabled only while a journal section is active.

| Field | Type and meaning |
| --- | --- |
| `section`, `page` | Integer section ID starting at 0 and page number starting at 1. See the table below. |
| `live` | Optional since 0.4. True for the live journal. Keep the HUD compass visible beside the journal resources in this mode. |
| `layout` | Last input family. `0` keyboard/mouse, `1` Xbox, `2` Switch, `3` PlayStation, `4` touch. |
| `padLayout` | Optional controller glyph family, 1 for Xbox, 2 for Nintendo, 3 for PlayStation. Remains usable after touch input. |
| `bindings` | Optional current gameplay assignments when native pad actions are enabled. See the slot numbers below. |
| `generation` | Opaque integer identifying the current row targets. It changes when the page, modal or row identities change. |
| `rows` | Ordered array for the current page. It can be empty. Each element's original index identifies the row for commands. |
| `selected`, `focus`, `inspected` | Zero-based activated, navigation-focused and inspected row indices. Each can be `-1`. Focus and inspection do not activate a row. |
| `truncated` | Optional true flag when the native list safety limit is reached (4,096 rows). Suggest a narrower category. |
| `detail` | Selected item or spell tooltip text when supplied, otherwise an empty string. Separate from each row's summary. |
| `map`, `mapRevision`, `mapAspect`, `location` | World texture path, local image revision, **native coordinate rectangle** width/height ratio and location label. World DDS artwork may have a different aspect ratio or padding; render the marker plane at displayed width / native aspect, independent of cropped image height. Empty paths and revision `0` mean no image of that kind. |
| `localMapPreload`, `mapCell` | Optional cached local image revision for background preloading and current local map cell form ID. Only display `mapRevision` when the local map is selected; keep an older decoded image only while the cell matches. |
| `modal` | `0` permits journal actions. Any other value means the game has a modal open. A value of `1` indicates that a native menu or the console owns gameplay input. |
| `prompt`, `answers`, `amount` | Prompt string, array of answer labels and optional numeric quantity. Prompts can be empty. When `travel` is true, the app places the confirmation over the lower map. Other native prompts stay on the main display. Themes should not draw a second prompt. |

The keys in `bindings` are `activate`, `journal`, `readyWeapon`, `jump`, `grab`, `cast`, `block`, `attack`, `sneak`, `camera`, `wait`, `pause` and `hotkey1` through `hotkey4`. Values are logical slots after the launcher swap. Slots 0–15 correspond to A, B, X, LB, RB, Y, LT, RT, L3, R3, Back, Start, Up, Down, Left and Right in that order. Zero is a valid assignment. Keep menu confirmation and cancellation independent of these gameplay bindings. Older hosts may omit both fields.

| ID | Section | Page 1 | Page 2 | Page 3 | Page 4 | Page 5 |
| --- | --- | --- | --- | --- | --- | --- |
| 0 | Character | Profile | Attributes | Skills | Factions | Statistics |
| 1 | Inventory | All | Weapons | Apparel | Alchemy | Misc. |
| 2 | Magic | All | Target | Touch | Self | Active Effects |
| 3 | Map & Quests | Local Map | World Map | Active Quest | Current Quests | Completed |

### Optional player updates since 0.3

Define `window.updateDuoMapPlayer({ movePlayer, x, y, angle })` before the page finishes loading to opt in. In live mode the first map snapshot is complete. If only the player moves, update the existing player row at zero-based index `movePlayer`. Coordinates use the same normalized map space as the snapshot and the angle is in radians. A change to the map, generation, focus, other markers or modal sends a full snapshot. Leave this function undefined to keep receiving full snapshots.

In 0.4, local movement can arrive every 80 ms. Reuse the player pin, cache the unscaled marker layer size at layout time and translate the pin as coordinates arrive. Keep the map view and zoom during a blocked snapshot (`modal: 1`) after travel cancellation. The Android layer draws the question and controller buttons.

### Row fields

All rows have `name`, `detail` and `icon` strings. They can be empty. Game text may contain formatting tags and newlines. Use `textContent` for text from the game. Preserve the string `"0"` when substituting a dash for missing values.

| Optional fields | Meaning |
| --- | --- |
| `charge` | Optional weapon charge, same shape as the HUD. |
| `action`, `equipped`, `stolen` | Flags included when true. An actionable row can trigger gameplay immediately. Equipped and stolen describe native inventory state, not focus. |
| `kind`, `statusIcon` | Optional native item category and inventory status texture path. |
| `count`, `condition`, `armor`, `damage`, `weight`, `value` | Inventory strings. A field can be absent when it does not apply to the item. |
| `power`, `duration`, `magicka` | Magic magnitude, duration and cost as display strings. They can include units, percentages or `Varies`. |
| `tracked`, `questDate` | Since 0.2, the tracked entry in Current Quests has `tracked: true`. Quest dates also remain at the start of `detail` for older themes. Render the date only once. |
| `objective` | True for a quest destination. Keep the marker separate from location clusters and above ordinary icons. A goal cannot trigger fast travel. |
| `x`, `y`, `player` | Normalised marker position from the map's top left, in the range 0–1, and an optional true flag for the player. |
| `crop`, `tint`, `angle` | Optional texture crop origin `[left, top]` in pixels, colour `[r, g, b]` from 0 to 255 and rotation in radians. A cropped marker uses a 32 × 32 sprite. |

Selecting a history entry in Active Quest opens Current Quests. Activating a current quest delegates tracking to the game. Completed entries are read-only. Keep the original indices even if your theme filters rows.

## Commands

Register a `message` listener during page setup alongside `renderDuoJournal`. Android transfers one `MessagePort` in the `oblivion-duo-journal` event. Use that port for commands. Store the snapshot used to build each row so a delayed click cannot activate a different item at the same index.

```js
let journalPort;
window.addEventListener('message', event => {
  if (event.data !== 'oblivion-duo-journal' || event.ports.length !== 1) return;
  journalPort = event.ports[0];
  journalPort.start();
});

function sendJournal(snapshot, op, arg, event) {
  if (!journalPort || !Number.isInteger(snapshot.section) || snapshot.modal) return;
  const touch = event?.pointerType === 'touch';
  journalPort.postMessage(JSON.stringify([op, arg, snapshot.generation, touch]));
}

// A simple interactive list. Add <section id="journal" hidden></section>
// to the example page, and wrap the HUD elements in <main id="hud">.
window.renderDuoJournal = state => {
  const journal = document.getElementById('journal');
  const open = Number.isInteger(state.section);
  document.getElementById('hud').hidden = open;
  journal.hidden = !open;
  journal.replaceChildren();
  if (!open) return;
  function button(label, op, arg) {
    const node = document.createElement('button');
    node.textContent = label;
    node.disabled = Boolean(state.modal);
    node.onclick = event => sendJournal(state, op, arg, event);
    journal.append(node);
  }
  ['Character', 'Inventory', 'Magic', 'Map & Quests'].forEach((label, i) => button(label, 1, i));
  for (let page = 1; page <= 5; page++) button(String(page), 2, page);
  state.rows.forEach((row, i) => button(row.name, 3, i));
};
```

Send a JSON **string** of at most 96 characters containing exactly `[operation, argument, generation, touch]`. The first three fields are integers. The last is a boolean indicating actual touchscreen input. The WebView accepts these operations.

| Operation | Argument | Effect |
| --- | --- | --- |
| `1` | Section ID 0–3 | Open a section. |
| `2` | Page 1–5 | Switch within the current section. |
| `3` | Original zero-based row index | Select the row or map marker. If `action` is true this can equip, use, select or request travel. Send only on deliberate activation. |
| `4` | Original row index or -1 | Inspect without activating; -1 closes the detail panel. `inspected` is separate from `selected`. |
| `5` | `0` | Close the paused journal; ignored in live journal mode. |
| `8` | Currently inspected inventory row index | Request native drop; the game handles restrictions and quantity prompts. |
| `10` | `0` | Open the native Arcane Tools menu on the lower display. Only the player can trigger individual actions. |

Commands are ignored outside the journal or during a modal. Stale generations are rejected for row actions. If you sort or filter, retain the original indices. Wait for the next snapshot after changing section or page before sending another command. There is no separate acknowledgement or exposed interface for answering prompts, adjusting quantities, rotating the character or running console commands. Keyboard, controller and upper-screen gestures are handled by the app.

## Images and maps

Use these same-origin paths directly in image elements. Both return PNG data when the resource is available.

```js
function textureUrl(path) {
  return '/journal-texture/' + encodeURIComponent(path);
}

function mapUrl(state) {
  if (state.mapRevision) return '/journal-local/' + state.mapRevision;
  return state.map ? textureUrl(state.map) : '';
}
```

- **Item, spell and marker icons** use `textureUrl(row.icon)` when the path is non-empty. The loader resolves relative DDS paths from the player's Data folder and BSA archives. It accepts both slash styles and looks up loose files first. Missing or unsupported textures need an `onerror` fallback. Keep game art out of the archive.
- **World map** uses `state.map`. **Local map** uses only the current `state.mapRevision`. Drop old revisions and show an empty state when neither source exists. An image can be unavailable even while markers are present.
- **Markers** share the map's coordinate system. Apply zoom and pan to positions, keep marker sizes readable, and pass the marker's original row index to command `3`. See [journal-map.js](../android/app/src/main/obui/common/journal-map.js) for sprite cropping, tint, map bounds and gestures.

The texture route accepts relative `.dds` paths up to 320 characters. For example, `Menus/Shared/all_tabs_icons.dds` resolves under `Data/Textures/`. Bare icon paths resolve under `Data/Textures/Menus/Icons/`. Use the supplied path unchanged when available. The decoder accepts images up to 2048 × 2048 and DDS data up to 8 MiB. It handles DXT1 through DXT5 and uncompressed 16-, 24- and 32-bit RGB layouts. The local map route takes a revision number, never a file path.

## Testing

1. Open a copy of the extracted `index.html` in a browser to check layout. Use the console examples below with the bundled scripts. The Android image routes and message port exist only inside the app.
2. In the APK, select the theme and check both the launcher and in-game HUD. Test an empty equipment slot, a new icon, long names, a zero cost, an empty page and a missing map image.
3. Switch sections, select a row, cancel fast travel on the lower map, check an ordinary item prompt on the main screen and close the journal. Verify that the last HUD is visible again. Also test with the second display disabled.
4. If the theme is missing, check the root files, ID and size limits. If the page stays blank, check the two required globals and local script paths. Use `adb logcat -s ObuiPack OblivionHud DuoJournal chromium` for diagnostics.

```js
window.updateHud({ ready: false });
window.updateHud({
  ready: true, values: [68, 100, 45, 80, 90, 100, 315],
  weapon: '', spell: 'Flare'
});
window.updateIcon(0, '');
window.renderDuoJournal({
  section: 2, page: 1, layout: 0, generation: 1, selected: 0, focus: 0,
  rows: [{ name: 'Flare', detail: '', icon: '', equipped: true, action: true,
           power: '6', duration: '1 s', magicka: '14' }],
  detail: 'Fire damage', map: '', mapRevision: 0, location: '',
  modal: 0, prompt: '', answers: []
});
// Run separately to return to the HUD.
window.renderDuoJournal({});
```

For editor hints, reference [obui.d.ts](obui.d.ts) from your source with `/// <reference path="./obui.d.ts" />` if the files are adjacent. The declarations have no runtime dependency.

The implementation lives in [ObuiPack](../android/app/src/main/java/com/tj/oblivion/ObuiPack.java), [ObuiAppearance](../android/app/src/main/java/com/tj/oblivion/ObuiAppearance.java), [OblivionHud](../android/app/src/main/java/com/tj/oblivion/OblivionHud.java), [DuoJournal](../android/app/src/main/java/com/tj/oblivion/DuoJournal.java), [HudIconLoader](../android/app/src/main/java/com/tj/oblivion/HudIconLoader.java) and the [journal snapshot producer](../runtime/oblivion_journal.cpp).


### Optional Interface Collection layouts

The shared `collection.css` and `collection.js` are opt-in. The original Default Parchment and packages without `--hud-layout` keep the existing rendering. Set these literal tokens in `theme.css` to opt in:

| Token | Values |
| --- | --- |
| `--hud-layout` | `classic`, `ring`, `tablets`, `navigation`, `manuscript`, `spheres` |
| `--journal-layout` | `classic`, `tablets`, `bottom`, `chapters`, `glass` |
| `--material` | `glass`, `dark`, `plain`, `stone`, `console`, `book`, `liquid` |
| `--arcane-layout` | `grid`, `list`, `stone`, `manuscript` |

Define literal `--surface`, `--selected`, and `--focus` colours in addition to the existing palette. These also drive the native launcher and Arcane Tools. Use the bundled themes as examples. The layouts share the same engine bridge, resources, item actions, and map renderer. Navigator's rotating dial consumes the actual player heading and quest bearings; the bridge does not yet supply a full compass location pin feed. Existing files in external storage are never overwritten.
