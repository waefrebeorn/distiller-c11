#!/bin/sh
# build-device.sh — the device build, in one place.
#
# Every hand-typed gcc line on the CM4 was a copy of this list, and a split file
# means editing all of them. One source list, two targets.
set -eu
cd "$(dirname "$0")/.."
OUT=${1:-build}
mkdir -p "$OUT"

# The driver is one unit: ten TUs that only make sense together, and every target
# that touches the panel needs all of them. Listing them per target is how
# einkdrv_io.c ended up missing from two of the three build lines.
DRV="src/hw/einkdrv/einkdrv_core.c src/hw/einkdrv/einkdrv_io.c src/hw/einkdrv/einkdrv_baseline.c
     src/hw/einkdrv/einkdrv_waveform.c src/hw/einkdrv/einkdrv_init.c
     src/hw/einkdrv/einkdrv_setup.c src/hw/einkdrv/einkdrv_display.c
     src/hw/einkdrv/einkdrv_window.c src/hw/einkdrv/einkdrv_refresh.c
     src/hw/einkdrv/einkdrv_pi_api.c src/hw/einkdrv/einkdrv_pi_gpio.c
     src/codec/wubu_crc32.c"
CORE="src/ui/gui/gui_core.c src/ui/gui/gui_render.c src/ui/gui/gui_row.c src/ui/gui/gui_header.c src/ui/gui/gui_status.c src/ui/gui/gui_pi.c
      src/compose/compose_core.c src/compose/compose_text.c src/compose/compose_font.c src/compose/compose_draw.c src/compose/compose_round.c src/compose/compose_bitmap.c
      src/io/file_read.c src/io/netpbm.c src/dither/dither_core.c src/dither/dither_bayer.c src/dither/dither_fs.c src/pack/pack.c src/image/image.c src/apps/gallery/png_chunk.c src/apps/gallery/png_sig.c src/apps/gallery/png_idat.c src/apps/gallery/png_decode.c src/apps/gallery/png_filter.c src/codec/wubu_inflate.c src/codec/wubu_huff.c src/codec/wubu_block.c src/codec/wubu_gunzip.c
      src/eink/eink.c src/eink/eink_pi.c
      src/ui/registry/registry_load.c src/ui/registry/registry_app.c src/ui/registry/registry_json.c src/ui/registry/registry_query.c
      $DRV
      src/ui/input/appkeys.c src/hw/sam/sam_uart.c src/hw/sam/sam_frame.c src/hw/sam/sam_decode.c src/hw/sam/sam_lines.c"

. tools/flags.sh   # CFLAGS/INC/WARN: shared with check-tu.sh so the
                   # self-containment check uses the build's own flags

gcc $CFLAGS -o "$OUT/menu_daemon" tools/menu_daemon.c tools/menu_config.c tools/menu_state.c tools/menu_vitals.c tools/menu_render.c tools/menu_paint.c tools/menu_quality.c tools/menu_repaint.c tools/menu_state_launch.c tools/menu_http_parse.c \
    tools/menu_http.c tools/menu_http_conn.c tools/menu_http_page.c tools/menu_buttons.c tools/menu_launch.c tools/menu_launch_cmd.c tools/menu_launch_task.c tools/menu_launch_query.c tools/menu_routes.c tools/menu_route_names.c $CORE -lpthread
gcc $CFLAGS -o "$OUT/badapple" tools/badapple.c tools/badapple_frames.c $CORE -lpthread
gcc $CFLAGS -o "$OUT/panel_menu" tools/panel_menu.c tools/panel_menu_opts.c tools/panel_bench.c $CORE -lpthread
gcc $CFLAGS -shared -fPIC -o "$OUT/libeink_c11.so" tools/menu_state.c tools/menu_vitals.c tools/menu_render.c tools/menu_paint.c tools/menu_quality.c tools/menu_repaint.c tools/menu_state_launch.c $CORE -lpthread

gcc $CFLAGS -o "$OUT/gallery" \
    src/apps/gallery/gallery_main.c \
    src/apps/gallery/gallery_session.c src/apps/gallery/gallery_present.c src/apps/gallery/gallery_browse.c src/apps/gallery/gallery_paint.c \
    src/apps/gallery/gallery_options.c \
    src/apps/gallery/gallery_view.c \
    src/apps/gallery/gallery_scan.c \
    src/eink/eink.c \
    src/apps/gallery/png_chunk.c src/apps/gallery/png_sig.c src/apps/gallery/png_idat.c src/apps/gallery/png_decode.c \
    src/apps/gallery/png_filter.c \
    src/codec/wubu_inflate.c src/codec/wubu_huff.c src/codec/wubu_block.c src/codec/wubu_gunzip.c \
    src/image/image.c \
    src/io/file_read.c src/io/netpbm.c src/dither/dither_core.c src/dither/dither_bayer.c src/dither/dither_fs.c \
    src/pack/pack.c \
    src/ui/input/appkeys.c src/hw/sam/sam_uart.c src/hw/sam/sam_frame.c src/hw/sam/sam_decode.c src/hw/sam/sam_lines.c \
    $DRV \
    -lpthread

# Diagnostics. They are small, they get used whenever the panel or a registry misbehaves,
# and they were being compiled by hand — which is how a tool rots without anyone noticing.
gcc $CFLAGS -o "$OUT/dump_frame" tools/dump_frame.c tools/dump_frame_opts.c     src/io/netpbm.c src/pack/pack.c src/dither/dither_core.c src/dither/dither_bayer.c src/dither/dither_fs.c src/eink/eink.c src/image/image.c src/ui/gui/gui_core.c src/ui/gui/gui_render.c     src/ui/gui/gui_row.c src/ui/gui/gui_header.c src/ui/gui/gui_status.c     src/compose/compose_core.c src/compose/compose_text.c src/compose/compose_font.c     src/compose/compose_draw.c src/compose/compose_round.c src/compose/compose_bitmap.c
gcc $CFLAGS -o "$OUT/png_info" tools/png_info.c     src/apps/gallery/png_chunk.c src/apps/gallery/png_sig.c src/apps/gallery/png_idat.c src/apps/gallery/png_decode.c     src/apps/gallery/png_filter.c src/codec/wubu_inflate.c src/codec/wubu_huff.c src/codec/wubu_block.c src/codec/wubu_gunzip.c src/codec/wubu_crc32.c     src/io/file_read.c src/io/netpbm.c src/image/image.c
gcc $CFLAGS -o "$OUT/reg_dump" tools/reg_dump.c     src/ui/registry/registry_load.c src/ui/registry/registry_app.c     src/ui/registry/registry_json.c src/ui/registry/registry_query.c     src/io/file_read.c src/io/netpbm.c
gcc $CFLAGS -o "$OUT/gui_oracle" tools/gui_oracle.c     src/eink/eink.c src/image/image.c src/dither/dither_core.c src/dither/dither_bayer.c src/dither/dither_fs.c src/pack/pack.c     src/compose/compose_core.c src/compose/compose_text.c src/compose/compose_font.c     src/compose/compose_draw.c src/compose/compose_round.c src/compose/compose_bitmap.c     src/ui/gui/gui_core.c src/ui/gui/gui_render.c src/ui/gui/gui_row.c     src/ui/gui/gui_header.c src/ui/gui/gui_status.c
gcc $CFLAGS -o "$OUT/i2c_probe" tools/i2c_probe.c

# Asset generator: regenerates src/ui/gui/icons.h from assets/icons/*.png. Built with
# the rest so it cannot rot (an unbuilt tool is an orphan, and a stale header is worse).
gcc $CFLAGS -o "$OUT/gen_icons" tools/gen_icons.c tools/icon_raster.c     src/apps/gallery/png_decode.c src/apps/gallery/png_chunk.c src/apps/gallery/png_sig.c     src/apps/gallery/png_idat.c src/apps/gallery/png_filter.c src/image/image.c     src/codec/wubu_inflate.c src/codec/wubu_huff.c src/codec/wubu_block.c     src/codec/wubu_gunzip.c src/codec/wubu_crc32.c
echo "built: $OUT/menu_daemon $OUT/panel_menu $OUT/libeink_c11.so $OUT/gallery $OUT/badapple"
# Asset generator: regenerates src/ui/gui/icons.h from assets/icons/*.png. Built with
# the rest so it cannot rot (an unbuilt tool is an orphan, and a stale header is worse).
gcc $CFLAGS -o "$OUT/gen_icons" tools/gen_icons.c tools/icon_raster.c     src/apps/gallery/png_decode.c src/apps/gallery/png_chunk.c src/apps/gallery/png_sig.c     src/apps/gallery/png_idat.c src/apps/gallery/png_filter.c src/image/image.c     src/codec/wubu_inflate.c src/codec/wubu_huff.c src/codec/wubu_block.c     src/codec/wubu_gunzip.c src/codec/wubu_crc32.c
echo "built: $OUT/dump_frame $OUT/png_info $OUT/reg_dump $OUT/i2c_probe $OUT/gui_oracle"
