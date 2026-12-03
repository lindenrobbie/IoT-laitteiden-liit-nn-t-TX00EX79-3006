#pragma once
#include "pico/stdlib.h"
#include <pico_display/ssd1306.h>
#include "device_state.hpp"

// local edit ui + oled
class Ui
{
public:
    Ui(const DeviceState& state);

    void select_low(const DeviceState& state);
    void select_high(const DeviceState& state);
    bool confirm(DeviceState& state);   // apply draft, true = applied
    void reload(const DeviceState& state);  // draft = current applied value
    void turn(int8_t steps);            // encoder steps

    bool reject_expired() const;        // REJECTED shown long enough
    void update_rejected();             // before render
    void render(ssd1306& display, float tempC, const char* label,
                const DeviceState& state) const;

private:
    enum class Field { Low, High };

    Field field_;
    float draft_;
    bool rejected_;
    absolute_time_t rejectUntil_;
};
