#!/bin/bash
  # build / flash the firmware for the Pico W (rp2040)
  #
  # usage: ./build.sh <platform> <command>
  #   platform: wsl | ubuntu
  #   command:  build | flash | clean
  #
  # examples:
  #   ./build.sh wsl build
  #   ./build.sh ubuntu flash
  set -euo pipefail

  # ---------- config ----------
  BUILD_DIR="build"
  SDK_BOARD="pico_w"
  ELF="$BUILD_DIR/iot_device.elf"
  OCD_TARGET="target/rp2040.cfg"
  OCD_IFACE="interface/cmsis-dap.cfg"
  OCD_SPEED="5000"

  WIN_OCD="/mnt/c/pico/openocd"   # wsl: windows openocd install

  LIBS_DIR="libs/pico-libs"   # git submodule, commit pinned by the repo
  PAHO_URL="https://github.com/eclipse-paho/paho.mqtt.embedded-c.git"

  # ---------- helpers ----------
  usage()
  {
      echo "usage: $0 <wsl|ubuntu> <build|flash|clean>"
      exit 1
  }

  die()
  {
      echo "error: $*"
      exit 1
  }

  need()
  {
      command -v "$1" >/dev/null || die "missing $1 -> $2"
  }

  # ---------- setup ----------
  check_tools()
  {
      need cmake             "sudo apt install cmake"
      need ninja             "sudo apt install ninja-build"
      need git               "sudo apt install git"
      need arm-none-eabi-gcc "sudo apt install gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib"

      export PICO_SDK_PATH="${PICO_SDK_PATH:-$HOME/pico/pico-sdk}"
      [ -f "$PICO_SDK_PATH/pico_sdk_init.cmake" ] \
          || die "pico-sdk not found at $PICO_SDK_PATH"
  }

  ensure_libs()
  {
      [ -f "$LIBS_DIR/pico-mqtt/paho.mqtt.embedded-c/MQTTPacket/src/MQTTPacket.c" ] && return
      echo "init pico-libs submodule"
      git submodule update --init "$LIBS_DIR"
      # paho url inside pico-libs is ssh, use https instead (see README)
      git -C "$LIBS_DIR" submodule init
      git -C "$LIBS_DIR" config submodule.pico-mqtt/paho.mqtt.embedded-c.url "$PAHO_URL"
      git -C "$LIBS_DIR" submodule update --recursive
  }

  # ---------- commands ----------
  cmd_build()
  {
      check_tools
      ensure_libs
      if [ ! -f "$BUILD_DIR/build.ninja" ]
      then
          cmake -S . -B "$BUILD_DIR" -G Ninja -DPICO_BOARD="$SDK_BOARD"
      fi
      cmake --build "$BUILD_DIR"
      echo "build ok: $ELF"
  }

  cmd_clean()
  {
      rm -rf "$BUILD_DIR"
      echo "removed $BUILD_DIR"
  }

  flash_wsl()
  {
      [ -x "$WIN_OCD/bin/openocd.exe" ] || die "no openocd.exe in $WIN_OCD"
      "$WIN_OCD/bin/openocd.exe" \
          -s "$(wslpath -m "$WIN_OCD/scripts")" \
          -f "$OCD_IFACE" -f "$OCD_TARGET" \
          -c "adapter speed $OCD_SPEED" \
          -c "program $(wslpath -m "$ELF") verify reset exit"
  }

  flash_ubuntu()
  {
      need openocd "sudo apt install openocd"
      openocd \
          -f "$OCD_IFACE" -f "$OCD_TARGET" \
          -c "adapter speed $OCD_SPEED" \
          -c "program $ELF verify reset exit"
  }

  # ---------- main ----------
  [ $# -eq 2 ] || usage
  PLATFORM="$1"
  COMMAND="$2"

  case "$PLATFORM" in
      wsl|ubuntu) ;;
      *) usage ;;
  esac

  cd "$(dirname "$0")"

  case "$COMMAND" in
      build) cmd_build ;;
      clean) cmd_clean ;;
      flash) cmd_build; "flash_$PLATFORM" ;;
      *)     usage ;;
  esac