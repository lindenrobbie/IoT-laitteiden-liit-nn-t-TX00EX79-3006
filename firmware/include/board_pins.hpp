#pragma once
namespace board
{
    // encoder
    inline constexpr int encoder_a      = 10;  // B is 11 (auto)
    inline constexpr int encoder_sw     = 12;

    // buttons
    inline constexpr int button_low     = 9;  // sw_0
    inline constexpr int button_confirm = 8;  // sw_1
    inline constexpr int button_high    = 7;  

    // LEDs
    inline constexpr int led_low        = 20;  // Task E
    inline constexpr int led_normal     = 21;
    inline constexpr int led_high       = 22;
    inline constexpr bool led_active_high = true;  // false if 0 = on
}

