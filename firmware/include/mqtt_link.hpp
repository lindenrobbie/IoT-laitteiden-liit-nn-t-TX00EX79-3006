#pragma once
#include "pico/stdlib.h"
#include <pico_mqtt/IPStack.h>
#include <pico_mqtt/Countdown.h>
#include <MQTTClient.h>

using MqttClient = MQTT::Client<IPStack, Countdown>;

// wifi -> tcp -> mqtt, poll() does one step per loop
class MqttLink
{
public:
    MqttLink(IPStack* ipstack, MqttClient* client);  // checks wifi

    bool wifi_up();    // joined + has ip
    void poll();       // call every loop
    bool mqtt_up();    // logged in to broker

private:
    enum class State { WifiDown, Waiting, TcpConnecting, MqttConnected };

    void start_tcp();                // step 2
    void start_mqtt();               // step 3
    void drop(const char* reason);   // close + retry later

    IPStack* ipstack_;
    MqttClient* client_;
    State state_;
    absolute_time_t retryAt_;        // when to try tcp again
    absolute_time_t tcpTimeoutAt_;   // give up on the handshake
};
