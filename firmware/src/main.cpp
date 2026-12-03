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

    // state
    DeviceState state(LOW_TEMP_C, HIGH_TEMP_C);
    Ui ui(state);

    IPStack ipstack(WIFI_SSID, WIFI_PASSWORD);
    MqttClient client(ipstack, MQTT_COMMAND_TIMEOUT_MS);
    MqttLink link(&ipstack, &client, &state);

    float temperatureC = sensor.read_c();
    absolute_time_t nextSample = make_timeout_time_ms(500);
    absolute_time_t nextTelemetry = make_timeout_time_ms(TELEMETRY_MS);
    bool dirty = false;

    while (true)
    {
        // 0. network
        link.poll();

        // task C: command from the browser, same apply() as the buttons
        float commandLow = 0;
        float commandHigh = 0;
        bool commandValid = false;
        bool gotCommand = link.take_command(&commandLow, &commandHigh, &commandValid);
        if (gotCommand)
        {
            bool applied = false;
            if (commandValid)
            {
                applied = state.apply(commandLow, commandHigh);
            }

            if (applied)
            {
                printf("MQTT OK: low %.1f high %.1f\n", commandLow, commandHigh);
                ui.reload(state);
            }
            else
            {
                float keptLow = state.low();
                float keptHigh = state.high();
                printf("MQTT REJECTED, keeping low %.1f high %.1f\n", keptLow, keptHigh);
            }
            link.publish_reported();   // always report what we really use
            dirty = true;
        }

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
            bool applied = ui.confirm(state);
            if (applied)
            {
                link.publish_reported();   // task D
            }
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

        // task B: telemetry every 3 s, same temp + evaluate() as the oled
        bool telemetryDue = time_reached(nextTelemetry);
        if (telemetryDue)
        {
            nextTelemetry = delayed_by_ms(nextTelemetry, TELEMETRY_MS);
            float low = state.low();
            float high = state.high();
            alarm_logic::Status status = alarm_logic::evaluate(temperatureC, low, high);
            const char* label = alarm_logic::to_string(status);
            link.publish_telemetry(temperatureC, label);
        }

        // 4. outputs
        if (dirty)
        {
            dirty = false;

            float low = state.low();
            float high = state.high();

            alarm_logic::Status status = alarm_logic::evaluate(temperatureC, low, high);
            leds.show(status);

            const char* label = alarm_logic::to_string(status);

            ui.update_rejected();
            ui.render(display, temperatureC, label, state);
        }
    }
}
