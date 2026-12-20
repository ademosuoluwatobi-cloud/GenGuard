# GenGuard: Generator CO & Gas-Leak Guard for Bedrooms

![Target](https://img.shields.io/badge/Target-ESP32-0D9488?style=flat-square) ![Environment](https://img.shields.io/badge/Environment-Velxio-2563EB?style=flat-square) ![Stage](https://img.shields.io/badge/Stage-Simulation-1E293B?style=flat-square)

[Watch the intro](media/GenGuard_Intro.mp4) · [Firmware](firmware/GenGuard/GenGuard.ino) · [Simulation layout](simulation/diagram.json) · [Wiring and BOM](docs/wiring_and_bom.md) · [Bench guide](docs/bench_build_guide.md)

![GenGuard](media/thumbnail.png)

The simulation models CO exposure, an LPG shutoff command and an escalation sequence when a user does not acknowledge an alert. No physical protection, exposure prediction or valve performance has been established.

Built on a DFRobot FireBeetle 2 ESP32-E in the [Velxio](https://velxio.dev) simulator for the **Velxio × DFRobot Hackathon 2026**.

- ▶ **Demo video:** https://youtu.be/5KRzDTeZAI0
- 🔧 **Live simulation (press Run):** https://velxio.dev/ademosuoluwatobi/smart-safety-environment-monitor/

> ⚠️ GenGuard is an engineering prototype. It is **not** a certified CO or gas life-safety alarm. Its alarm timing is inspired by UL 2034; it has not been tested or certified against it.

---

## The problem

In Nigeria, many homes run a petrol generator at night when the grid power goes off. If the generator stands too close to the house, carbon monoxide (CO) gets inside while people sleep. CO has no smell and no colour, so nobody wakes up, and whole families have died this way. Cooking-gas (LPG) leaks are the second gas danger in the same homes.

Most low-cost gas alarms beep only when one fixed level is crossed. That is too late when a moderate level stays for hours, too early for a short spike, and no help at all when the person is asleep or already confused by CO.

## What GenGuard does

| # | Feature | How |
|---|---|---|
| 1 | **CO alarm by exposure DOSE** | Adds up exposure over time and sounds at the earliest time UL 2034 home CO alarms allow: 4 min at 400 ppm, 10 min at 150 ppm, 60 min at 70 ppm, never at 30 ppm. |
| 2 | **Predictive early warning** | Shows "Alarm in 2.8 min" at the current CO level. At 25 % of the dose it starts the exhaust fan and chirps (pre-alarm). |
| 3 | **Occupancy-aware escalation** | C4001 mmWave radar. If the alarm is sounding, a person is in the room and nobody presses "I'm awake", it escalates: non-stop siren, red/white ring, "NO RESPONSE IN ROOM". |
| 4 | **Safe LPG leak response** | MQ-2 rise above a learned clean-air baseline, confirmed for 2 s, closes the gas valve. The fan is **not** switched, because a switching contact can spark inside a gas cloud. |
| 5 | **Room climate and fire awareness** | DHT22. The fan cools the room above 32 °C (off below 30 °C). Above 57 °C (the trip point of standard heat detectors) it raises a fire-style HEAT ALARM, shuts the gas and keeps the fan off. |
| 6 | **Fail-safe by design** | The relay must be powered to hold the gas valve open, so a leak, a CO alarm, a fire, warm-up or a dead controller all leave the gas off. The CO alarm latches: only a person can reset it, and only in clean air. |
| 7 | **Self-diagnostics** | Unplugged MQ sensor, missing radar or silent DHT22: yellow ring pixel, red-LED flash, trouble chirp. |
| 8 | **Live Wi-Fi dashboard** | Served by the ESP32 (open it through the Velxio IoT gateway): state, CO, dose, time to alarm, gas, room, climate, fan, valve and an event log. Every safety function also works offline. |

### Indicators

| Output | Meaning |
|---|---|
| Green FAN LED (GPIO 19) | Fan is on (for CO or for cooling) |
| Red ALARM LED (GPIO 2) | Steady = CO pre-alarm · blinking = CO, gas or heat alarm · fast blink = escalated · short flash every 3 s = a sensor fault |
| WS2812 ring | Dose bar (green → orange → red) · blue spinner while warming up · flashing red = CO alarm (red/white = escalated) · flashing orange = gas leak |
| Buzzer (GPIO 26) | Temporal-4 = CO · temporal-3 = fire/heat · fast beeps = gas · chirp every 10 s = pre-alarm · short chirp every 30 s = fault |
| OLED | State, CO ppm, dose %, advice / countdown, room and climate |

## How the dose model works

Each CO level has an "allowed time" before the alarm must sound. GenGuard takes the earliest UL 2034 times at 70, 150 and 400 ppm and joins them smoothly on a log scale. Every 200 ms it adds:

```
dose += (minutes of exposure since last step) / (minutes allowed at the current level)
```

The alarm sounds when `dose` reaches 1. At a steady level that happens exactly at the allowed time, and the same numbers give the countdown: `minutes left = (1 - dose) × allowed time`. Below 70 ppm the dose fades with a 30-minute half-life, so a short spike is forgiven but a long exposure is not.

## Try it in Velxio

Open the [live project](https://velxio.dev/ademosuoluwatobi/smart-safety-environment-monitor/) and press **Run**. `DEMO_MODE` runs the CO clock 60× faster: **1 s on screen = 1 min of exposure.**

1. **CO:** MQ-7 slider to 400+ ppm. Pre-alarm and fan after about 1 s, CO ALARM after about 4 s, and the gas valve closes.
2. **Escalation:** move a target into the C4001 radar cone and do not press the button. It escalates after 15 s.
3. **Button:** short press in clean air = reset. Short press while CO is still present = silenced, and it asks again later.
4. **Gas leak:** MQ-2 slider up. GAS LEAK after 2 s, valve shut, fan left alone.
5. **Heat:** DHT22 to 33 °C turns the cooling fan on; DHT22 to 60 °C raises the HEAT ALARM.
6. **Self-test:** hold the button for 2 s (siren, ring, LEDs, fan, valve).
7. **Dashboard:** open the IoT gateway link shown in the Serial log.

![Simulation running](media/simulation-running.png)

## Hardware

### Bill of materials (DFRobot price list, $83.95 of the $100 limit)

| Part | SKU | Price |
|---|---|---:|
| FireBeetle 2 ESP32-E | DFR0654 | $8.90 |
| Gravity: Analog CO Sensor (MQ-7) | SEN0132 | $9.85 |
| Gravity: Analog Gas Sensor (MQ-2) | SEN0127 | $6.90 |
| Gravity: C4001 24 GHz mmWave Presence Sensor | SEN0610 | $12.90 |
| DHT22 temperature and humidity sensor | SEN0137 | $8.90 |
| Gravity: I2C OLED 128x64 (SSD1306) | DFR0486 | $14.90 |
| WS2812 RGB LED ring | DFR0888-24 | $11.90 |
| Gravity: Digital 5A Relay | DFR0473 | $3.90 |
| Gravity: DC Fan Module | DFR0332 | $3.90 |
| Gravity: Digital Buzzer | DFR0032 | $1.90 |
| **Total** | | **$83.95** |

Basic components: green and red LEDs, two 220 Ω resistors, one push button, wires.

### Wiring (from `simulation/diagram.json`)

| Module pin | FireBeetle pin | GPIO | Firmware constant |
|---|---|---:|---|
| MQ-7 AOUT | A0 | 36 | `CO_PIN` |
| MQ-2 AOUT | A1 | 39 | `GAS_PIN` |
| OLED SDA / C4001 SDA | SDA | 21 | `SDA_PIN` |
| OLED SCL / C4001 SCL | SCL | 22 | `SCL_PIN` |
| DHT22 data | 4 | 4 | `DHT_PIN` |
| LED ring DIN | SCK | 18 | `RING_PIN` |
| Fan module SIG | D2 | 25 | `FAN_PIN` |
| Buzzer + | 26 | 26 | `BUZZER_PIN` |
| Relay SIG (gas valve) | D7 | 13 | `VALVE_PIN` |
| Button (other leg to GND) | D6 | 14 | `BUTTON_PIN` (internal pull-up) |
| Green FAN LED (via 220 Ω) | 19 | 19 | `FAN_LED_PIN` |
| Red ALARM LED (via 220 Ω) | D9 | 2 | `ALARM_LED_PIN` |

Power in the simulation: MQ-7, MQ-2 and C4001 on VCC (5 V rail); OLED, DHT22, ring, relay and fan on 3V3; all grounds shared. I2C addresses: OLED 0x3C, C4001 0x2A.

![Circuit](media/circuit.png)

## Repository layout

```text
GenGuard/
├── README.md                              Project overview, UL 2034 dose model, BOM, wiring & build notes
├── .gitignore                             OS, IDE, Arduino/PlatformIO build & oversized media ignores
├── firmware/
│   └── GenGuard/
│       └── GenGuard.ino                   Final Velxio-verified ESP32 Arduino sketch (DEMO_MODE 1 / 0)
├── simulation/                            Velxio / Wokwi export
│   ├── sketch.ino                         Simulation sketch synchronized with firmware/GenGuard/GenGuard.ino
│   ├── diagram.json                       Complete circuit schematic & pin-to-pin wiring netlist
│   ├── libraries.txt                      7 required Arduino / Wokwi libraries
│   └── wokwi-project.txt                  Velxio simulation metadata
├── media/
│   ├── thumbnail.png                      Project hero thumbnail
│   ├── GenGuard_Intro.mp4                 Short intro & overview video (1.3 MB)
│   ├── circuit.png                        Full Velxio hardware wiring diagram capture
│   └── simulation-running.png             Live running simulation & dashboard capture
└── docs/
    ├── hackathon-entry.md                 Final Velxio × DFRobot Hackathon entry write-up
    ├── architecture_and_proposal.md       System block diagram, state machine, UL 2034 math & Nigerian context
    ├── wiring_and_bom.md                  Detailed $83.95 DFRobot BOM with SKUs, pin map & power budget
    ├── bench_build_guide.md               Real-hardware transition guide (dividers, power, calibration, tests)
    ├── pitch_and_qa.md                    Elevator pitch, deck outline & technical Q&A
    ├── demo_video_script.md               110-second demo narration & shot script
    └── judge_review_and_checklist.md      Pre-submission engineering & judging rubric review
```

### Building the firmware

- Board: **FireBeetle 2 ESP32-E** (ESP32 Arduino core 2.x or 3.x; the buzzer code supports both).
- Libraries (see `simulation/libraries.txt`): Adafruit SSD1306, Adafruit GFX, Adafruit BusIO, Adafruit NeoPixel, DHT sensor library, Adafruit Unified Sensor, DFRobot_C4001.
- `DEMO_MODE 1` = Velxio demo; `DEMO_MODE 0` = real hardware. It is the only setting to change.

## Moving to the real bench

- **`DEMO_MODE 0`:** real-time CO clock, 3-minute sensor warm-up, 6-minute silence, radar in presence mode (detects a person lying still).
- **Analog levels:** the MQ boards run on 5 V, so each analog output goes through a 10 kΩ / 20 kΩ divider to stay under 3.3 V at the ESP32. The firmware already undoes it (`SENSOR_DIVIDER = 1.5`).
- **Power:** the DC fan and the LED ring need more current than the 3V3 pin should supply; run them (and the relay, if its module needs 5 V) from the 5 V rail or a separate 5 V 2 A supply with a shared ground. Add a Li-ion battery so GenGuard keeps working when the power fails and the generator stops.
- **Calibration:** use the MQ-7 datasheet Rs/R0 curve, correct for temperature and humidity with the DHT22, check against a reference CO meter, and add the MQ-7 heater cycle.
- **Gas valve:** a normally-closed, LPG-rated 12 V solenoid valve switched by the relay, with a flyback diode. No power = no gas.
- **LED ring:** the simulation and firmware use 16 LEDs. If the real ring has a different count (the price-list SKU is DFR0888-24), set `RING_LEDS` to match. The ring's DOUT wire to D11 in the simulation is not needed.
- **GPIO 2 is a boot pin:** wire the red LED pin → resistor → LED → GND (as here) and check the board starts from cold.
- **Testing:** test with real CO and LPG sources in a safe, ventilated setup before anyone relies on it.

## Credits

- Built from Velxio's **"Air-safety alarm"** gallery example; the **"time to contact"** idea comes from **"Radar distance warning"**, applied to CO exposure.
- AI-assisted tools (ChatGPT, Codex, Claude) were used for development, debugging and documentation.

**Author:** Oluwatobi Ademosu, Embedded Systems Engineer
