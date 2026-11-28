#include "pico/stdlib.h"
#include "board_pins.hpp"
#include "hardware/adc.h"
#include <cstdio>

int main() 
{
    stdio_init_all();

    // TODO A: Initialize RP2040 ADC input 4 and read die temperature periodically.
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
        
        printf("Raw value: 0x%03x | Voltage: %f V | Temperature: %f\n", raw, voltage, temperatureC);

        sleep_ms(250);
    }
}