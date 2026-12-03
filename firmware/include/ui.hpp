#pragma once
#include "pico/stdlib.h"
#include <pico_display/ssd1306.h>
#include "device_state.hpp"

// Local editing UI: draft value, selected field, OLED rendering.
class Ui
{
public:
    explicit Ui(const DeviceState& state);

    void select_low(const DeviceState& state);
    void select_high(const DeviceState& state);
    void confirm(DeviceState& state);   // try to apply the draft
    void turn(int8_t steps);            // encoder steps

    bool reject_expired() const;        // REJECTED message should vanish
    void update_rejected();             // call right before render
    void render(ssd1306& display, float tempC, const char* label,
                const DeviceState& state) const;

private:
    enum class Field { Low, High };

    Field field_;
    float draft_;
    bool rejected_;
    absolute_time_t rejectUntil_;
};
