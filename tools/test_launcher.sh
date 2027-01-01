#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
sdk="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-$HOME/Library/Android/sdk}}"
jar="$sdk/platforms/android-34/android.jar"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
if [ -n "${JAVA_HOME:-}" ]; then PATH="$JAVA_HOME/bin:$PATH"; fi
src=android/app/src/main/java/com/tj/oblivion
javac -cp "$jar" -d "$work" "$src/GameFiles.java" "$src/LauncherSettings.java" "$src/GraphicsPreset.java" "$src/BackHold.java" "$src/FrameRate.java" \
    "$src/OblivionPlugins.java" "$src/ObuiFolders.java" "$src/PluginSelection.java" "$src/PluginDraft.java" "$src/CheatCatalog.java" \
    "$src/GameText.java" "$src/GameLanguage.java" "$src/OblivionSaves.java" tools/TestLauncher.java tools/TestPlugins.java
java -ea -cp "$work:$jar" com.tj.oblivion.TestLauncher "$work"
java -ea -cp "$work:$jar" com.tj.oblivion.TestPlugins "$work" "$@"
