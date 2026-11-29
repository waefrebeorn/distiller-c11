cmake_minimum_required(VERSION 3.16)
project(distiller_c11 C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(-Wall -Wextra)

# --- library: all modules as one static lib (each module still
#     self-contained; this is just the link unit) ---
add_library(distiller_c11 STATIC
  src/io/file_read.c src/io/netpbm.c src/dither/dither_core.c src/dither/dither_bayer.c src/dither/dither_fs.c
  src/pack/pack.c
  src/image/image.c src/apps/gallery/png_chunk.c src/apps/gallery/png_sig.c src/apps/gallery/png_idat.c src/apps/gallery/png_decode.c src/apps/gallery/png_filter.c src/codec/wubu_inflate.c src/codec/wubu_huff.c src/codec/wubu_block.c src/codec/wubu_gunzip.c src/codec/wubu_crc32.c
  src/compose/compose_core.c
  src/compose/compose_text.c
  src/compose/compose_font.c
  src/compose/compose_draw.c src/compose/compose_round.c src/compose/compose_bitmap.c
  src/eink/eink.c
  src/ui/input/appkeys.c src/hw/sam/sam_uart.c src/hw/sam/sam_lines.c
  src/hw/einkdrv/einkdrv_core.c src/hw/einkdrv/einkdrv_io.c src/hw/einkdrv/einkdrv_baseline.c
  src/hw/einkdrv/einkdrv_waveform.c
  src/hw/einkdrv/einkdrv_init.c src/hw/einkdrv/einkdrv_setup.c
  src/hw/einkdrv/einkdrv_display.c
  src/hw/einkdrv/einkdrv_window.c
  src/hw/einkdrv/einkdrv_refresh.c
  src/hw/einkdrv/einkdrv_pi_api.c
  src/hw/einkdrv/einkdrv_pi_gpio.c
  src/eink/eink_pi.c
  src/hw/audio/audio_ctl.c src/hw/audio/audio_pcm.c
  src/ui/registry/registry_json.c
  src/ui/registry/registry_load.c src/ui/registry/registry_app.c
  src/ui/registry/registry_query.c
  src/ui/gui/gui_core.c
  src/ui/gui/gui_render.c src/ui/gui/gui_row.c src/ui/gui/gui_header.c src/ui/gui/gui_status.c
  src/ui/gui/gui_pi.c
  src/ai/ai.c
)
target_include_directories(distiller_c11 PUBLIC src)

# --- shared lib for the running app (ctypes binding) ---
add_library(eink_c11 SHARED src/hw/einkdrv/einkdrv_pi_api.c src/hw/einkdrv/einkdrv_pi_gpio.c src/eink/eink_pi.c
  src/compose/compose_core.c src/compose/compose_text.c src/compose/compose_draw.c src/compose/compose_round.c src/compose/compose_bitmap.c src/ui/gui/gui_core.c src/ui/gui/gui_render.c src/ui/gui/gui_row.c src/ui/gui/gui_header.c src/ui/gui/gui_pi.c src/hw/einkdrv/einkdrv_core.c src/hw/einkdrv/einkdrv_waveform.c
  src/hw/einkdrv/einkdrv_init.c src/hw/einkdrv/einkdrv_setup.c src/hw/einkdrv/einkdrv_display.c src/hw/einkdrv/einkdrv_window.c src/hw/einkdrv/einkdrv_refresh.c src/eink/eink.c
  src/dither/dither_core.c src/dither/dither_bayer.c src/dither/dither_fs.c src/pack/pack.c src/image/image.c)
target_include_directories(eink_c11 PUBLIC src)
set_target_properties(eink_c11 PROPERTIES OUTPUT_NAME eink_c11)

# --- tests ---
enable_testing()
add_executable(test_dither tests/test_dither.c)
target_link_libraries(test_dither distiller_c11)
add_test(NAME dither COMMAND test_dither)

add_executable(test_pack tests/test_pack.c)
target_link_libraries(test_pack distiller_c11)
add_test(NAME pack COMMAND test_pack)

add_executable(test_image tests/test_image.c)
target_link_libraries(test_image distiller_c11)
add_test(NAME image COMMAND test_image)

add_executable(test_eink tests/test_eink.c)
target_link_libraries(test_eink distiller_c11)
add_test(NAME eink COMMAND test_eink)

add_executable(test_compose tests/test_compose.c)
target_link_libraries(test_compose distiller_c11)
add_test(NAME compose COMMAND test_compose)

# --- hw module tests (need pthread for sam) ---
add_executable(test_sam tests/test_sam.c)
target_link_libraries(test_sam distiller_c11 pthread)
add_test(NAME sam COMMAND test_sam)

add_executable(test_einkdrv tests/test_einkdrv.c)
target_link_libraries(test_einkdrv distiller_c11)
add_test(NAME einkdrv COMMAND test_einkdrv)

add_executable(test_audio tests/test_audio.c)
target_link_libraries(test_audio distiller_c11)
add_test(NAME audio COMMAND test_audio)

add_executable(test_registry tests/test_registry.c)
target_link_libraries(test_registry distiller_c11)
add_test(NAME registry COMMAND test_registry)

add_executable(test_ai tests/test_ai.c)
target_link_libraries(test_ai distiller_c11)
add_test(NAME ai COMMAND test_ai)

add_executable(test_gui tests/test_gui.c)
target_link_libraries(test_gui distiller_c11)
add_test(NAME gui COMMAND test_gui)

# --- tools ---
add_executable(bench_eink tools/bench_eink.c)
target_link_libraries(bench_eink distiller_c11)

add_executable(bench_both tools/bench_both.c)
target_link_libraries(bench_both distiller_c11)
