#include "pico/stdlib.h"
#include "board_pins.hpp"
#include "hardware/adc.h"
#include <cstdio>
#include <memory>
#include <pico_i2c/PicoI2CBus.h>
#include <pico_i2c/PicoI2CDevice.h>
#include <pico_display/ssd1306.h>
#include <alarm_logic/alarm_logic.hpp>
#include "config.hpp"

int main() 
{
    stdio_init_all();

    //init screen
    auto bus = std::make_shared<PicoI2CBus>(1, 14, 15, 400000);

    auto oled = std::make_shared<PicoI2CDevice>(bus, 0x3C);

    ssd1306 display(oled, 128, 64);

    // init ADC
    adc_init();
    adc_set_temp_sensor_enabled(true);
    adc_select_input(4);



    // TODO B: Reuse the Exercise 4 I2C/SSD1306 setup; render temperature/thresholds.
    // TODO C: Use QuadratureEncoder and its ring buffer (pins from board_pins.hpp).
    // TODO D: Debounce three buttons; maintain separate draft and confirmed thresholds.
    // TODO E: Reuse your alarm_logic library and update the three LEDs.
    while (true) 
    {

        // TODO: nonblocking event processing and periodic display updates.
        const float conversion_factor = 3.3f / (1 << 12);
        uint16_t raw = adc_read();
        float voltage = conversion_factor * raw;
        float temperatureC = 27.0f - (voltage - 0.706f) / 0.001721f;

        alarm_logic::Status status = alarm_logic::evaluate(temperatureC, LOW_TEMP_C, HIGH_TEMP_C);

        const char* label = alarm_logic::to_string(status);

        char reading[24];

        std::snprintf(reading, sizeof(reading), "%.1f C", temperatureC);

        display.fill(0);
        display.text("Temperature", 0, 0);
        display.text(reading, 0, 16);
        display.text(label, 0, 32);
        display.show();
        
        printf("Raw value: 0x%03x | Voltage: %f V | Temperature: %f\n", raw, voltage, temperatureC);

        sleep_ms(2000);
    }
}
