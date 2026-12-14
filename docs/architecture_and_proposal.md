# GenGuard: System Architecture & Technical Proposal

## 1. Executive Summary

**GenGuard** is an offline-first bedroom safety monitor designed around two leading household gas hazards in Nigeria: **carbon monoxide (CO)** infiltration from overnight petrol generators and **liquefied petroleum gas (LPG)** leaks from domestic cooking cylinders.

Built on a **DFRobot FireBeetle 2 ESP32-E** and nine DFRobot Gravity/compatible modules (**$83.95 total**, well under the $100 prize cap), GenGuard moves beyond basic single-threshold sensor demos in four concrete engineering ways:
1. **UL 2034 time-weighted CO dose integration** with live time-to-alarm prediction (`Alarm in X.X min`) and early exhaust-fan pre-alarm at 25% dose.
2. **mmWave occupancy-aware escalation** (`C4001`) that detects when a person remains in the room during an unacknowledged alarm and escalates to a continuous siren and high-contrast strobe.
3. **Ignition-safe LPG response** (`MQ-2` + fail-safe `DFR0473` relay) that cuts gas supply while deliberately forbidding any fan relay/motor switching during a flammable gas leak.
4. **Climate-aware sensor hygiene** (`DHT22`) that validates MQ datasheet operating bounds and freezes automatic gas-baseline tracking during rapid humidity swings.

---

## 2. Problem Statement (Verified Nigerian Context)

- **Widespread overnight petrol generator use:** Because of unreliable grid supply, surveys estimate **25% to 60% of Nigerian households** rely on private petrol/diesel generators (National Bureau of Statistics 2018/19 GHS-Panel reported 24.6% household ownership nationwide and 34.4% in urban areas; later sector estimates cite 40–60% reliance and roughly 22 million small petrol generators). To prevent theft or rain damage, families frequently run generators on verandas, in corridors, or near bedroom windows at night.
- **Silent overnight CO fatalities:** Carbon monoxide is colourless and odourless, binding to haemoglobin ~200× more strongly than oxygen and causing confusion and unconsciousness before victims realize they are in danger. Nigerian medical literature (e.g. *South African Family Practice*, 2014; University of Benin Teaching Hospital case reports, PubMed `25167600`) and national press routinely report entire families dying overnight from generator fumes, yet household CO alarms remain rare.
- **Growing domestic LPG hazard:** As Nigerian households shift toward LPG cooking cylinders (NBS 2024 Residential Energy Demand-Side Survey), faulty regulators, worn hoses, and unventilated kitchens have led to recurring residential gas leaks and explosions (e.g. Abuja residential risk studies, 2026; *Punch*, Jan 2025).
- **Why hobbyist "threshold + fan" detectors fall short:**
  - Triggering a CO alarm at a single ppm threshold either causes constant nuisance alarms (causing users to unplug the device) or sounds far too late during rapid spikes.
  - Turning on a non-explosion-proof exhaust fan when LPG is detected can **ignite the gas** via a switch spark or brushed motor commutator.
  - A standard buzzer with no occupancy awareness cannot tell whether a room is empty or whether a sleeping occupant is incapacitated.

---

## 3. System Architecture

### 3.1 Hardware Block Diagram

```mermaid
flowchart LR
  subgraph SENSORS["Inputs (Sensors & User)"]
    MQ7["MQ-7 CO Sensor (SEN0132)<br/>ADC1 IO36 (5V + 10k/20k div)"]
    MQ2["MQ-2 LPG Sensor (SEN0127)<br/>ADC1 IO39 (5V + 10k/20k div)"]
    C4001["C4001 24GHz mmWave (SEN0610)<br/>I2C 0x2A (3.3V)"]
    DHT["DHT22 Temp & RH (SEN0137)<br/>GPIO 4 (3.3V)"]
    BTN["Pushbutton (ACK/Reset/Test)<br/>GPIO 14 (INPUT_PULLUP)"]
  end

  MCU["FireBeetle 2 ESP32-E (DFR0654)<br/>UL 2034 Dose Integrator<br/>Latched Safety State Machine<br/>Non-blocking Local HTTP Server"]

  subgraph OUTPUTS["Outputs (Fail-Safe & Local UI)"]
    OLED["SSD1306 128x64 OLED (DFR0486)<br/>I2C 0x3C (3.3V)"]
    RING["WS2812 RGB Ring (DFR0888-24)<br/>GPIO 18 (brightness 40/255)"]
    BUZZ["Digital Buzzer (DFR0032)<br/>GPIO 26 (T4 / Escalated / LPG)"]
    FAN["DC Fan Module (DFR0332)<br/>GPIO 25 (CO only; frozen on LPG)"]
    RELAY["5A Relay (DFR0473)<br/>GPIO 13 (Fail-safe: HIGH = open)"]
    LEDS["FAN (IO17) & ALARM (IO23) LEDs"]
    DASH["Wi-Fi Dashboard (Read-Only)<br/>Velxio IoT Gateway / LAN"]
  end

  MQ7 --> MCU
  MQ2 --> MCU
  C4001 --> MCU
  DHT --> MCU
  BTN --> MCU

  MCU --> OLED
  MCU --> RING
  MCU --> BUZZ
  MCU --> FAN
  MCU --> RELAY
  MCU --> LEDS
  MCU -. "Optional Wi-Fi" .-> DASH
```

### 3.2 CO Safety State Machine

```mermaid
stateDiagram-v2
  [*] --> CO_WARMUP : Power on (valve CLOSED)
  CO_WARMUP --> CO_CLEAR : Warm-up complete (baseline learned, valve OPEN)

  CO_CLEAR --> CO_LOW : CO >= 30 ppm
  CO_LOW --> CO_CLEAR : CO <= 25 ppm

  CO_CLEAR --> CO_PREALARM : dose >= 25%
  CO_LOW --> CO_PREALARM : dose >= 25%
  CO_PREALARM --> CO_LOW : dose <= 15% and CO > 25 ppm
  CO_PREALARM --> CO_CLEAR : dose <= 15% and CO <= 25 ppm

  CO_PREALARM --> CO_ALARM : dose >= 100% (LATCHED)
  CO_CLEAR --> CO_ALARM : dose >= 100% (LATCHED)
  CO_LOW --> CO_ALARM : dose >= 100% (LATCHED)

  state CO_ALARM {
    [*] --> Active
    Active --> Escalated : Person in room & unacknowledged > ESCALATE_MS
    Active --> Acknowledged : Short button press (CO >= 30 ppm, hush SILENCE_MS)
    Escalated --> Acknowledged : Short button press (CO >= 30 ppm, hush SILENCE_MS)
  }

  CO_ALARM --> CO_CLEAR : Short button press AND CO < 30 ppm (dose = 0)
```

---

## 4. Core Engineering Algorithms

### 4.1 UL 2034 Time-Weighted CO Dose & ETA Prediction
Under **UL 2034** (Standard for Single and Multiple Station Carbon Monoxide Alarms), a residential CO alarm must sound within the following exposure windows:
- **30 ppm:** Must *not* alarm for at least 30 days.
- **70 ppm:** Must alarm within **60–240 minutes**.
- **150 ppm:** Must alarm within **10–50 minutes**.
- **400 ppm:** Must alarm within **4–15 minutes**.

GenGuard targets the **earliest** (most protective) edge of each window: $(70\text{ ppm}, 60\text{ min})$, $(150\text{ ppm}, 10\text{ min})$, and $(400\text{ ppm}, 4\text{ min})$, interpolating log-linearly between points:

$$t(\text{ppm}) = \begin{cases} \infty & \text{ppm} < 70 \\ 60 \cdot (10/60)^{(\text{ppm}-70)/80} & 70 \le \text{ppm} < 150 \\ 10 \cdot (4/10)^{(\text{ppm}-150)/250} & 150 \le \text{ppm} < 400 \\ 4 & \text{ppm} \ge 400 \end{cases}$$

Every 200 ms ($\Delta t$ in exposure minutes, scaled by `TIME_SCALE`):
- If $t(\text{ppm}) < \infty$:
  $$\text{dose} \leftarrow \min\!\left(1.5,\; \text{dose} + \frac{\Delta t}{t(\text{ppm})}\right), \qquad \text{ETA} = \max(0,\; (1 - \text{dose}) \cdot t(\text{ppm}))$$
- If $\text{ppm} < 70$ (cleaner air): the accumulated dose decays exponentially with a **30-minute half-life**:
  $$\text{dose} \leftarrow \text{dose} \cdot 0.5^{\Delta t / 30}$$

**Why this matters:**
- At any constant concentration (e.g. 150 ppm), `dose` hits `1.0` at *exactly* $t(\text{ppm})$ (10.0 min) while cleanly handling fluctuating concentrations (e.g. wind blowing generator fumes intermittently through a window).
- At `dose >= 0.25` (25%), GenGuard enters `PRE-ALARM`, starts the exhaust fan early, and displays `Alarm in X.X min` so occupants can act before carboxyhaemoglobin builds up.

### 4.2 LPG Leak Detection & Ignition-Safe Interlock
- **Baseline-referenced rise:** Because every MQ-2 module has a different clean-air voltage, GenGuard averages clean air during warm-up (`gasBaseMv`, capped at 1500 mV so booting in an active leak cannot hide the leak) and triggers on a sustained rise $\ge 600\text{ mV}$ lasting $\ge 2\text{ s}$.
- **Humidity-guarded drift tracking:** In clean air (`gasRiseMv < 150 mV`), `gasBaseMv` slowly tracks aging/drift *only* when the DHT22 shows humidity is within $\pm 5\text{ \%RH}$ of its 5-minute moving average (`rhSlow`). A sudden shower/steam/rainstorm humidity spike will not corrupt the baseline.
- **No-spark fan lock:** When `gasAlarm` is active, `updateFanAndValve()` refuses to change `fanOn` (neither turning it ON nor OFF), preventing switch-contact arcing inside a flammable LPG cloud, while immediately de-energizing `VALVE_PIN` to shut the fail-safe solenoid valve.

### 4.3 Non-Blocking Offline-First Design & Graceful Degradation
- **No blocking loops:** `WiFi.begin()` runs asynchronously; `server.handleClient()` only runs when connected. If Wi-Fi drops or never connects, sampling (5 Hz), OLED redraw (4 Hz), LED ring (10 Hz), buzzer, fan, and relay continue uninterrupted.
- **Physical-only reset:** The HTTP dashboard (`/api` JSON + HTML UI) is strictly **read-only**. Alarms can only be acknowledged or reset via the physical pushbutton, guaranteeing someone is physically present to check the room.
- **Independent fault handling:** Unplugging MQ-7 (`< 30 mV`), MQ-2 (`< 30 mV`), DHT22 (3 consecutive NaN reads), or C4001 (I2C miss, auto-retried every 10 s) raises a logged fault, amber ring marker, blinking red LED, and 30 s trouble chirp without disabling healthy sensors.

---

## 5. Limitations & Mitigations

| Limitation | Mitigation in GenGuard |
| --- | --- |
| **MQ-7 requires 5 V / 1.4 V heater cycling** for best CO selectivity; stock `SEN0132` uses constant 5 V | Documented openly in bench notes; Stage 1 calibrates against a reference CO meter, Stage 2 adds a single basic N-MOSFET PWM heater cycle |
| **MQ sensors drift with temperature & humidity** | DHT22 monitors datasheet bounds (-20..50 °C, <95% RH), warns users when out of range, freezes MQ-2 baseline tracking during humidity swings, and never lowers CO readings without lab calibration |
| **Power blackouts when generator stops** | 5 V pass-through power bank / UPS keeps 5 V MQ heaters and alarm active after the generator shuts off; relay is fail-safe closed on full power loss |
| **Prototype is not UL 2034 certified** | Stated clearly in code comments, form answers, and bench docs; intended as an open-source prototype and stepping stone toward electrochemical CO sensing |

---

## 6. Future Development & Commercialization Path

1. **Electrochemical CO cell (v2 hardware):** Replace the heated MQ-7 with a low-power electrochemical CO sensor (e.g. DFRobot Gravity Factory-Calibrated CO sensor) to cut heater current by >95%, achieve multi-year battery backup, and meet real certification accuracy.
2. **Whole-house / neighbour escalation:** Add ESP-NOW or GSM/SMS alert (SIM800L/A7670) when `escalated == true` (person unresponsive in room) to wake a family member in another room or call an emergency contact.
3. **Local assembly & affordability:** Target a sub-\$35 mass-manufactured BOM for Nigerian households, student hostels, and small clinics running nightly backup generators.
