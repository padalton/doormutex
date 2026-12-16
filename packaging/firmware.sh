#!/bin/sh
# Builds the light's firmware for every board and puts the images into
# build/ (gitignored); run by GoReleaser after prepare.py, and by CI.
#
#     packaging/firmware.sh VERSION
#
# Per board (devkit, pcb-v1):
#   doormutex-firmware-BOARD.bin          the app alone – what `ota` downloads
#   doormutex-firmware-BOARD-merged.bin   bootloader, partition table and app
#                                         in one image for offset 0 – for
#                                         esptool on a new board. It covers
#                                         the settings (NVS) with blank flash
#   doormutex-firmware-BOARD-boot.bin     bootloader and partition table, for
#                                         offset 0 – ends before the settings
# and for all boards:
#   doormutex-firmware-otadata.bin        blank OTA data for offset 0xf000:
#                                         "start the app in the first slot"
#
# The web flasher writes boot, otadata and the app (at 0x20000) as three
# parts, so a light keeps its settings unless the user asks to erase it.
#
# ESP-IDF runs in Docker, the image CI uses; the build works on a copy of
# firmware/, so nothing is left behind in the repository.
set -eu

version="${1:?usage: firmware.sh VERSION}"
version="${version#v}"
root=$(cd "$(dirname "$0")/.." && pwd)
image="espressif/idf:v5.5.6"
mkdir -p "$root/build"

docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -e IDF_COMPONENT_MANAGER=0 -e VERSION="$version" \
    -v "$root/firmware:/src:ro" -v "$root/build:/out" "$image" bash -euc '
. "$IDF_PATH/export.sh" > /dev/null
mkdir /tmp/fw
cd /src
tar -c --exclude=./build --exclude="./build-*" --exclude=./sdkconfig --exclude=./sdkconfig.old . | tar -x -C /tmp/fw
cd /tmp/fw

idf.py -D PROJECT_VER="$VERSION" set-target esp32c6 build
idf.py merge-bin -o doormutex-firmware-devkit-merged.bin

idf.py -B build-pcb -D SDKCONFIG=build-pcb/sdkconfig \
    -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.defaults.pcb" -D PROJECT_VER="$VERSION" set-target esp32c6 build
idf.py -B build-pcb merge-bin -o doormutex-firmware-pcb-v1-merged.bin
# The board file really applied: the fuel gauge of the PCB, not the breadboard one.
grep -q "^CONFIG_DM_GAUGE_MAX17055=y" build-pcb/sdkconfig

# The three parts rely on this layout; the flasher page on doormutex.org
# has the same offsets (params.firmware in its config). Change both.
grep -Eq "^nvs, +data, +nvs, +0x9000," partitions.csv
grep -Eq "^otadata, +data, +ota, +0xf000, +0x2000" partitions.csv
grep -Eq "^ota_0, +app, +ota_0, +0x20000," partitions.csv
cmp build/ota_data_initial.bin build-pcb/ota_data_initial.bin
[ "$(stat -c %s build/ota_data_initial.bin)" = 8192 ]

cp build/doormutex-devkit.bin /out/doormutex-firmware-devkit.bin
cp build/doormutex-firmware-devkit-merged.bin /out/
cp build-pcb/doormutex-pcb-v1.bin /out/doormutex-firmware-pcb-v1.bin
cp build-pcb/doormutex-firmware-pcb-v1-merged.bin /out/
# Bootloader and partition table: the merged image up to where NVS begins.
head -c $((0x9000)) build/doormutex-firmware-devkit-merged.bin > /out/doormutex-firmware-devkit-boot.bin
head -c $((0x9000)) build-pcb/doormutex-firmware-pcb-v1-merged.bin > /out/doormutex-firmware-pcb-v1-boot.bin
cp build/ota_data_initial.bin /out/doormutex-firmware-otadata.bin
# ... and the app in the merged image is the app next to it.
for b in devkit pcb-v1; do
    tail -c +$((0x20000 + 1)) /out/doormutex-firmware-$b-merged.bin | cmp - /out/doormutex-firmware-$b.bin
done
'
ls -l "$root"/build/doormutex-firmware-*.bin
