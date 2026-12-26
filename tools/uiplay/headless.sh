#!/bin/sh
# Runs a shell script inside an off-screen sway session: headless.sh WIDTHxHEIGHT SCRIPT [scale]
# Nothing appears on the real desktop: the session has no access to its display, message bus (and so its
# file dialogs) or sound server.
set -eu
dir=$(mktemp -d "${TMPDIR:-/tmp}/ullage-ui.XXXXXX"); trap "rm -rf \"$dir\"" EXIT
script=$(realpath "$2")
cat > "$dir/config" <<C
output HEADLESS-1 resolution $1 scale ${3:-1}
default_border none
focus_follows_mouse no
exec sh -c 'sh "$script"; swaymsg exit'
C
env -u WAYLAND_DISPLAY -u DISPLAY -u SWAYSOCK ULLAGE_TEST_SESSION=1 GTK_A11Y=none GDK_DEBUG=no-portals \
  DBUS_SESSION_BUS_ADDRESS=unix:path=/nonexistent \
  PIPEWIRE_REMOTE=ullage-test-none PULSE_SERVER=unix:/nonexistent \
  WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 timeout -k 3 "${LIMIT:-90}" sway -c "$dir/config" > "$dir/log" 2>&1 || { tail -5 "$dir/log"; exit 1; }
