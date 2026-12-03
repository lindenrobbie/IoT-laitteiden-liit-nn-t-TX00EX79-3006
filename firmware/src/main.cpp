#include "pico/stdlib.h"
#include "board_pins.hpp"
#include "config.hpp"
#include "QuadratureEncoder.h"
#include "button.hpp"
#include "leds.hpp"
#include "temp_sensor.hpp"
#include "device_state.hpp"
#include "ui.hpp"
#include "secrets.hpp"
#include <alarm_logic/alarm_logic.hpp>
#include "mqtt_link.hpp"
#include <pico_mqtt/IPStack.h>
#include <pico_i2c/PicoI2CBus.h>
#include <pico_i2c/PicoI2CDevice.h>
#include <pico_display/ssd1306.h>
#include <cstdio>
#include <memory>

int main()
{
    stdio_init_all();

    // hardware
    auto bus = std::make_shared<PicoI2CBus>(1, 14, 15, 400000);
    auto oled = std::make_shared<PicoI2CDevice>(bus, 0x3C);
    ssd1306 display(oled, 128, 64);

    TempSensor sensor;
    Leds leds;
    Button btnLow(board::button_low);
    Button btnHigh(board::button_high);
    Button btnOk(board::button_confirm);

    QuadratureEncoder encoder(pio0, 0, board::encoder_a);
    encoder.init();

    // network, wifi join blocks max 30 s
    display.fill(0);
    display.text("WiFi...", 0, 0);
    display.show();

    IPStack ipstack(WIFI_SSID, WIFI_PASSWORD);
    MqttClient client(ipstack, MQTT_COMMAND_TIMEOUT_MS);
    MqttLink link(&ipstack, &client);

    // state
    DeviceState state(LOW_TEMP_C, HIGH_TEMP_C);
    Ui ui(state);

    float temperatureC = sensor.read_c();
    absolute_time_t nextSample = make_timeout_time_ms(500);
    bool dirty = false;
    int testIndex = 0;

    while (true)
    {
        // 0. network
        link.poll();

        // 1. buttons
        bool lowPressed = btnLow.pressed();
        bool highPressed = btnHigh.pressed();
        bool okPressed = btnOk.pressed();

        if (lowPressed)
        {
            ui.select_low(state);
            dirty = true;
        }
        if (highPressed)
        {
            ui.select_high(state);
            dirty = true;
        }
        if (okPressed)
        {
            ui.confirm(state);
            dirty = true;
        }

        // 2. knob
        uint8_t step;
        bool gotStep = encoder.buffer().pop(step);
        while (gotStep)
        {
            int8_t direction = (int8_t)step;
            ui.turn(direction);
            dirty = true;
            gotStep = encoder.buffer().pop(step);
        }

        // 3. temp + reject timer
        bool sampleDue = time_reached(nextSample);
        if (sampleDue)
        {
            nextSample = delayed_by_ms(nextSample, 500);
            temperatureC = sensor.read_c();
            dirty = true;
        }
        bool rejectDone = ui.reject_expired();
        if (rejectDone)
        {
            dirty = true;
        }

        // 4. outputs
        if (dirty)
        {
            dirty = false;

            if (USE_TEST_TEMPS)
            {
                temperatureC = test_temps[testIndex];
                testIndex = (testIndex + 1) % test_temps_len;
            }

            float low = state.low();
            float high = state.high();

            alarm_logic::Status status = alarm_logic::evaluate(temperatureC, low, high);
            leds.show(status);

            const char* label = alarm_logic::to_string(status);
            printf("T=%.1f low=%.1f high=%.1f -> %s\n", temperatureC, low, high, label);

            ui.update_rejected();
            ui.render(display, temperatureC, label, state);
        }
    }
}
