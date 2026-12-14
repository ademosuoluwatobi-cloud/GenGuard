# Wiring, Bill of Materials (BOM) and Component Justification

All active boards and modules in GenGuard come directly from the official **Velxio x DFRobot Hackathon** price list (prices frozen as of 2026-11-13). Passive and basic components (button, indicator LEDs, 220 Ω LED resistors, 10 kΩ / 20 kΩ voltage-divider resistors, breadboard, jumper wires, 5 V power supply) are free under hackathon rules and do not count toward the $100 cap.

---

## 1. Official DFRobot Bill of Materials ($83.95 / $100.00)

| # | DFRobot Product | SKU | Qty | Unit Price | Velxio Part Equivalent | Role in GenGuard |
| :-: | --- | --- | :-: | --: | --- | --- |
| 1 | [FireBeetle 2 ESP32-E](https://www.dfrobot.com/product-2195.html) | `DFR0654` | 1 | $8.90 | FireBeetle 2 ESP32-E | Main dual-core Wi-Fi MCU; runs UL 2034 dose integrator, state machine, I2C peripherals, and local HTTP dashboard |
| 2 | [Gravity: I2C OLED 128x64 display (SSD1306)](https://www.dfrobot.com/product-1576.html) | `DFR0486` | 1 | $14.90 | `ssd1306-i2c-4pin` | Local bedroom status screen: state, CO ppm, dose %, ETA countdown, climate, and room presence |
| 3 | [Gravity: C4001 24 GHz mmWave Presence Sensor](https://www.dfrobot.com/product-2795.html) | `SEN0610` | 1 | $12.90 | C4001 mmWave | Detects whether a person is in the bedroom (including static/sleeping presence on the bench) to drive unacknowledged-alarm escalation |
| 4 | [WS2812 RGB LED ring](https://www.dfrobot.com/product-2542.html) | `DFR0888-24` | 1 | $11.90 | `led-ring` | Across-the-room visual CO dose gauge (green → amber → red) and high-contrast alarm strobe (red, red/white escalated, orange LPG) |
| 5 | [Gravity: Analog CO Sensor (MQ-7)](https://www.dfrobot.com/product-686.html) | `SEN0132` | 1 | $9.85 | MQ-7 CO sensor | Detects carbon monoxide from petrol generators; feeds the time-weighted UL 2034 dose model |
| 6 | [DHT22 temperature and humidity sensor](https://www.dfrobot.com/product-1102.html) | `SEN0137` | 1 | $8.90 | `dht22` | Monitors bedroom temperature/humidity, flags out-of-datasheet conditions for MQ sensors, and freezes MQ-2 baseline drift during humidity swings |
| 7 | [Gravity: Analog Gas Sensor (MQ-2)](https://www.dfrobot.com/product-681.html) | `SEN0127` | 1 | $6.90 | `gas-sensor` / `grove-gas-mq2` | Detects LPG (propane/butane) cooking-gas leaks via baseline-referenced rise detection with 2 s confirmation |
| 8 | [Gravity: Digital 5A Relay](https://www.dfrobot.com/product-1572.html) | `DFR0473` | 1 | $3.90 | `relay` / `grove-relay` | Fail-safe LPG shutoff valve driver (energized to stay open; loss of power or gas leak de-energizes and shuts valve); 3.3 V logic compatible |
| 9 | [Gravity: DC Fan Module](https://www.dfrobot.com/product-1227.html) | `DFR0332` | 1 | $3.90 | `grove-mini-fan` | Pre-alarm and CO-alarm exhaust ventilation demonstrator; built-in driver stage allows direct 3.3 V GPIO control; never toggled during LPG leaks |
| 10 | [Gravity: Digital Buzzer](https://www.dfrobot.com/product-84.html) | `DFR0032` | 1 | $1.90 | `buzzer` / `grove-buzzer` | Audible alarm: temporal-4 CO pattern (3000 Hz), escalated non-stop T4, fast LPG beeps (3400 Hz), pre-alarm and fault chirps |
| | **DFRobot Prize Total** | | **10** | **$83.95** | | **$16.05 headroom** (can cover breadboard/wires/supply per prize rules) |

### Basic Components (Free under Hackathon Rules, Not Counted Toward $100)

| Component | Qty | Purpose |
| --- | :-: | --- |
| Tactile pushbutton (NO) | 1 | Local physical acknowledge / reset (short press) and self-test (2 s hold) |
| 5 mm Green LED + 220 Ω resistor | 1 | Dedicated `FAN` running indicator |
| 5 mm Red LED + 220 Ω resistor | 1 | Dedicated `ALARM` / fault status indicator |
| 10 kΩ (×2) and 20 kΩ (×2) 1% metal-film resistors | 4 | Real-bench 2/3 voltage dividers on MQ-7 and MQ-2 analog outputs (5 V max → 3.33 V max for ESP32 ADC) |
| Breadboard + male-to-female / male-to-male jumper wires | 1 set | Bench assembly |
| 5 V ≥ 2 A regulated USB-C/DC power supply (+ pass-through power bank for blackout backup) | 1 | Powers ESP32, MQ heaters, C4001, LED ring, fan, and relay without brownouts |
| *Optional bench upgrade:* Logic-level N-MOSFET (e.g. IRLZ44N / AO3400) + 10 kΩ pulldown | 1 | PWM 5 V / 1.4 V heater cycling for MQ-7 on the bench |

---

## 2. Complete FireBeetle 2 ESP32-E Pin Map

Pins were chosen specifically to avoid ESP32-E pitfalls:
- **ADC1 only (`IO36`, `IO39`)** for both analog sensors: ESP32's ADC2 cannot be used reliably while Wi-Fi is active.
- **No boot-strapping pins (`IO0`, `IO2`, `IO12`, `IO15`)** used for sensors or actuators that could prevent booting or glitch at reset.
- **No `IO1` / `IO3`** (reserved for USB-UART serial monitor) and **no `IO16`** (marked NC on the 16 MB FireBeetle 2 ESP32-E revision `DFR1139`).

| FireBeetle Label | GPIO | Direction / Bus | Connected Part | Power Rail (Bench) | Rationale |
| --- | :-: | --- | --- | --- | --- |
| `A0` | `IO36` | Analog In (ADC1_CH0) | Gravity MQ-7 (`A`) via 10k/20k divider | Sensor on `5 V` | ADC1 works alongside Wi-Fi; input-only pin |
| `A1` | `IO39` | Analog In (ADC1_CH3) | Gravity MQ-2 (`A`) via 10k/20k divider | Sensor on `5 V` | ADC1 works alongside Wi-Fi; input-only pin |
| `SDA` | `IO21` | I2C Data (400 kHz) | OLED (`0x3C`) + C4001 Radar (`0x2A`) | Both on `3.3 V` | Shared hardware I2C; 3.3 V rail protects ESP32 pins |
| `SCL` | `IO22` | I2C Clock (400 kHz) | OLED (`0x3C`) + C4001 Radar (`0x2A`) | Both on `3.3 V` | Fast I2C keeps OLED refresh under ~5 ms |
| `SCK` | `IO18` | Digital Out (RMT) | WS2812 RGB Ring (`DIN`) | Ring on `5 V` | Clean GPIO with no boot conflict |
| `D2` | `IO25` | Digital Out | Gravity DC Fan Module (`SIG`) | Module on `5 V` | Built-in transistor driver on `DFR0332` |
| `D3` | `IO26` | Digital Out (PWM/tone) | Gravity Digital Buzzer (`SIG`) | Module on `3.3 V` | Drives `tone()` cleanly at 2–3.4 kHz |
| `D7` | `IO13` | Digital Out | Gravity Digital 5A Relay (`IN`) | Module on `3.3 V` or `5 V` | `DFR0473` accepts 2.8–5.5 V control; LOW = valve closed |
| `D6` | `IO14` | Digital In (`INPUT_PULLUP`) | Pushbutton to `GND` | — | Active-LOW with 30 ms software debounce |
| `D12` | `IO4` | Digital Bidirectional | DHT22 (`DATA`) | Sensor on `3.3 V` | Standard non-strapping GPIO; 10 kΩ pull-up to `3.3 V` |
| `D10` | `IO17` | Digital Out | Green `FAN` LED (via 220 Ω to `GND`) | — | ~6 mA current draw; safe on 3.3 V GPIO |
| `MOSI` | `IO23` | Digital Out | Red `ALARM` LED (via 220 Ω to `GND`) | — | ~6 mA current draw; safe on 3.3 V GPIO |

---

## 3. Power Budget (Real Bench)

Two MQ gas sensors run internal resistive heaters continuously. Powering the whole circuit from a weak PC USB port (500 mA) will cause brownouts when Wi-Fi transmits and the alarm fires. A dedicated **5 V / 2 A supply** solves this cleanly.

| Subsystem | Rail | Typical Current | Peak Current | Notes |
| --- | :-: | --: | --: | --- |
| FireBeetle 2 ESP32-E (Wi-Fi STA active) | 5 V (USB/VCC) | 120 mA | 260 mA | Brief TX spikes during HTTP/Wi-Fi beacon |
| Gravity MQ-7 CO Sensor (heater) | 5 V | ~150 mA | ~180 mA | ~350 mW heater at 5 V (less when 1.4 V cycled) |
| Gravity MQ-2 Gas Sensor (heater) | 5 V | ~160 mA | ~180 mA | ~800 mW max per Hanwei datasheet |
| Gravity C4001 mmWave Radar | 3.3 V (or 5 V) | ~90 mA | ~100 mA | Run on 3.3 V so I2C pull-ups stay at 3.3 V |
| Gravity OLED 128×64 (SSD1306) | 3.3 V | ~15 mA | ~25 mA | Mostly dark background saves current |
| DHT22 Sensor | 3.3 V | 1 mA | 2.5 mA | Negligible |
| WS2812 Ring (24 LEDs, `brightness = 40`) | 5 V | ~40 mA | ~220 mA | Full white at brightness 255 would be ~1.4 A; capped at 40/255 in firmware |
| Gravity Digital 5A Relay (`DFR0473`) | 3.3 V / 5 V | ~60 mA | ~75 mA | Energized during normal operation (valve open) |
| Gravity DC Fan Module (`DFR0332`) | 5 V | 0 mA (idle) | ~120 mA | Runs only in pre-alarm / CO alarm / self-test |
| Gravity Digital Buzzer + 2 Indicator LEDs | 3.3 V | ~10 mA | ~45 mA | Active only during alarm/test |
| **Total 3.3 V Regulator Load** | **3.3 V** | **~115 mA** | **~170 mA** | Well within FireBeetle 2's onboard LDO capacity |
| **Total 5 V System Load** | **5 V** | **~580 mA** | **~1.10 A** | **5 V 2 A supply gives ~45% safety margin** |

---

## 4. Component Selection & Trade-off Justification

Why each part was selected over other options on the DFRobot hackathon price list:

| Function | Chosen Part | Alternatives Considered | Why Chosen |
| --- | --- | --- | --- |
| **MCU** | FireBeetle 2 ESP32-E ($8.90) | DFRduino UNO R3 ($12.90), FireBeetle 2 ESP32-S3 ($19.90) | Cheaper than an UNO, adds Wi-Fi for the Velxio IoT gateway dashboard, dual ADC1 channels for analog gas sensors while Wi-Fi is on, and built-in Li-ion battery charging circuit for future power-outage backup. |
| **Occupancy** | C4001 24 GHz mmWave ($12.90) | Gravity PIR Motion Sensor ($4.90) | **Critical engineering choice:** a PIR sensor only detects moving heat signatures and stops seeing a person who is asleep or unconscious from CO poisoning. A 24 GHz mmWave radar detects micro-breathing/static presence (`eExitMode`) in a bedroom. |
| **CO + LPG Sensing** | MQ-7 ($9.85) + MQ-2 ($6.90) = $16.75 | Single MQ-9 ($7.50) | MQ-9 shares one sensing element for both CO and combustible gas, making it impossible to distinguish a generator CO leak (start exhaust fan) from an LPG cylinder leak (never switch the fan, shut the valve). Separate MQ-7 and MQ-2 keep the two safety policies cleanly decoupled. |
| **Climate** | DHT22 ($8.90) | DHT11 ($4.20), AHT20 ($3.90) | Already wired in the `Air-safety alarm` reference layout, covers -40..80 °C and 0–100% RH (needed to catch >95% RH Nigerian coastal/rainy-season humidity where MQ readings degrade), and avoids adding a third I2C device to the bus. |
| **Exhaust Fan** | Gravity DC Fan Module ($3.90) | TT DC Geared Motor ($3.50) | The bare TT motor requires an external transistor/MOSFET driver and flyback diode; the Gravity DC Fan Module has an onboard driver and connects directly to a 3.3 V GPIO pin for only $0.40 more. |
| **Gas Shutoff** | Gravity 5A Relay ($3.90) | Magnetic Latching Relay ($5.90) | **Fail-safe choice:** a latching relay holds its last state if the ESP32 loses power or crashes, which could leave gas flowing during a blackout. A standard normally-open relay driven HIGH-to-open automatically drops out and closes a normally-closed solenoid valve on power loss, reboot, or wire break. |
| **Visual Feedback** | SSD1306 OLED ($14.90) + WS2812 Ring ($11.90) | LCD1602 ($11.90) alone | An OLED is readable in a dark bedroom without glare and fits 5 lines of data (state, CO ppm, dose %, ETA, climate, room). The LED ring is readable from across the room at a glance (green/amber/red dose bar + strobe). |
