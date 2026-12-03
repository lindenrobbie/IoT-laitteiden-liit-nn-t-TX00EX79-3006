#ifndef CONFIG_HPP
#define CONFIG_HPP

// Hardware
constexpr int   OLED_I2C_BUS        = 1;
constexpr int   OLED_I2C_FREQ       = 400000;
constexpr int   OLED_ADDR           = 0x3C;

// Alarm thresholds
constexpr float LOW_TEMP_C          = 15.0f;
constexpr float HIGH_TEMP_C         = 30.0f;
constexpr int   SHOW_MS             = 2000;

// UI
constexpr int   DEBOUNCE_MS         = 25;
constexpr float STEP_C              = 0.5f;  // per knob click
constexpr int   REJECT_MS           = 2000;  // how long "REJECTED" shows

// Permitted threshold range: indoor monitoring.
// RP2040 sensor is rough (+-few C), -10..50 C is practical.
constexpr float TEMP_MIN_C          = -10.0f;
constexpr float TEMP_MAX_C          =  50.0f;

// my eyes (LEDs)
constexpr int   LED_PWM_WRAP        = 1000;  // PWM counts per period
constexpr int   LED_BRIGHTNESS      = 100;   // 0..1000, 100 = 10%

// config.hpp, under the test values
constexpr bool  USE_TEST_TEMPS      = false;  // true ONLY for testing
constexpr float test_temps[]        = {23.4f, 15.0f, 10.0f, 30.0f, 32.0f};
constexpr int   test_temps_len      = sizeof(test_temps) / sizeof(test_temps[0]);



// network
constexpr int   MQTT_RETRY_MS           = 5000;  // between attempts
constexpr int   TCP_CONNECT_TIMEOUT_MS  = 5000;  // tcp handshake max
constexpr int   MQTT_COMMAND_TIMEOUT_MS = 2000;  // paho max wait
constexpr int   MQTT_KEEPALIVE_S        = 10;
constexpr int   MQTT_YIELD_MS           = 10;    // paho yield per loop

#endif