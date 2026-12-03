#include "mqtt_link.hpp"
#include "config.hpp"
#include "secrets.hpp"
#include <pico/cyw43_arch.h>
#include "lwip/priv/tcp_priv.h"
#include <cstdio>
#include <cstring>

constexpr char COMMAND_TOPIC[] = "iot/pico1/alarms/set";
constexpr int MAX_PAYLOAD = 64;

// helper functions, defined at the bottom
static tcp_pcb* find_broker_connection();
static bool tcp_up();
static bool tcp_open();
static void on_alarm_command(MQTT::MessageData& data);


// ---------- constructor ----------

// runs once at boot, after IPStack has tried to join wifi.
// checks if wifi worked, if not we never try tcp/mqtt
MqttLink::MqttLink(IPStack* ipstack, MqttClient* client)
{
    ipstack_ = ipstack;
    client_ = client;
    state_ = State::WifiDown;
    retryAt_ = get_absolute_time();
    tcpTimeoutAt_ = get_absolute_time();

    bool wifiOk = wifi_up();
    if (wifiOk)
    {
        const ip4_addr_t* address = netif_ip4_addr(netif_default);
        const char* ipText = ip4addr_ntoa(address);
        printf("WiFi UP, IP: %s\n", ipText);
        state_ = State::Waiting;
    }
    else
    {
        printf("WiFi FAILED, not trying TCP/MQTT\n");
    }
}


// ---------- methods ----------

// true if joined to wifi AND got an ip from the router
bool MqttLink::wifi_up()
{
    int status = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA);
    bool up = status == CYW43_LINK_UP;
    return up;
}

// called every main loop. does one small step depending on the state:
// Waiting -> start tcp, TcpConnecting -> check tcp, MqttConnected -> read messages
void MqttLink::poll()
{
    cyw43_arch_poll();   // let the wifi chip + lwIP do their work

    if (state_ == State::Waiting)
    {
        bool timeToRetry = time_reached(retryAt_);
        if (timeToRetry)
        {
            start_tcp();
        }
    }
    else if (state_ == State::TcpConnecting)
    {
        bool connected = tcp_up();
        bool stillTrying = tcp_open();
        bool timedOut = time_reached(tcpTimeoutAt_);

        if (connected)
        {
            printf("TCP connected\n");
            start_mqtt();
        }
        else if (!stillTrying)
        {
            drop("TCP connect refused");
        }
        else if (timedOut)
        {
            drop("TCP connect timeout");
        }
    }
    else if (state_ == State::MqttConnected)
    {
        client_->yield(MQTT_YIELD_MS);   // read incoming messages + keepalive

        bool tcpAlive = tcp_up();
        bool mqttAlive = client_->isConnected();

        if (!tcpAlive)
        {
            drop("TCP closed");
        }
        else if (!mqttAlive)
        {
            drop("MQTT session lost");
        }
    }
}

// step 2: start the tcp connection to the broker.
// ERR_OK only means the SYN was sent, poll() checks when its really up
void MqttLink::start_tcp()
{
    int result = ipstack_->connect(MQTT_BROKER_IP, MQTT_BROKER_PORT);
    bool startOk = result == ERR_OK;
    if (!startOk)
    {
        printf("TCP connect start failed (%d)\n", result);
        retryAt_ = make_timeout_time_ms(MQTT_RETRY_MS);
        return;
    }

    printf("TCP connecting to %s:%d...\n", MQTT_BROKER_IP, MQTT_BROKER_PORT);
    state_ = State::TcpConnecting;
    tcpTimeoutAt_ = make_timeout_time_ms(TCP_CONNECT_TIMEOUT_MS);
}

// step 3: tcp is up, log in to the broker and subscribe to alarms/set
void MqttLink::start_mqtt()
{
    MQTTPacket_connectData options = MQTTPacket_connectData_initializer;
    options.MQTTVersion = 4;                       // mqtt 3.1.1
    options.clientID.cstring = (char*)MQTT_CLIENT_ID;
    options.keepAliveInterval = MQTT_KEEPALIVE_S;
    options.cleansession = 1;

    int result = client_->connect(options);
    bool connectOk = result == 0;
    if (!connectOk)
    {
        printf("MQTT CONNECT failed (%d)\n", result);
        drop("MQTT CONNECT failed");
        return;
    }
    printf("MQTT CONNECT ok\n");

    result = client_->subscribe(COMMAND_TOPIC, MQTT::QOS1, on_alarm_command);
    bool subscribeOk = result == 0;
    if (!subscribeOk)
    {
        printf("SUBSCRIBE %s failed (%d)\n", COMMAND_TOPIC, result);
        drop("SUBSCRIBE failed");
        return;
    }
    printf("SUBSCRIBE %s ok\n", COMMAND_TOPIC);

    state_ = State::MqttConnected;
}

// something failed: close everything and try again after MQTT_RETRY_MS
void MqttLink::drop(const char* reason)
{
    printf("Link down: %s, retry in %d ms\n", reason, MQTT_RETRY_MS);

    bool pahoConnected = client_->isConnected();
    bool stillOpen = tcp_open();

    // paho only clears isConnected in disconnect(), and disconnect()
    // writes to the socket. if lwIP already freed the pcb (reset),
    // open a new one first so the write doesnt hit freed memory
    if (pahoConnected)
    {
        if (!stillOpen)
        {
            ipstack_->connect(MQTT_BROKER_IP, MQTT_BROKER_PORT);
        }
        client_->disconnect();
        stillOpen = tcp_open();
    }

    // closing a pcb lwIP already freed would crash
    if (stillOpen)
    {
        ipstack_->disconnect();
    }

    state_ = State::Waiting;
    retryAt_ = make_timeout_time_ms(MQTT_RETRY_MS);
}

// true when logged in to the broker (task B: only publish then)
bool MqttLink::mqtt_up()
{
    bool connected = state_ == State::MqttConnected;
    return connected;
}


// ---------- helper functions ----------

// IPStack keeps its pcb private and sets connected = true even if
// connect fails, so find our connection in lwIP's tcp_active_pcbs list.
// returns nullptr if there is no connection to the broker
static tcp_pcb* find_broker_connection()
{
    ip_addr_t brokerAddress;
    bool validIp = ip4addr_aton(MQTT_BROKER_IP, &brokerAddress) == 1;
    if (!validIp)
    {
        return nullptr;
    }

    tcp_pcb* connection = tcp_active_pcbs;
    while (connection != nullptr)
    {
        bool sameIp = ip_addr_cmp(&connection->remote_ip, &brokerAddress);
        bool samePort = connection->remote_port == MQTT_BROKER_PORT;
        if (sameIp && samePort)
        {
            return connection;
        }
        connection = connection->next;
    }
    return nullptr;
}

// true if the tcp handshake is done and data can flow
static bool tcp_up()
{
    tcp_pcb* connection = find_broker_connection();
    bool found = connection != nullptr;
    if (!found)
    {
        return false;
    }
    bool established = connection->state == ESTABLISHED;
    return established;
}

// true if the connection still exists (can still be in handshake)
static bool tcp_open()
{
    tcp_pcb* connection = find_broker_connection();
    bool open = connection != nullptr;
    return open;
}

// paho calls this when a message arrives on alarms/set.
// TODO task C: parse + apply, for now just print
static void on_alarm_command(MQTT::MessageData& data)
{
    MQTT::Message& message = data.message;

    // payload has no '\0', copy it with its length
    int length = (int)message.payloadlen;
    bool tooLong = length > MAX_PAYLOAD - 1;
    if (tooLong)
    {
        length = MAX_PAYLOAD - 1;
    }

    char text[MAX_PAYLOAD];
    memcpy(text, message.payload, length);
    text[length] = '\0';

    printf("alarms/set received: %s\n", text);
}
