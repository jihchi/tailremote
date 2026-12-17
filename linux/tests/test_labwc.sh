#!/bin/sh
# Run inside an isolated Linux container with labwc and no GPU.
set -eu
XDG_RUNTIME_DIR=$(mktemp -d)
export XDG_RUNTIME_DIR XDG_CURRENT_DESKTOP=labwc
export WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_HEADLESS_OUTPUTS=1
unset HYPRLAND_INSTANCE_SIGNATURE
unset WAYLAND_DISPLAY
labwc -C "$XDG_RUNTIME_DIR" &
pid=$!
trap 'kill "$pid" 2>/dev/null || :; wait "$pid" || :; rm -rf "$XDG_RUNTIME_DIR"' EXIT
export WAYLAND_DISPLAY=wayland-0
for i in $(seq 1 100); do
    [ ! -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ] || break
    sleep .05
done
[ -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ]
"$1"
