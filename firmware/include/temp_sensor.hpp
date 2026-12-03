#pragma once

// RP2040 on-chip temperature sensor (ADC input 4).
class TempSensor
{
public:
    TempSensor();
    float read_c() const;
};
