#pragma once
#include "pico/stdlib.h"

// Debounced active-low button. pressed() is true once per press.
class Button
{
public:
    explicit Button(uint pin);
    bool pressed();

private:
    uint pin_;
    bool stable_;               // debounced state, true = pressed
    bool lastRaw_;              // last raw reading
    absolute_time_t changedAt_; // when raw last changed
};
