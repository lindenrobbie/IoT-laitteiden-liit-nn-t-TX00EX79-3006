#!/bin/bash
# build the firmware, optionally flash it over swd with the debug probe
# usage: ./build.sh                build for pico 2 w
#        ./build.sh flash          build and flash pico 2 w
#        ./build.sh flash picow    build and flash the original pico w
#        ./build.sh build picow    build only, original pico w

ACTION="$1"
BOARD="${2:-pico2w}"

if [ "$BOARD" = "picow" ]
then
    BUILD_DIR="build-picow"
    SDK_BOARD="pico_w"
    TARGET_CFG="rp2040.cfg"
else
    BUILD_DIR="build-pico2w"
    SDK_BOARD="pico2_w"
    TARGET_CFG="rp2350.cfg"
fi

cd "$(dirname "$0")" || exit 1

# set up the build folder the first time
if [ ! -d "$BUILD_DIR" ]
then
    cmake -S . -B "$BUILD_DIR" -G Ninja -DPICO_BOARD="$SDK_BOARD" || exit 1
fi

echo "building for $SDK_BOARD in $BUILD_DIR"
cmake --build "$BUILD_DIR" || exit 1

if [ "$ACTION" != "flash" ]
then
    echo "build ok (use ./build.sh flash [picow] to also flash)"
    exit 0
fi

# flash over swd with the windows openocd (debug probe, no bootsel)
OCD="/mnt/c/pico/openocd"
SCRIPTS="$(wslpath -m "$OCD/scripts")"
ELF="$(wslpath -m "$BUILD_DIR/iot_device.elf")"

"$OCD/bin/openocd.exe" -s "$SCRIPTS" \
    -f interface/cmsis-dap.cfg -f "target/$TARGET_CFG" \
    -c "adapter speed 5000" \
    -c "program $ELF verify reset exit"
