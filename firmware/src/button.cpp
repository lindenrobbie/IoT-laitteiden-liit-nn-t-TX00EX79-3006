#include "button.hpp"
#include "config.hpp"

Button::Button(uint pin)
{
    pin_ = pin;
    stable_ = false;
    lastRaw_ = false;
    changedAt_ = get_absolute_time();

    gpio_init(pin_);
    gpio_set_dir(pin_, GPIO_IN);
    gpio_pull_up(pin_);         // active low: pressed = 0
}

bool Button::pressed()
{
    bool raw = !gpio_get(pin_);
    absolute_time_t now = get_absolute_time();

    bool changed = raw != lastRaw_;
    if (changed)                // still bouncing: restart timer
    {
        lastRaw_ = raw;
        changedAt_ = now;
        return false;
    }
    bool differentFromStable = raw != stable_;
    int64_t heldUs = absolute_time_diff_us(changedAt_, now);
    bool heldLongEnough = heldUs >= DEBOUNCE_MS * 1000;
    if (differentFromStable && heldLongEnough)
    {
        stable_ = raw;
        return raw;             // press = true, release = false
    }
    return false;
}
