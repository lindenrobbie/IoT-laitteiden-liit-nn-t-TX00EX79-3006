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
#include <pico_mqtt/IPStack.h>
#include <pico/cyw43_arch.h>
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

    // Task A: Wi-Fi join (blocks until joined or timeout)
    display.fill(0);
    display.text("WiFi...", 0, 0);
    display.show();

    IPStack ipstack(WIFI_SSID, WIFI_PASSWORD);

    bool wifiUp = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA)
                  == CYW43_LINK_UP;
    display.fill(0);
    if (wifiUp)
    {
        printf("WiFi UP\n");
        printf("IP: %s\n", ip4addr_ntoa(netif_ip4_addr(netif_default)));
        display.text("WiFi OK", 0, 0);
    }
    else
    {
        printf("WiFi FAILED\n");
        display.text("WiFi FAIL", 0, 0);
    }
    display.show();

    // state
    DeviceState state(LOW_TEMP_C, HIGH_TEMP_C);
    Ui ui(state);

    float temperatureC = sensor.read_c();
    absolute_time_t nextSample = make_timeout_time_ms(500);
    bool dirty = false;
    int testIndex = 0;

    while (true)
    {
        // 1. buttons
        if (btnLow.pressed())  { ui.select_low(state);  dirty = true; }
        if (btnHigh.pressed()) { ui.select_high(state); dirty = true; }
        if (btnOk.pressed())   { ui.confirm(state);     dirty = true; }

        // 2. knob
        uint8_t step;
        while (encoder.buffer().pop(step))
        {
            ui.turn(static_cast<int8_t>(step));
            dirty = true;
        }

        // 3. temperature sample + reject message timeout
        if (time_reached(nextSample))
        {
            nextSample = delayed_by_ms(nextSample, 500);
            temperatureC = sensor.read_c();
            dirty = true;
        }
        if (ui.reject_expired())
        {
            dirty = true;
        }

        // 4. outputs: on change
        if (dirty)
        {
            dirty = false;

            if (USE_TEST_TEMPS)
            {
                temperatureC = test_temps[testIndex];
                testIndex = (testIndex + 1) % test_temps_len;
            }

            alarm_logic::Status status = alarm_logic::evaluate
            (
                temperatureC, state.low(), state.high()
            );
            leds.show(status);

            const char* label = alarm_logic::to_string(status);
            printf("T=%.1f low=%.1f high=%.1f -> %s\n",
                   temperatureC, state.low(), state.high(), label);

            ui.update_rejected();
            ui.render(display, temperatureC, label, state);
        }
    }
}
