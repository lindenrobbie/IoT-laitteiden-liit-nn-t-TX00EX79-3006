#include "ui.hpp"
#include "config.hpp"
#include <cstdio>

Ui::Ui(const DeviceState& state)
{
    field_ = Field::Low;
    draft_ = state.low();
    rejected_ = false;
    rejectUntil_ = get_absolute_time();
}

void Ui::select_low(const DeviceState& state)
{
    field_ = Field::Low;
    draft_ = state.low();
}

void Ui::select_high(const DeviceState& state)
{
    field_ = Field::High;
    draft_ = state.high();
}

bool Ui::confirm(DeviceState& state)
{
    float newLow = state.low();
    float newHigh = state.high();
    if (field_ == Field::Low)
    {
        newLow = draft_;
    }
    else
    {
        newHigh = draft_;
    }

    bool applied = state.apply(newLow, newHigh);
    if (applied)
    {
        printf("OK: low %.1f high %.1f\n", newLow, newHigh);
    }
    else
    {
        printf("REJECTED: low %.1f high %.1f (range %.0f..%.0f, low<high)\n",
               newLow, newHigh, TEMP_MIN_C, TEMP_MAX_C);
        rejectUntil_ = make_timeout_time_ms(REJECT_MS);
    }
    return applied;
}

// limits changed from mqtt, drop the unconfirmed local edit
void Ui::reload(const DeviceState& state)
{
    if (field_ == Field::Low)
    {
        draft_ = state.low();
    }
    else
    {
        draft_ = state.high();
    }
}

void Ui::turn(int8_t steps)
{
    draft_ += steps * STEP_C;
}

bool Ui::reject_expired() const
{
    bool timeUp = time_reached(rejectUntil_);
    bool expired = rejected_ && timeUp;
    return expired;
}

void Ui::update_rejected()
{
    absolute_time_t now = get_absolute_time();
    int64_t usLeft = absolute_time_diff_us(now, rejectUntil_);
    rejected_ = usLeft > 0;
}

void Ui::render(ssd1306& display, float tempC, const char* label,
                const DeviceState& state) const
{
    char limits[24], edit[24], reading[24];
    float low = state.low();
    float high = state.high();
    snprintf(limits, sizeof(limits), "L%.1f H%.1f", low, high);

    if (rejected_)
    {
        snprintf(edit, sizeof(edit), "REJECTED!");
    }
    else
    {
        const char* fieldName = "HIGH";
        if (field_ == Field::Low)
        {
            fieldName = "LOW";
        }
        snprintf(edit, sizeof(edit), "Edit %s: %.1f", fieldName, draft_);
    }

    snprintf(reading, sizeof(reading), "%.1f C", tempC);

    display.fill(0);
    display.text(limits,  0, 0);
    display.text(edit,    0, 12);
    display.text(reading, 0, 28);
    display.text(label,   0, 44);
    display.show();
}
