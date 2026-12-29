#!/bin/sh
# SPDX-License-Identifier: MIT
# Roda um teste isolado: isolated.sh <dbus-run-session> <programa>
set -e
root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT
mkdir -p "$root/home" "$root/run" "$root/system"
chmod 700 "$root/run"
export HOME="$root/home" XDG_RUNTIME_DIR="$root/run"
export XDG_CONFIG_HOME="$HOME/.config" XDG_DATA_HOME="$HOME/.local/share" XDG_CACHE_HOME="$HOME/.cache"
export XDG_CONFIG_DIRS="$root/system/xdg" XDG_DATA_DIRS="$root/system/share:/usr/share"
export TEST_SYSTEM_DATA="$root/system/share"
export QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software LC_ALL=C.UTF-8 XDG_CURRENT_DESKTOP=KDE
if [ "$1" = local ]; then
    export DBUS_SESSION_BUS_ADDRESS="unix:path=$root/no-session-bus" DBUS_SYSTEM_BUS_ADDRESS="unix:path=$root/no-system-bus"
    shift
    "$@"
    exit $?
fi
# shellcheck disable=SC2016
"$1" -- sh -c 'DBUS_SYSTEM_BUS_ADDRESS="$DBUS_SESSION_BUS_ADDRESS" exec "$0"' "$2"
