#!/bin/sh
# build-camfeed.sh — the Media Foundation capture tool (Windows only).
#
# MinGW needs the MF GUID library as well as the platform ones: without -lmfuuid
# every MF_MT_* / IID_* symbol is undefined, which reads like a broken build.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build-native
gcc -std=c11 -O2 -Isrc -Itools -o build-native/camfeed.exe \
    tools/camfeed.c tools/camfeed_capture.c tools/camfeed_view.c \
    tools/camfeed_pix.c tools/camfeed_device.c tools/camfeed_info.c tools/camfeed_select.c \
    tools/camfeed_format.c \
    -lmfuuid -lmfplat -lmfreadwrite -lmf -lole32 -luuid -lgdi32 -luser32
echo "built: build-native/camfeed.exe"
