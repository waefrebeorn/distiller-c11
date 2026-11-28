#!/usr/bin/env bash
# install-menu-c11.sh — swap the v1 Python menu for the C11 daemon.
#
# Reversible in one command (see --revert). Needs root on the device:
#   ssh distiller@<ip> 'cd ~/distiller-c11 && sudo tools/install-menu-c11.sh'
#
# Why a swap and not a side-by-side: the panel and the SAM UART are exclusive in
# practice — two processes split both the SPI refresh and the button byte stream.
set -eu

UNIT=distiller-menu-c11.service
OLD=distiller-menu.service
HERE=$(cd "$(dirname "$0")/.." && pwd)
BIN="$HERE/build/menu_daemon"

if [ "${1:-}" = "--revert" ]; then
    systemctl disable --now "$UNIT" || true
    systemctl enable --now "$OLD"
    echo "reverted to $OLD"
    systemctl is-active "$OLD"
    exit 0
fi

[ -x "$BIN" ] || { echo "missing $BIN — build it first:"; \
    echo "  cd $HERE && gcc -std=c11 -O2 -Wall -Wextra -Isrc -o build/menu_daemon tools/menu_daemon.c tools/menu_state.c tools/menu_http.c tools/menu_buttons.c src/ui/gui/gui_core.c src/ui/gui/gui_render.c src/ui/gui/gui_pi.c src/compose/compose_core.c src/compose/compose_text.c src/compose/compose_draw.c src/dither/dither.c src/pack/pack.c src/image/image.c src/eink/eink.c src/eink/eink_pi.c src/hw/sam/sam.c src/hw/einkdrv/einkdrv_core.c src/hw/einkdrv/einkdrv_waveform.c src/hw/einkdrv/einkdrv_init.c src/hw/einkdrv/einkdrv_display.c src/hw/einkdrv/einkdrv_pi_api.c src/hw/einkdrv/einkdrv_pi_gpio.c -lpthread"; exit 1; }

install -m 0644 "$HERE/tools/$UNIT" "/etc/systemd/system/$UNIT"
systemctl daemon-reload
systemctl disable --now "$OLD"
systemctl enable --now "$UNIT"
sleep 2
echo "--- $UNIT"
systemctl is-active "$UNIT"
curl -s -m 3 http://127.0.0.1:8001/status || echo "(status endpoint not up yet)"
echo
echo "revert with: sudo $0 --revert"
