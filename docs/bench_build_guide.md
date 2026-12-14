# Real-Bench Build Guide, Validation Plan & 8-Week Roadmap

This guide covers what changes when moving GenGuard from Velxio to the real DFRobot hardware, how to wire and power it safely, how to test every subsystem, and the 8-week post-win build schedule required by the hackathon rules.

> **Safety notice:** GenGuard is an engineering prototype and educational safety demonstrator. It is **not** a UL 2034 / EN 50291 certified life-safety alarm and must not replace a certified CO detector or professional gas-fitting practices.

---

## 1. Switching Firmware from Simulation to Bench

Only one line changes in [`firmware/genguard/genguard.ino`](../firmware/genguard/genguard.ino):

```cpp
#define DEMO_MODE 0  // 0 = real hardware
```

Setting `DEMO_MODE 0` automatically configures:
- `TIME_SCALE = 1.0f` (real-time UL 2034 exposure clock: 1 minute = 1 minute)
- `WARMUP_MS = 180000UL` (3-minute sensor warm-up at boot)
- `ESCALATE_MS = 120000UL` (2 minutes of unacknowledged alarm with a person present before escalating)
- `SILENCE_MS = 360000UL` (6-minute hush window)
- `SENSOR_DIVIDER = 1.5f` (compensates for the external 10 kΩ / 20 kΩ voltage dividers)
- `RADAR_PRESENCE_MODE = true` (`eExitMode` — detects a stationary sleeping person, not just walking motion)
- `RING_LEDS = 24` (matches the physical DFRobot `DFR0888-24` ring)

Update `WIFI_SSID` and `WIFI_PASS` to your home router (or leave blank — all alarms, display, fan, and valve logic work completely offline).

---

## 2. Electrical & Hardware Changes on the Bench

### 2.1 Analog Voltage Dividers for MQ-7 and MQ-2
Both Gravity MQ modules (`SEN0132` and `SEN0127`) operate at **5 V**, so their analog output pins can approach 5 V at high gas concentrations. ESP32 ADC pins are rated to **3.3 V max**.

Place a passive 10 kΩ / 20 kΩ divider between each sensor's `A` pin and the ESP32 ADC pin:

```
MQ Sensor A (0–5.0 V) ──[ 10 kΩ ]──┬──> ESP32 IO36 (MQ-7) or IO39 (MQ-2) (0–3.33 V)
                                   │
                                [ 20 kΩ ]
                                   │
                                  GND
```

- Attenuation factor: $20 / (10 + 20) = 2/3$.
- `SENSOR_DIVIDER = 1.5f` in `DEMO_MODE 0` restores the true sensor voltage before ppm conversion.
- Using 1% metal-film resistors keeps divider error under 2%.

### 2.2 Power Supply & Power-Outage Resilience
- **Primary supply:** Use a regulated **5 V / 2 A** supply connected to the 5 V power rail (feeding FireBeetle `VCC`/USB, MQ-7, MQ-2, WS2812 ring, DC Fan Module, and optionally the relay coil), with a **common ground** across all modules.
- **3.3 V rail:** Power the **SSD1306 OLED**, **C4001 mmWave radar**, and **DHT22** from the FireBeetle's regulated `3V3` pin so I2C (`SDA`/`SCL`) and DHT22 pull-ups never drive 5 V into ESP32 GPIOs.
- **Backup power for Nigerian outages:** A petrol generator often runs out of fuel or gets switched off in the middle of the night while residual CO is still trapped indoors. Powering the 5 V rail through a **5 V pass-through UPS / power bank** (or a 12 V battery + 5 V buck converter) keeps the MQ heaters and alarm running even when mains/generator power drops. (Note: the FireBeetle's onboard 3.7 V Li-ion port backs up the MCU, OLED, radar, and buzzer, but a 5 V boost or 5 V power bank is required to keep the 5 V MQ heaters energized.)

### 2.3 MQ-7 Heater Cycling & Calibration (Two-Stage Bench Plan)
According to the Hanwei MQ-7 datasheet:
1. **Burn-in:** Pre-heat the sensor for **48 hours** before relying on readings.
2. **Heater cycling:** Accurate CO selectivity requires cycling the heater between **5.0 V for 60 s** (purge/clean) and **1.4 V for 90 s** (CO measurement, sampling at the end of the 90 s phase).
3. **DFRobot `SEN0132` hardware detail:** The stock Gravity `SEN0132` board powers the heater continuously from 5 V, which detects CO changes quickly but has higher cross-sensitivity to hydrogen/hydrocarbons.
   - **Stage 1 (initial bench verification):** Burn in for 48 hours, measure clean-air $V_0$, and compare readings side-by-side against a commercial calibrated CO meter (e.g. handheld electrochemical CO meter) in a controlled outdoor enclosure to fit the real `Rs/R0` power-law curve.
   - **Stage 2 (accuracy upgrade):** Insert a low-side logic-level N-MOSFET (basic component, e.g. AO3400/IRLZ44N) on the MQ-7 heater ground driven by a spare ESP32 PWM pin (e.g. `IO19`) at 100% duty (5.0 V) for 60 s and ~28% duty (1.4 V RMS) for 90 s, sampling CO at $t = 88\text{–}90\text{ s}$ of the low phase.
4. **DHT22 compensation policy:** The DHT22 logs temperature and humidity alongside every CO and gas event. GenGuard explicitly refuses to scale CO readings *downward* with an uncalibrated datasheet formula (a slightly early alarm is safe; a suppressed alarm is dangerous). Once bench calibration data across typical Nigerian bedroom conditions (26–36 °C, 50–90% RH) is collected, a verified lookup curve can be added.

### 2.4 C4001 mmWave Radar Placement & Tuning
- Set the onboard interface switch on `SEN0610` to **I2C** (address `0x2A`, verified not to conflict with the SSD1306 OLED at `0x3C`).
- Mount facing the bed at 1.2–1.8 m height, avoiding direct line-of-sight to ceiling fans or curtains (moving blades can cause false presence).
- In `DEMO_MODE 0`, `RADAR_PRESENCE_MODE` sets `eExitMode`, which detects stationary breathing. Use `radar.setDetectionRange(30, 500)` and tune `setKeepSensitivity()` during bench testing so a sleeping person under a sheet is reliably detected within the bedroom footprint without triggering through adjacent walls.

### 2.5 LPG Shutoff Valve & Ignition Safety
- **Demo bench:** Drive an LED or a **12 V DC normally-closed (NC) brass solenoid valve** through the `DFR0473` relay's `COM` and `NO` terminals (with a 1N4007 flyback diode across the solenoid coil). When `VALVE_PIN` is `HIGH`, the relay closes `COM–NO` and holds the valve open; on LPG alarm, warm-up, firmware freeze, or power loss, `COM–NO` opens and the spring snaps the valve shut.
- **Physical installation rule (real kitchen/home deployment):** LPG (propane/butane) is **heavier than air** and pools near the floor, whereas CO mixes almost evenly with air (slightly lighter than air, ~0.97 specific gravity). On a real installation:
  - Mount the **MQ-2 sensor** low (15–30 cm above floor, near the gas cylinder/hose).
  - Mount the **MQ-7 sensor, ESP32 enclosure, relay, and exhaust fan** high/remote from the floor (≥ 1.5 m) so relay contacts and fan brushes never sit inside a pooling LPG cloud.
  - Have a qualified gas technician fit any solenoid valve onto a real LPG supply line and leak-test with soapy water.

### 2.6 Audible Alarm Level
- UL 2034 requires at least **85 dBA at 3 m** to wake a sleeping occupant.
- Measure the Gravity Digital Buzzer (`DFR0032`) with a sound-level meter at 3 m during bench testing. If it measures below 85 dBA, drive a 95–105 dB 5 V/12 V piezo siren from `BUZZER_PIN` via a basic NPN transistor (e.g. 2N2222) — zero firmware changes needed.

---

## 3. Bench Testing & Validation Matrix

| Test ID | Subsystem | Procedure | Pass Criteria |
| :-: | --- | --- | --- |
| T1 | Boot & I2C | Power on via 5 V 2 A supply, open Serial at 115200 baud | `OLED OK`, `C4001 radar OK`, `MQ-7 OK`, `MQ-2 OK`, `DHT22 OK`; valve relay stays OFF during 3-min warm-up |
| T2 | Fault detection | Unplug MQ-7, then MQ-2, then DHT22, then C4001 one by one | Each triggers specific Serial + dashboard fault log, amber LED on ring, blinking red ALARM LED, and 30 s trouble chirp; alarms for remaining healthy sensors still work |
| T3 | UL 2034 dose math | Inject synthetic voltages into `IO36` (via potentiometer on breadboard) corresponding to 30, 70, 150, and 400 ppm (with `DEMO_MODE 1` first, then `DEMO_MODE 0` spot check) | 30 ppm: `LOW CO`, dose stays 0%; 70 ppm: alarm at 60 min; 150 ppm: alarm at 10 min; 400 ppm: alarm at 4 min; pre-alarm + fan at 25% dose |
| T4 | Radar presence & escalation | Lie still 2–3 m in front of C4001 in `eExitMode`; trigger CO alarm and do not touch button | OLED shows `Person in room`; after `ESCALATE_MS`, siren becomes continuous T4 and ring flashes red/white |
| T5 | Latched alarm & physical reset | Press button while CO still > 30 ppm; then clear CO and press again | First press silences siren for `SILENCE_MS` and clears escalation, but keeps `CO ALARM` latched; second press in clean air resets to `ALL CLEAR` |
| T6 | LPG leak & spark-free interlock | Expose MQ-2 briefly to unlit butane lighter gas (outdoors/ventilated) with fan OFF, and again with fan already ON | After 2 s rise ≥ 600 mV, relay opens (valve shuts), fast 3400 Hz beep + orange ring; **fan state does not change in either case** |
| T7 | Climate guard | Breathe warm humid air on DHT22 until RH rises > 5% quickly / crosses 95% | Humidity-swing flag freezes `gasBaseMv` drift; RH ≥ 95% logs `climate outside MQ range` without suppressing alarms |
| T8 | Offline operation | Disconnect Wi-Fi router and repeat T3 & T6 | All alarms, OLED, ring, fan, and valve behave identically with zero blocking delays |
| T9 | Power-loss fail-safe | Unplug 5 V power while valve relay is energized | Relay drops out immediately (`COM–NO` opens → NC solenoid valve closes) |
| T10 | 24-hour soak test | Run continuously for 24 h in a normal bedroom | Zero watchdog resets, zero false CO/gas alarms, stable `gasBaseMv` and heap memory |

---

## 4. 8-Week Post-Win Build Roadmap (Aligned with Hackathon Milestones)

| Week | Hackathon Milestone | Engineering Activities |
| :-: | --- | --- |
| **Week 1** | **Day ≤ 7: Photo of arrived DFRobot parts** | Inspect all 10 DFRobot modules, verify SKUs, photograph full kit, assemble 10k/20k dividers and 5 V 2 A bench rail |
| **Week 2** | Hardware integration | Wire FireBeetle 2 ESP32-E, OLED, C4001 (I2C), MQ-7, MQ-2, DHT22, WS2812-24 ring, DC fan module, relay, buzzer, button, and LEDs on breadboard; run 48-hour MQ burn-in |
| **Week 3** | Firmware bring-up & radar tuning | Flash `DEMO_MODE 0`, verify T1/T2/T8/T9, tune C4001 `eExitMode` sensitivity for a sleeping person in a real bedroom |
| **Week 4** | **Week 4: Work-in-progress build photo** | Calibrate MQ-7 against a handheld CO meter; test MQ-2 butane response and spark-free fan interlock; add MOSFET heater-cycle test if needed; send WIP photo |
| **Week 5** | Enclosure & sound check | Measure buzzer dBA at 3 m (upgrade piezo if < 85 dBA); mount sensors in a ventilated prototype enclosure separating MQ-2 (low) from electronics/relay (high) |
| **Week 6** | Full validation & 24 h soak | Execute T1–T10 test matrix, record power consumption, verify Wi-Fi dashboard on phone over local LAN, verify blackout backup via 5 V power bank |
| **Week 7** | Documentation & media | Record real-hardware demo video (CO test, LPG valve shutoff, sleeping-person radar escalation, dashboard), photograph final wiring & enclosure |
| **Week 8** | **Week ≤ 8: Final photos, video & build guide** | Publish final build guide (exact wiring changes, measured calibration curves, lessons learned) and submit to Velxio & DFRobot |
