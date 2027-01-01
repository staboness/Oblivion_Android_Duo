#!/bin/sh
# Use an explicitly selected debug device. No game process, app data or driver execution.
set -eu
cd "$(dirname "$0")/.."
sdk="${ANDROID_HOME:-$HOME/Library/Android/sdk}"
jar="$sdk/platforms/android-34/android.jar"
work=$(mktemp -d)
device="${1:?Usage: sh tools/test_drivers.sh adb-serial}"
adbdev() { "$sdk/platform-tools/adb" -s "$device" "$@"; }
stage=$(adbdev shell 'mktemp -d /data/local/tmp/duo-drivers-XXXXXXXX' | tr -d '\r')
case "$stage" in /data/local/tmp/duo-drivers-????????) ;; *) exit 2 ;; esac
trap 'rm -rf "$work"; adbdev shell rm -rf "$stage"' EXIT
javac --release 11 -cp "$jar" -d "$work" android/app/src/main/java/com/tj/oblivion/DriverArchive.java tools/TestDriverArchive.java
"$sdk/build-tools/${BUILD_TOOLS:-36.0.0}/d8" --min-api 28 --lib "$jar" --output "$work" "$work"/com/tj/oblivion/*.class
adbdev push "$work/classes.dex" "$stage/check.dex" >/dev/null
adbdev shell "chmod 400 $stage/check.dex && CLASSPATH=$stage/check.dex app_process /system/bin com.tj.oblivion.TestDriverArchive $stage"
