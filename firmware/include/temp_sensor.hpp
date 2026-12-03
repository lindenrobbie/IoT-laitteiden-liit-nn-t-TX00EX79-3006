#pragma once

// rp2040 internal temp sensor, adc 4
class TempSensor
{
public:
    TempSensor();
    float read_c() const;
};
