#include "pico/stdlib.h"
#include "board_pins.hpp"
#include "hardware/adc.h"
#include <cstdio>
#include <memory>
#include <pico_i2c/PicoI2CBus.h>
#include <pico_i2c/PicoI2CDevice.h>
#include <pico_display/ssd1306.h>
#include <alarm_logic/alarm_logic.hpp>
#include "config.hpp"
#include "QuadratureEncoder.h"
#include "hardware/pwm.h"

// ---------- buttons (nonblocking debounce) ----------
struct Button
{
    uint pin;
    bool stable;               // debounced state, true = pressed
    bool lastRaw;              // last raw reading
    absolute_time_t changedAt; // when raw last changed
};

// true ONCE per press (on the debounced press edge)
static bool button_pressed(Button& b)
{
    bool raw = !gpio_get(b.pin);
    absolute_time_t now = get_absolute_time();

    if (raw != b.lastRaw)      // still bouncing: restart timer
    {
        b.lastRaw = raw;
        b.changedAt = now;
        return false;
    }
    if (raw != b.stable &&
        absolute_time_diff_us(b.changedAt, now) >= DEBOUNCE_MS * 1000)
    {
        b.stable = raw;
        return raw;            // press = true, release = false
    }
    return false;
}

static void button_init(Button& b, uint pin)
{
    b.pin = pin;
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_up(pin);         // active low: pressed = 0
    b.stable = false;
    b.lastRaw = false;
    b.changedAt = get_absolute_time();
}

// ---------- UI state ----------
enum class Field { Low, High };

struct UiState
{
    float confirmedLow;
    float confirmedHigh;
    float draft;
    Field field;
    bool rejected;
};

// ---------- LEDs ----------

static void led_set(uint pin, bool on)
{
    int level = on ? LED_BRIGHTNESS : 0;
    if (!board::led_active_high)
    {
        level = LED_PWM_WRAP - level;
    }
    pwm_set_gpio_level(pin, level);
}

// init led (made more friendly for my eyes)
static void led_init(uint pin)
{
    gpio_set_function(pin, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(pin);
    pwm_set_wrap(slice, LED_PWM_WRAP - 1);
    pwm_set_enabled(slice, true);
    led_set(pin, false);
}


static void set_leds(alarm_logic::Status s)
{
    led_set(board::led_low,    s == alarm_logic::Status::Low);
    led_set(board::led_normal, s == alarm_logic::Status::Normal);
    led_set(board::led_high,   s == alarm_logic::Status::High);
}

// ---------- rendering ----------
static void render
(
    ssd1306& display, 
    float tempC, 
    const char* label,
    const UiState& ui
)
{
    char limits[24], edit[24], reading[24];
    std::snprintf(limits, sizeof(limits), "L%.1f H%.1f", ui.confirmedLow, ui.confirmedHigh);

    if (ui.rejected)
    {
    std::snprintf(edit, sizeof(edit), "REJECTED!");
    }
    else
    {
    std::snprintf(edit, sizeof(edit), "Edit %s: %.1f", ui.field == Field::Low ? "LOW" : "HIGH", ui.draft);
    }
        
    std::snprintf(reading, sizeof(reading), "%.1f C", tempC);

    display.fill(0);
    display.text(limits,  0, 0);
    display.text(edit,    0, 12);
    display.text(reading, 0, 28);
    display.text(label,   0, 44);
    display.show();
}

static float read_temp_c()
{
    const float conversion_factor = 3.3f / (1 << 12);
    uint16_t raw = adc_read();
    float voltage = conversion_factor * raw;
    return 27.0f - (voltage - 0.706f) / 0.001721f;
}

/* static float next_test_temp(int& index)
{
    float t = test_temps[index];
    index = (index + 1) % test_temps_len;
    return t;
} */


int main() 
{
    stdio_init_all();

    // init screen
    auto bus = std::make_shared<PicoI2CBus>(1, 14, 15, 400000);
    auto oled = std::make_shared<PicoI2CDevice>(bus, 0x3C);
    ssd1306 display(oled, 128, 64);

    // init ADC
    adc_init();
    adc_set_temp_sensor_enabled(true);
    adc_select_input(4);

    // init encoder
    QuadratureEncoder encoder(pio0, 0, board::encoder_a);
    encoder.init();

    // init buttons
    Button btnLow, btnHigh, btnOk;
    button_init(btnLow,  board::button_low);
    button_init(btnHigh, board::button_high);
    button_init(btnOk,   board::button_confirm);

    // init LEDs
    led_init(board::led_low);
    led_init(board::led_normal);
    led_init(board::led_high);

    UiState ui{LOW_TEMP_C, HIGH_TEMP_C, LOW_TEMP_C, Field::Low, false};
    absolute_time_t rejectUntil = get_absolute_time();
    absolute_time_t nextDraw = get_absolute_time();
    bool dirty = false;

    // new shit
    float temperatureC = read_temp_c();
    absolute_time_t nextSample = make_timeout_time_ms(500);

    // test shi
    int testIndex = 0;

    while (true)
    {
        // main.cpp, above the while loop
        // 1. buttons
        if (button_pressed(btnLow))
        {
            ui.field = Field::Low;
            ui.draft = ui.confirmedLow;
            dirty = true;
        }

        if (button_pressed(btnHigh))
        {
            ui.field = Field::High;
            ui.draft = ui.confirmedHigh;
            dirty = true;
        }

        if (button_pressed(btnOk))
        {
            float newLow  = (ui.field == Field::Low)  ? ui.draft : ui.confirmedLow;
            float newHigh = (ui.field == Field::High) ? ui.draft : ui.confirmedHigh;
            bool inRange = newLow >= TEMP_MIN_C && newHigh <= TEMP_MAX_C;

            if (inRange && newLow < newHigh)
            {
                ui.confirmedLow = newLow;
                ui.confirmedHigh = newHigh;
                printf("OK: low %.1f high %.1f\n", newLow, newHigh);
            }
            else
            {
                printf("REJECTED: low %.1f high %.1f (range %.0f..%.0f, low<high)\n",
                        newLow, newHigh, TEMP_MIN_C, TEMP_MAX_C);
                rejectUntil = make_timeout_time_ms(REJECT_MS);
            }
            dirty = true;
        }

        // 2. knob
        uint8_t step;
        while (encoder.buffer().pop(step))
        {
            ui.draft += static_cast<int8_t>(step) * STEP_C;
            dirty = true;
        }

        // new shit
        if (time_reached(nextSample))
        {
            nextSample = delayed_by_ms(nextSample, 500);
            temperatureC = read_temp_c();
            dirty = true;
        }
        if (ui.rejected && time_reached(rejectUntil))
        {
            dirty = true;
        }

        // 3. draw: on change or every 2 s
        if (dirty)
        {
            dirty = false;
            nextDraw = delayed_by_ms(get_absolute_time(), SHOW_MS);

            if (USE_TEST_TEMPS)
            {
                temperatureC = test_temps[testIndex];
                testIndex = (testIndex + 1) % test_temps_len;
            }

            alarm_logic::Status status = alarm_logic::evaluate
            (
                temperatureC, 
                ui.confirmedLow, 
                ui.confirmedHigh
            );

            set_leds(status);

            const char* label = alarm_logic::to_string(status);

            printf("T=%.1f low=%.1f high=%.1f -> %s\n", temperatureC, ui.confirmedLow, ui.confirmedHigh, label);

            ui.rejected = absolute_time_diff_us(get_absolute_time(), rejectUntil) > 0;
            render(display, temperatureC, label, ui);

        }
    }
}
