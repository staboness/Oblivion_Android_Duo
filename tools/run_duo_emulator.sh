#!/bin/sh
set -eu

if [ "$#" -lt 1 ]; then
    printf 'Usage: %s <existing AVD name> [--tablet] [emulator options...]\n' "$0" >&2
    exit 2
fi

avd_name=$1
shift
sdk_dir=${ANDROID_HOME:-${ANDROID_SDK_ROOT:-"$HOME/Library/Android/sdk"}}
emulator="$sdk_dir/emulator/emulator"
pointer=VirtioMouse
disabled_pointer=VirtioTablet
if [ "${1:-}" = "--tablet" ]; then
    pointer=VirtioTablet
    disabled_pointer=VirtioMouse
    shift
fi

# Start with the requested geometry even if this AVD last saved a single-screen snapshot.
# The tablet sends absolute coordinates so the host can move its cursor freely.
exec "$emulator" -avd "$avd_name" -no-snapshot \
    -skin 1920x1080 -multidisplay 1,1280,960,356,0 \
    -feature "$pointer" -feature "-$disabled_pointer" "$@"
