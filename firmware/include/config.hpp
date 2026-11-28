#ifndef CONFIG_HPP
#define CONFIG_HPP

// Hardware
#define OLED_I2C_BUS 1
#define OLED_SDA_PIN 14
#define OLED_SCL_PIN 15
#define OLED_I2C_FREQ 400000
#define OLED_ADDR 0x3C

// Alarm thresholds
#define LOW_TEMP_C 15.0f
#define HIGH_TEMP_C 30.0f
#define SHOW_MS 2000

// Test values
constexpr float test_temps[] = {23.4f, 15.0f, 10.0f, 30.0f, 32.0f};
constexpr int test_temps_len = sizeof(test_temps) / sizeof(test_temps[0]);

#endif