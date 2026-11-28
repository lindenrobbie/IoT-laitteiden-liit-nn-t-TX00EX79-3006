#pragma once
// TODO: Fill from the course add-on board schematic (do not guess).
// OLED is confirmed: SDA GP14, SCL GP15 (I2C1).
namespace board 
{
inline constexpr int encoder_a = -1;  // encoder B must be encoder_a + 1
inline constexpr int button_low = -1;
inline constexpr int button_high = -1;
inline constexpr int button_confirm = -1;
inline constexpr int led_low = -1;
inline constexpr int led_normal = -1;
inline constexpr int led_high = -1;
}
