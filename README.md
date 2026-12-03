# IoT-laitteiden-liit-nn-t-TX00EX79-3006
Course for school, full stack embedded / IoT, endpoint to endpoint


## Ex5 answers

Test mode output, LEDs matched each state:
  ```
  T=23.4 low=15.0 high=30.0 -> NORMAL
  T=15.0 low=15.0 high=30.0 -> LOW
  T=10.0 low=15.0 high=30.0 -> LOW
  T=30.0 low=15.0 high=30.0 -> HIGH
  T=32.0 low=15.0 high=30.0 -> HIGH
  ```


Checklist:
1. Project builds in the existing CLion environment for Pico W.
yes

2. OLED shows live approximate temperature and thresholds.
yes

3. Encoder movement adjusts a draft threshold in both directions.
yes

4. Buttons select and confirm values without repeated bounce actions.
yes

5. Invalid low/high combinations are rejected.
yes

6. LEDs show LOW/NORMAL/HIGH consistently with the alarm logic.
yes

7. Local interface works without Wi-Fi or MQTT.
yes

8. Board-specific pins and LED polarity are documented.
yes

### pico-libs version
https://gitlab.metropolia.fi/josephh/pico-libs.git
commit 70eddfefcc7dcc64f44a26d71a4cd8e7bbe6c607 (2026-11-16)

### Pin mapping (Pico W, GPIO numbers)
| Function | GPIO | Notes |
|---|---|---|
| OLED SDA / SCL | 14 / 15 | I2C1, addr 0x3C |
| Encoder A / B | 10 / 11 | B = A+1 (library) |
| sw_0 select LOW | 9 | active low, pull-up |
| sw_1 confirm | 8 | active low, pull-up |
| sw_2 select HIGH | 7 | active low, pull-up |
| LED low | 20 | active high, PWM 10% |
| LED normal | 19 | active high, PWM 10% |
| LED high | 18 | active high, PWM 10% |

### Controls
- sw_0: edit LOW threshold (draft starts at committed value)
- sw_2: edit HIGH threshold
- Encoder: change draft by 0.5 C per step
- sw_1: confirm. Rejected if low >= high or outside -10..50 C
(shown as REJECTED! on OLED and console)
- Permitted range -10...50 C: indoor use, RP2040 sensor is approximate

### Test method
Compile-time USE_TEST_TEMPS in config.hpp fed exact boundary
values (15.0 = low, 30.0 = high). Disabled for the final build.

![running system](photo.jpg)

### Questions

#### Q1
PIO watches hardware, so no edge is missed when CPU is busy drawing OLED, and with polling a fast turn during a redraw would be lost

#### Q2
Turning the knob passes through in-between values. Without the split
the alarm would react to every click. The confirm step is also where
the values get validated (low < high, inside the range).

#### Q3
A reading is just the measured number (approximate, noisy). The alarm
decision is the rule applied to that number and the thresholds, giving
LOW / NORMAL / HIGH. In the code they are separate: render() only shows
the reading, alarm_logic::evaluate() makes the decision.

#### Q4
If a device stops working WHEN (not if) the network goes down, then it sucks. Basically just making a device handicapped. The alarm is the device's main job, so it must work locally.
MQTT should only report, never be required.

## Ex6 (Week 6, "Exercise 5" pdf): Pico W + MQTT + web dashboard

Branch: `networking`

### Architecture
```
 Pico W                                      Laptop
 ┌────────────────────────────┐              ┌──────────────────────┐
 │ buttons + encoder          │              │ browser              │
 │   -> Ui -> DeviceState     │              │   | HTTP             │
 │        (apply() = the only │              │ Express server.js    │
 │         place limits change)              │   | MQTT             │
 │   -> OLED, LEDs            │    MQTT      │ Mosquitto :1883      │
 │   -> MqttLink (Paho) ──────┼──────────────┼──►                   │
 └────────────────────────────┘    Wi-Fi     └──────────────────────┘
```

Files:
| File | What |
|---|---|
| `src/main.cpp` | setup + main loop |
| `src/mqtt_link.cpp` | wifi -> tcp -> mqtt state machine, publish, command parsing |
| `src/device_state.cpp` | applied low/high limits, `apply()` validates |
| `src/ui.cpp` | local edit (draft, field, REJECTED), OLED render |
| `src/button.cpp`, `leds.cpp`, `temp_sensor.cpp` | hardware |
| `include/config.hpp` | timings, ranges |
| `include/secrets.hpp` | wifi + broker ip (git-ignored, see below) |

### MQTT topics
| Topic | Direction | QoS | Retain | Payload |
|---|---|---|---|---|
| `iot/pico1/telemetry` | Pico -> server | 0 | no | `{"temperatureC":31.8,"alarmStatus":"HIGH"}` |
| `iot/pico1/alarms/set` | server -> Pico | 1 | no | `{"lowAlarmC":15,"highAlarmC":30}` |
| `iot/pico1/alarms/reported` | Pico -> server | 1 | yes | `{"lowAlarmC":15.00,"highAlarmC":30.00}` |

### Build + flash
`firmware/include/secrets.hpp` is not in git. Create it:
```cpp
#pragma once
#define WIFI_SSID        "CHANGE_ME"
#define WIFI_PASSWORD    "CHANGE_ME"
#define MQTT_BROKER_IP   "CHANGE_ME"   // laptop ip, hostname -I
#define MQTT_BROKER_PORT 1883
#define MQTT_CLIENT_ID   "course-pico1"
```
Then:
```bash
cd firmware
./build.sh wsl build
./build.sh wsl flash
```

Broker on the laptop (Mosquitto 2.x only listens on localhost by default):
```bash
printf 'listener 1883 0.0.0.0\nallow_anonymous true\n' | sudo tee /etc/mosquitto/conf.d/lan.conf
sudo systemctl restart mosquitto
npm start
```
Only on a trusted network (school MP-IOT / own hotspot).

### pico-libs
Git submodule at `firmware/libs/pico-libs`
(https://gitlab.metropolia.fi/josephh/pico-libs.git, commit 70eddfe),
with its nested Paho submodule `pico-mqtt/paho.mqtt.embedded-c`.

The Paho URL in pico-libs' `.gitmodules` is SSH
(`git@github.com:eclipse-paho/...`), which needs a GitHub SSH key.
Changed to HTTPS locally before the recursive update:
```bash
git submodule update --init firmware/libs/pico-libs
git -C firmware/libs/pico-libs submodule init
git -C firmware/libs/pico-libs config submodule.pico-mqtt/paho.mqtt.embedded-c.url https://github.com/eclipse-paho/paho.mqtt.embedded-c.git
git -C firmware/libs/pico-libs submodule update --recursive
```
`build.sh` does this automatically if the submodule is missing.

CMake uses the `pico_mqtt` target (IPStack.cpp, Countdown.cpp) and adds
the 7 Paho MQTTPacket .c files to the executable, since `pico_mqtt`
does not compile them.

### Design decisions
- **One state**: `DeviceState` holds the applied limits. OLED, LEDs,
  telemetry and `alarms/reported` all read from it. Buttons and MQTT
  both go through `DeviceState::apply()`.
- **Non-blocking network**: `MqttLink::poll()` runs every loop and does
  one step (Waiting -> TcpConnecting -> MqttConnected). Only the wifi
  join at boot blocks (max 30 s, inside the IPStack constructor).
  Paho calls are limited to 2 s (`MQTT_COMMAND_TIMEOUT_MS`).
- **TCP check**: `tcp_connect()` returning ERR_OK only means the SYN was
  sent. IPStack keeps its pcb private and sets `connected = true` even
  when the connect fails, so `tcp_up()` looks up our connection in
  lwIP's `tcp_active_pcbs` and checks for `ESTABLISHED`. MQTT CONNECT
  is only sent after that.
- **Retry**: on any failure `drop()` closes the socket and Paho session,
  and tries again after 5 s.
- **Command parsing**: payload is copied by its length into a buffer
  (no `\0` assumed). Rejected: too long, not `{...}`, missing field,
  not a number, `nan`/`inf`, trailing junk (`15abc`). Range and
  low < high are checked by `DeviceState::apply()`.
- **Conflict rule**: everything runs in one loop, so the last change
  processed wins, whether it came from MQTT or the confirm button. An
  MQTT change also resets an unconfirmed local draft to the new value.
  After every MQTT command (accepted or rejected) and every local
  confirm the Pico publishes `alarms/reported` with the values it
  actually uses.

### Questions

#### Q1 Which single firmware state is used by the OLED, alarm outputs and MQTT?
`DeviceState` (`state` in main.cpp). OLED, LEDs, telemetry status and
`alarms/reported` all read `state.low()` / `state.high()`.

#### Q2 How do browser changes reach the Pico and become confirmed?
browser -> PUT /api/alarms -> Express publishes `alarms/set` (202 =
only accepted) -> Mosquitto -> Pico `on_alarm_command()` parses it ->
main loop `state.apply()` -> OLED/LEDs update -> Pico publishes
`alarms/reported` -> Express clears pending and shows the confirmed
values.

#### Q3 When does a local encoder/button change trigger an MQTT report?
Only when sw_1 (confirm) is pressed and `apply()` accepts the value.
Turning the encoder only changes the draft, nothing is published.

#### Q4 Wi-Fi association vs TCP connection vs MQTT connection?
- Wi-Fi: Pico joined the access point and got an IP (`CYW43_LINK_UP`).
- TCP: 3-way handshake to broker:1883 done (`ESTABLISHED`).
- MQTT: broker accepted our CONNECT (CONNACK) and SUBSCRIBE (SUBACK).
Each one needs the one before it, each is logged separately.

#### Q5 How are TCP and MQTT re-established after a broker restart?
`poll()` notices the TCP connection is not ESTABLISHED any more (or
Paho's keepalive/read fails, or `isConnected()` is false) -> `drop()`
closes the socket and the Paho session -> every 5 s a new TCP connect
-> MQTT CONNECT -> SUBSCRIBE -> publish `alarms/reported` again.

#### Q6 What prevents messages and reconnects from freezing the local UI?
`poll()` only does one step and returns. Waiting for the TCP handshake
is checked each loop instead of waited for. Paho `yield()` gets 10 ms
per loop and Paho commands max 2 s. The message handler only parses
and stores the command, the main loop applies it.

#### Q7 Why are applied thresholds retained but commands not?
`reported` is the current truth of the device. A retained message means
a server that (re)starts gets the last applied values immediately.
A retained command would be replayed to the Pico every time it
reconnects and could overwrite newer local changes.

#### Q8 What proves the browser shows the physical Pico, not the simulator?
The simulator (`npm run device`) was not running. Telemetry shows the
real RP2040 temperature (31.8 / 32.3 C, same as the OLED), and a
threshold changed with the physical encoder + sw_1 shows up in the
browser without any browser request. Serial log shows the Pico's own
publishes (`PUB reported ...`).

### Test evidence

Boot + normal operation (Pico on hotspot 172.20.10.3, broker 172.20.10.2):
```
WiFi UP, IP: 172.20.10.3
TCP connecting to 172.20.10.2:1883...
TCP connected
MQTT CONNECT ok
SUBSCRIBE iot/pico1/alarms/set ok
PUB reported {"lowAlarmC":15.00,"highAlarmC":30.00}
PUB telemetry {"temperatureC":32.3,"alarmStatus":"HIGH"}
```

Invalid command (low > high), applied values stay:
```
alarms/set received: {"lowAlarmC":30,"highAlarmC":20}
MQTT REJECTED, keeping low 10.0 high 30.0
PUB reported {"lowAlarmC":10.00,"highAlarmC":30.00}
```

Valid command from the browser:
```
alarms/set received: {"lowAlarmC":10,"highAlarmC":30}
MQTT OK: low 10.0 high 30.0
PUB reported {"lowAlarmC":10.00,"highAlarmC":30.00}
```

Local confirm with encoder + sw_1:
```
OK: low 12.5 high 30.0
PUB reported {"lowAlarmC":12.50,"highAlarmC":30.00}
```

Broker stopped (`systemctl stop mosquitto`), local UI still works:
```
TCP connecting to 172.20.10.2:1883...
Link down: TCP connect refused, retry in 5000 ms
OK: low 17.5 high 32.0
Link down: TCP connect refused, retry in 5000 ms
OK: low 17.5 high 35.0
```

Broker started again, reconnect + offline changes reported:
```
TCP connected
MQTT CONNECT ok
SUBSCRIBE iot/pico1/alarms/set ok
PUB reported {"lowAlarmC":17.50,"highAlarmC":35.00}
PUB telemetry {"temperatureC":31.8,"alarmStatus":"NORMAL"}
```

Browser: both directions tested, browser change updates OLED/LEDs and
encoder + sw_1 change updates the browser.
