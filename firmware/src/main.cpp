#include <pico/stdlib.h>
#include <cstdio>
#include <memory>
#include <pico_i2c/PicoI2CBus.h>
#include <pico_i2c/PicoI2CDevice.h>
#include <pico_display/ssd1306.h>
#include <alarm_logic/alarm_logic.hpp>

// Exercise 4: complete the firmware application using the pico-libs interfaces.
// The Pico SDK and CLion toolchain are already configured for this course.

int main() {
    stdio_init_all();

    sleep_ms(2000);

    // TODO A: Include the required pico-i2c, pico-display and alarm_logic headers.
    // TODO B: Create an I2C bus (I2C1, GP14 SDA, GP15 SCL, 400 kHz).
    // TODO C: Create the I2C device (SSD1306 address 0x3C).
    // TODO D: Construct and initialize the 128x64 SSD1306 display.
    // TODO E: Define valid low/high alarm thresholds and test temperatures.
    // TODO F: Create a main loop that evaluates the alarm for each test value.
    // TODO G: Show the current value and alarm status on the OLED.
    // TODO H: Advance to the next test value periodically.
    // TODO I: Use a bounded, fixed-size formatting buffer if needed by the display API.

    //init screen
    auto bus = std::make_shared<PicoI2CBus>(1, 14, 15, 400000);

    auto oled = std::make_shared<PicoI2CDevice>(bus, 0x3C);

    ssd1306 display(oled, 128, 64);

    //constants
    constexpr float LOW_C = 15.0f;
    constexpr float HIGH_C = 30.0f;
    constexpr int SHOW_MS = 2000;
    constexpr float test_temps[] = {23.4f, 15.0f, 10.0f, 30.0f, 32.0f};
    int temp_index = 0;
    const int array_length = sizeof(test_temps) / sizeof(test_temps[0]);

    while (true) 
    {
        float temperatureC = test_temps[temp_index];

        alarm_logic::Status status = alarm_logic::evaluate(temperatureC, LOW_C, HIGH_C);

        const char* label = alarm_logic::to_string(status);

        char reading[24];

        std::snprintf(reading, sizeof(reading), "%.1f C", temperatureC);

        display.fill(0);
        display.text("Temperature", 0, 0);
        display.text(reading, 0, 16);
        display.text(label, 0, 32);
        display.show();

        std::printf("%s -> %s\n", reading, label);

          temp_index = temp_index + 1;
          if (temp_index == array_length)
          {
              temp_index = 0;
          }

          sleep_ms(SHOW_MS);

    }
}
