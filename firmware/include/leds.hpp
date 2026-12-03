#pragma once
#include "pico/stdlib.h"
#include <alarm_logic/alarm_logic.hpp>

// Three PWM-dimmed status LEDs.
class Leds
{
public:
    Leds();
    void show(alarm_logic::Status s);

private:
    static void init(uint pin);
    static void set(uint pin, bool on);
};
