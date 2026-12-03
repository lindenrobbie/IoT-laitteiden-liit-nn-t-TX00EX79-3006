cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico_w CACHE STRING "Target board")
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(iot_device C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

pico_sdk_init()

# TODO A: Configure pico-display to build SSD1306 only.
#           Set its options BEFORE add_subdirectory(pico-display).
# TODO B: Add pico-i2c and pico-display from libs/pico-libs/.
# TODO C: Add your own lib/alarm_logic library directory.

option(PICO_DISPLAY_SSD1306 "Build SSD1306 driver" ON)
option(PICO_DISPLAY_EPD154 "Build EPD154 driver" OFF)
option(PICO_DISPLAY_ST7789 "Build ST7789 driver" OFF)

add_subdirectory(libs/pico-libs/pico-i2c)
add_subdirectory(libs/pico-libs/pico-display)
add_subdirectory(libs/pico-libs/pio_encoder)
add_subdirectory(libs/pico-libs/pico-mqtt)
add_subdirectory(lib/alarm_logic)

set(PAHO_SRC ${CMAKE_CURRENT_SOURCE_DIR}/libs/pico-libs/pico-mqtt/paho.mqtt.embedded-c/MQTTPacket/src)

add_executable(iot_device
      src/main.cpp
      src/button.cpp
      src/leds.cpp
      src/temp_sensor.cpp
      src/device_state.cpp
      src/ui.cpp
      src/mqtt_link.cpp
      ${PAHO_SRC}/MQTTPacket.c
      ${PAHO_SRC}/MQTTFormat.c
      ${PAHO_SRC}/MQTTSerializePublish.c
      ${PAHO_SRC}/MQTTDeserializePublish.c
      ${PAHO_SRC}/MQTTConnectClient.c
      ${PAHO_SRC}/MQTTSubscribeClient.c
      ${PAHO_SRC}/MQTTUnsubscribeClient.c
  )


target_link_libraries(iot_device PRIVATE
      pico_stdlib
      pico_i2c
      pico_display
      alarm_logic
      hardware_adc
      hardware_gpio
      hardware_pwm
      pio_encoder
      pico_mqtt
  )


target_include_directories(iot_device PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

# TODO D: Link pico_i2c, pico_display, and alarm_logic to iot_device.

pico_enable_stdio_usb(iot_device 1)
pico_enable_stdio_uart(iot_device 1)

# We use the ELF file with the Pico Debug Probe.

pico_add_extra_outputs(iot_device)

