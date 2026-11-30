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