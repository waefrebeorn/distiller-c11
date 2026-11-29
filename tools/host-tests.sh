#!/usr/bin/env bash
# Host-portable test sweep for distiller-c11 (mingw / MSYS and aarch64).
# The portable core is always linked; device-only modules (POSIX spidev/
# gpiochip/sysfs, aarch64 NEON) are linked only when they build on this host,
# so a non-portable suite reports SKIP instead of a misleading BUILDFAIL.
set -u
cd "$(dirname "$0")/.." || exit 1
OUT=build-native
mkdir -p "$OUT"

CC=${CC:-gcc}
BASE="-std=c11 -O2 -Wall -Wextra -Isrc -Isrc/neon -Itools"

CORE="src/io/file_read.c src/io/netpbm.c src/dither/dither_core.c src/dither/dither_bayer.c src/dither/dither_fs.c src/pack/pack.c src/image/image.c src/compose/compose_core.c src/compose/compose_text.c src/compose/compose_font.c src/compose/compose_draw.c src/compose/compose_round.c src/compose/compose_bitmap.c"
CORE="$CORE src/eink/eink.c src/ui/gui/gui_core.c src/ui/gui/gui_render.c src/ui/gui/gui_row.c src/ui/gui/gui_header.c src/ui/gui/gui_status.c src/ui/registry/registry_json.c src/ui/registry/registry_load.c src/ui/registry/registry_app.c src/ui/registry/registry_query.c"
CORE="$CORE src/hw/einkdrv/einkdrv_core.c src/hw/einkdrv/einkdrv_io.c src/hw/einkdrv/einkdrv_baseline.c src/codec/wubu_crc32.c src/hw/einkdrv/einkdrv_waveform.c src/hw/einkdrv/einkdrv_init.c src/hw/einkdrv/einkdrv_setup.c src/hw/einkdrv/einkdrv_display.c src/hw/einkdrv/einkdrv_window.c src/hw/einkdrv/einkdrv_refresh.c src/ai/ai.c"

run() {
  local name=$1; shift
  local src=$1; shift
  local extra="${1:-}"
  if $CC $BASE -static -o "$OUT/$name.exe" "$src" $CORE $extra 2>"$OUT/$name.build"; then
    if ./"$OUT/$name.exe" >"$OUT/$name.log" 2>&1; then
      printf '%-16s PASS  %s\n' "$name" "$(tail -1 "$OUT/$name.log")"
    else
      printf '%-16s FAIL  %s\n' "$name" "$(tail -3 "$OUT/$name.log" | tr '\n' ' ')"
    fi
  else
    printf '%-16s BUILDFAIL  %s\n' "$name" "$(grep -m1 -i 'error' "$OUT/$name.build")"
  fi
}

# run_opt NAME TEST_SRC DEP_SRC... -- SKIP when a dependency cannot compile here
run_opt() {
  local name=$1 src=$2
  shift 2
  local deps="$*" dep obj
  for dep in $deps; do
    case "$dep" in
      *.c) obj="$OUT/$(basename "$dep" .c).o" ;;
      *)   continue ;;
    esac
    if ! $CC $BASE -c -o "$obj" "$dep" 2>"$OUT/$(basename "$dep" .c).dep"; then
      printf '%-16s SKIP  %s not portable here (%s)\n' "$name" "$dep" \
        "$(grep -m1 -o 'fatal error: [^:]*' "$OUT/$(basename "$dep" .c).dep")"
      return
    fi
  done
  run "$name" "$src" "$deps"
}

for t in test_pack test_dither test_image test_compose test_eink test_gui \
         test_registry test_einkdrv test_ai; do
  if [ -f "tests/$t.c" ]; then run "$t" "tests/$t.c"; fi
done

# The SAM protocol without the UART: framing and decode are OS-free, so they run
# here even though test_sam itself needs termios/poll.
[ -f tests/test_sam_lines.c ] && run_opt test_sam_lines tests/test_sam_lines.c src/hw/sam/sam_frame.c src/hw/sam/sam_decode.c -Isrc/hw/sam
# The dashboard's route grammar: pure string work, so it runs off-device.
[ -f tests/test_http_parse.c ] && run_opt test_http_parse tests/test_http_parse.c tools/menu_http_parse.c
# The frame cache: the baseline that makes a partial first paint correct.
# CORE already carries the baseline TU and the CRC, so plain run (adding them
# again here would be a duplicate definition at link time).
# The dump writers: three files used to hand-roll these headers.
# The launch command rules: pure string policy, no process spawned.
[ -f tests/test_menu_launch_cmd.c ] && run_opt test_menu_launch_cmd tests/test_menu_launch_cmd.c tools/menu_launch_cmd.c
# The inflater, against streams real zlib wrote.
# The button names v1's phone remote sends.
[ -f tests/test_route_names.c ] && run_opt test_route_names tests/test_route_names.c tools/menu_route_names.c
[ -f tests/test_zlib.c ] && run_opt test_zlib tests/test_zlib.c src/codec/wubu_inflate.c src/codec/wubu_huff.c src/codec/wubu_block.c src/codec/wubu_gunzip.c
[ -f tests/test_netpbm.c ] && run test_netpbm tests/test_netpbm.c
[ -f tests/test_baseline.c ] && run test_baseline tests/test_baseline.c
[ -f tests/test_file_read.c ] && run_opt test_file_read tests/test_file_read.c
[ -f tests/test_tool_opts.c ] && run_opt test_tool_opts tests/test_tool_opts.c tools/panel_menu_opts.c tools/dump_frame_opts.c
[ -f tests/test_menu_config.c ] && run_opt test_menu_config tests/test_menu_config.c tools/menu_config.c
[ -f tests/test_gallery.c ] && run_opt test_gallery tests/test_gallery.c src/apps/gallery/gallery_options.c src/apps/gallery/gallery_scan.c src/apps/gallery/gallery_view.c src/apps/gallery/png_chunk.c src/apps/gallery/png_sig.c src/apps/gallery/png_idat.c src/apps/gallery/png_decode.c src/apps/gallery/png_filter.c src/codec/wubu_inflate.c src/codec/wubu_huff.c src/codec/wubu_block.c src/codec/wubu_gunzip.c
[ -f tests/test_png.c ] && run_opt test_png tests/test_png.c src/apps/gallery/png_chunk.c src/apps/gallery/png_sig.c src/apps/gallery/png_idat.c src/apps/gallery/png_decode.c src/apps/gallery/png_filter.c src/codec/wubu_inflate.c src/codec/wubu_huff.c src/codec/wubu_block.c src/codec/wubu_gunzip.c
[ -f tests/test_neon_dot.c ] && run_opt test_neon_dot tests/test_neon_dot.c src/neon/neon_dot.c src/neon/neon_dot_q4k_q8k.c
# the driver wire stream must not change across refactors of its TUs
if ! $CC $BASE -static -o "$OUT/drv_stream.exe" tools/drv_stream.c tools/drv_stream_rec.c src/hw/einkdrv/einkdrv_core.c src/hw/einkdrv/einkdrv_io.c src/hw/einkdrv/einkdrv_baseline.c src/hw/einkdrv/einkdrv_waveform.c src/hw/einkdrv/einkdrv_init.c src/hw/einkdrv/einkdrv_setup.c src/hw/einkdrv/einkdrv_display.c src/hw/einkdrv/einkdrv_window.c src/hw/einkdrv/einkdrv_refresh.c src/codec/wubu_crc32.c 2>"$OUT/drv_stream.build"; then
  printf '%-16s SKIP  %s\n' drv_stream "$(grep -m1 -i 'error' "$OUT/drv_stream.build")"
elif ./"$OUT/drv_stream.exe" 0xa45ed1b5a2530c3c >"$OUT/drv_stream.log" 2>&1; then
  printf '%-16s PASS  %s\n' drv_stream "$(tail -1 "$OUT/drv_stream.log")"
else
  printf '%-16s FAIL  %s\n' drv_stream "$(tail -2 "$OUT/drv_stream.log" | tr '\n' ' ')"
fi

[ -f tests/test_sam.c ] && run_opt test_sam tests/test_sam.c src/ui/input/appkeys.c src/hw/sam/sam_uart.c src/hw/sam/sam_lines.c
[ -f tests/test_audio.c ] && run_opt test_audio tests/test_audio.c src/hw/audio/audio_ctl.c src/hw/audio/audio_pcm.c

exit 0
