#include "mqtt_link.hpp"
#include "config.hpp"
#include "secrets.hpp"
#include <pico/cyw43_arch.h>
#include "lwip/priv/tcp_priv.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <math.h>

constexpr char TELEMETRY_TOPIC[] = "iot/pico1/telemetry";
constexpr char COMMAND_TOPIC[] = "iot/pico1/alarms/set";
constexpr char REPORTED_TOPIC[] = "iot/pico1/alarms/reported";
constexpr int MAX_PAYLOAD = 64;

// last command from alarms/set, filled by on_alarm_command(),
// read by take_command() in the main loop
static bool commandWaiting = false;
static bool commandValid = false;
static float commandLow = 0;
static float commandHigh = 0;

// helper functions, defined at the bottom
static tcp_pcb* find_broker_connection();
static bool tcp_up();
static bool tcp_open();
static void on_alarm_command(MQTT::MessageData& data);
static bool parse_alarm_command(const char* text, float* low, float* high);
static bool read_number(const char* text, const char* key, float* value);


// ---------- constructor ----------

// runs once at boot, after IPStack has tried to join wifi.
// checks if wifi worked, if not we never try tcp/mqtt
MqttLink::MqttLink(IPStack* ipstack, MqttClient* client, DeviceState* state)
{
    ipstack_ = ipstack;
    client_ = client;
    deviceState_ = state;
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
        // read incoming messages + keepalive ping.
        // fails if the broker stops answering pings (silent death)
        int yieldResult = client_->yield(MQTT_YIELD_MS);
        bool yieldOk = yieldResult == 0;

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
        else if (!yieldOk)
        {
            drop("MQTT keepalive/read failed");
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

// step 3: tcp is up, log in to the broker, subscribe to alarms/set
// and report the limits we are using right now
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
    publish_reported();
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

// true when logged in to the broker
bool MqttLink::mqtt_up()
{
    bool connected = state_ == State::MqttConnected;
    return connected;
}

// task B: send temperature + status, qos 0, not retained
void MqttLink::publish_telemetry(float temperatureC, const char* alarmStatus)
{
    bool connected = mqtt_up();
    if (!connected)
    {
        return;
    }

    char payload[MAX_PAYLOAD];
    int length = snprintf(payload, sizeof(payload),
                          "{\"temperatureC\":%.1f,\"alarmStatus\":\"%s\"}",
                          temperatureC, alarmStatus);

    int result = client_->publish(TELEMETRY_TOPIC, payload, length, MQTT::QOS0, false);
    bool publishOk = result == 0;
    if (publishOk)
    {
        printf("PUB telemetry %s\n", payload);
    }
    else
    {
        printf("PUB telemetry failed (%d)\n", result);
    }
}

// send the limits the pico is really using, qos 1, retained.
// called on connect, after an mqtt command and after a local confirm
void MqttLink::publish_reported()
{
    bool connected = mqtt_up();
    if (!connected)
    {
        return;
    }

    float low = deviceState_->low();
    float high = deviceState_->high();

    char payload[MAX_PAYLOAD];
    int length = snprintf(payload, sizeof(payload),
                          "{\"lowAlarmC\":%.2f,\"highAlarmC\":%.2f}", low, high);

    int result = client_->publish(REPORTED_TOPIC, payload, length, MQTT::QOS1, true);
    bool publishOk = result == 0;
    if (publishOk)
    {
        printf("PUB reported %s\n", payload);
    }
    else
    {
        printf("PUB reported failed (%d)\n", result);
    }
}

// task C: hand the last command to the main loop (once)
bool MqttLink::take_command(float* low, float* high, bool* valid)
{
    if (!commandWaiting)
    {
        return false;
    }

    *low = commandLow;
    *high = commandHigh;
    *valid = commandValid;
    commandWaiting = false;
    return true;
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
// only parses here, main loop applies it through DeviceState::apply()
static void on_alarm_command(MQTT::MessageData& data)
{
    MQTT::Message& message = data.message;
    int length = (int)message.payloadlen;

    commandWaiting = true;
    commandValid = false;

    // payload has no '\0', copy it with its length
    bool tooLong = length > MAX_PAYLOAD - 1;
    if (tooLong)
    {
        printf("alarms/set rejected: too long (%d bytes)\n", length);
        return;
    }

    char text[MAX_PAYLOAD];
    memcpy(text, message.payload, length);
    text[length] = '\0';
    printf("alarms/set received: %s\n", text);

    float low = 0;
    float high = 0;
    bool parsed = parse_alarm_command(text, &low, &high);
    if (!parsed)
    {
        printf("alarms/set rejected: bad json or missing field\n");
        return;
    }

    commandLow = low;
    commandHigh = high;
    commandValid = true;
}

// expects {"lowAlarmC":<number>,"highAlarmC":<number>}
// low < high and the range are checked later by DeviceState::apply()
static bool parse_alarm_command(const char* text, float* low, float* high)
{
    // must look like a json object: { ... }
    int length = strlen(text);
    int first = 0;
    while (first < length && text[first] == ' ')
    {
        first++;
    }
    int last = length - 1;
    while (last >= 0 && text[last] == ' ')
    {
        last--;
    }
    bool hasBraces = first < last && text[first] == '{' && text[last] == '}';
    if (!hasBraces)
    {
        return false;
    }

    bool gotLow = read_number(text, "\"lowAlarmC\"", low);
    bool gotHigh = read_number(text, "\"highAlarmC\"", high);
    bool bothOk = gotLow && gotHigh;
    return bothOk;
}

// finds "key": <number> in text. false if missing, not a number or nan/inf
static bool read_number(const char* text, const char* key, float* value)
{
    const char* found = strstr(text, key);
    if (found == nullptr)
    {
        return false;
    }

    // skip the key and spaces, then we need a ':'
    const char* position = found + strlen(key);
    while (*position == ' ')
    {
        position++;
    }
    if (*position != ':')
    {
        return false;
    }
    position++;

    char* end = nullptr;
    float number = strtof(position, &end);

    bool gotNumber = end != position;
    if (!gotNumber)
    {
        return false;
    }

    // after the number only spaces, then ',' or '}' (rejects "15abc")
    while (*end == ' ')
    {
        end++;
    }
    bool endsOk = *end == ',' || *end == '}';
    if (!endsOk)
    {
        return false;
    }

    bool finite = isfinite(number);
    if (!finite)
    {
        return false;
    }

    *value = number;
    return true;
}
