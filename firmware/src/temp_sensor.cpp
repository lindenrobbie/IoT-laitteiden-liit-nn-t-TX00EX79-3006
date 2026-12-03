#include "temp_sensor.hpp"
#include "hardware/adc.h"

TempSensor::TempSensor()
{
    adc_init();
    adc_set_temp_sensor_enabled(true);
    adc_select_input(4);
}

float TempSensor::read_c() const
{
    const float conversion_factor = 3.3f / (1 << 12);
    uint16_t raw = adc_read();
    float voltage = conversion_factor * raw;
    return 27.0f - (voltage - 0.706f) / 0.001721f;
}
