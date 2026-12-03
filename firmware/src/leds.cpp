#include "leds.hpp"
#include "board_pins.hpp"
#include "config.hpp"
#include "hardware/pwm.h"

Leds::Leds()
{
    init(board::led_low);
    init(board::led_normal);
    init(board::led_high);
}

void Leds::init(uint pin)
{
    gpio_set_function(pin, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(pin);
    pwm_set_wrap(slice, LED_PWM_WRAP - 1);
    pwm_set_enabled(slice, true);
    set(pin, false);
}

void Leds::set(uint pin, bool on)
{
    int level = 0;
    if (on)
    {
        level = LED_BRIGHTNESS;
    }
    if (!board::led_active_high)
    {
        level = LED_PWM_WRAP - level;
    }
    pwm_set_gpio_level(pin, level);
}

void Leds::show(alarm_logic::Status s)
{
    set(board::led_low,    s == alarm_logic::Status::Low);
    set(board::led_normal, s == alarm_logic::Status::Normal);
    set(board::led_high,   s == alarm_logic::Status::High);
}
