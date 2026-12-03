#pragma once
#include "pico/stdlib.h"
#include <pico_mqtt/IPStack.h>
#include <pico_mqtt/Countdown.h>
#include <MQTTClient.h>
#include "device_state.hpp"

using MqttClient = MQTT::Client<IPStack, Countdown>;

// wifi -> tcp -> mqtt, poll() does one step per loop
class MqttLink
{
public:
    MqttLink(IPStack* ipstack, MqttClient* client, DeviceState* state);  // checks wifi

    bool wifi_up();    // joined + has ip
    void poll();       // call every loop
    bool mqtt_up();    // logged in to broker

    void publish_telemetry(float temperatureC, const char* alarmStatus);  // task B
    void publish_reported();                                              // task B/C/D

    // task C: true if a command arrived from alarms/set since last call
    bool take_command(float* low, float* high, bool* valid);

private:
    enum class State { WifiDown, Waiting, TcpConnecting, MqttConnected };

    void start_tcp();                // step 2
    void start_mqtt();               // step 3
    void drop(const char* reason);   // close + retry later

    IPStack* ipstack_;
    MqttClient* client_;
    DeviceState* deviceState_;       // same state the oled + leds use
    State state_;
    absolute_time_t retryAt_;        // when to try tcp again
    absolute_time_t tcpTimeoutAt_;   // give up on the handshake
};
