#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
zmk=${ZMK_APP:-../zmk/app}
test -f "$zmk/include/dt-bindings/zmk/keys.h" || { echo 'Set ZMK_APP to the ZMK app directory'; exit 1; }
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Stub the OS surface only. Use actual keycodes, actual module and its entire dictionary.
for h in zephyr/device.h zephyr/kernel.h zephyr/settings/settings.h drivers/behavior.h \
         zephyr/logging/log.h zmk/event_manager.h zmk/events/keycode_state_changed.h \
         zmk/behavior.h zmk/behavior_queue.h zmk/hid.h; do
    mkdir -p "$tmp/$(dirname "$h")"
    touch "$tmp/$h"
done
for opts in '1 1 255 0' '1 0 255 0' '0 0 221 0' '0 0 0 0' '1 1 255 1'; do
    set -- $opts
    "${CC:-cc}" -std=gnu11 -Wall -Werror -Wno-unused-function -Wno-unused-const-variable \
        -Igenerated -I"$tmp" -Iinclude -I"$zmk/include" -DCONFIG_NAGINATA_ROMAJI_SYMBOLS=$4 -DCONFIG_NAGINATA_PAIR_BRACKETS=$1 \
        -DCONFIG_NAGINATA_CONFIRM_PAIRS=$2 -DCONFIG_NAGINATA_UNIVERSAL_MODS=$3 \
        tests/standalone.c -o "$tmp/check"
    "$tmp/check"
done
