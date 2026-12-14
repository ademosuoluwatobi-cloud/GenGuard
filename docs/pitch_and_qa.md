# GenGuard: Pitch, Deck Outline & Judges' Technical Q&A

## 1. 30-Second Elevator Pitch

> Every night across Nigeria, families run petrol generators near their homes — and carbon monoxide kills people silently in their sleep, while leaking LPG cylinders cause preventable kitchen fires. **GenGuard** is an \$83.95 DFRobot-based bedroom safety guard that integrates CO exposure against UL 2034 response times, starts an exhaust fan early with a live countdown, uses 24 GHz mmWave radar to escalate when a sleeping person doesn't respond, and shuts a fail-safe LPG valve without sparking a fan. Everything runs offline on a FireBeetle 2 ESP32-E, with a read-only Wi-Fi dashboard for visibility.

---

## 2. Optional 7-Slide Pitch Deck Outline (If Sharing / Presenting Later)

1. **Title & Hook:** *GenGuard — Bedroom CO & LPG Guard* | Silent overnight generator CO poisoning + domestic LPG leaks in Nigeria.
2. **Why Basic Detectors Fail:** Single-threshold CO alarms cry wolf or ring too late; PIR misses sleeping people; switching a fan during an LPG leak is an ignition hazard.
3. **How GenGuard Works:** UL 2034 dose integrator + ETA countdown → 25% pre-alarm fan → latched alarm → C4001 mmWave no-response escalation → spark-free LPG fail-safe shutoff.
4. **Hardware & BOM (\$83.95 / \$100):** FireBeetle 2 ESP32-E + 9 DFRobot Gravity/compatible modules; ADC1 pin safety, 3.3 V I2C protection, 5 V 2 A power budget.
5. **Real-Bench Engineering:** `DEMO_MODE 0`, 10k/20k dividers, 48 h MQ burn-in + MOSFET heater-cycling path, DHT22 climate bounds, NC solenoid valve placement, 85 dBA siren verification.
6. **Live Demo Highlights:** Screenshot of Velxio circuit + Serial self-test + IoT Gateway dashboard.
7. **8-Week Build Plan & Path Forward:** Milestones (Day 7 parts photo → Week 4 WIP → Week 8 working unit & guide) → v2 electrochemical CO cell & SMS escalation.

---

## 3. Anticipated Judges' Questions & Defensible Answers

### Judge: Rockets Xia (DFRobot — *"It can be built"*)

**Q1: Both the Gravity MQ-7 (`SEN0132`) and MQ-2 (`SEN0127`) are 5 V analog boards. Won't they damage the 3.3 V ESP32 ADC pins on a real bench?**
> Yes, if connected directly. On the real bench, each MQ analog output passes through a 10 kΩ / 20 kΩ voltage divider (scaling 5.0 V max down to 3.33 V max, safely inside the ESP32 ADC window). Switching `#define DEMO_MODE 0` sets `SENSOR_DIVIDER = 1.5f` so firmware restores the exact 5 V scale automatically. Both inputs use ADC1 (`IO36`, `IO39`) so readings keep working while Wi-Fi is active.

**Q2: The Hanwei MQ-7 datasheet specifies cycling the heater between 5 V (60 s) and 1.4 V (90 s), but the Gravity `SEN0132` board runs the heater continuously at 5 V. How do you handle that?**
> We document that explicitly rather than pretending the stock board cycles on its own. Stage 1 of the bench build does a 48-hour burn-in and calibrates the stock `SEN0132` curve against a handheld reference CO meter. Stage 2 adds one low-side logic-level N-MOSFET (a free basic component) driven by a spare ESP32 PWM pin (`IO19`) to alternate 5 V for 60 s and ~1.4 V RMS for 90 s and sample at the end of the low phase.

**Q3: Can the FireBeetle 2 ESP32-E power two MQ heaters, the C4001 radar, the 24-LED WS2812 ring, the relay, and the DC fan over a single USB port?**
> Not reliably from a 500 mA laptop USB port — peak load is ~1.1 A (two MQ heaters ~360 mA, ESP32 Wi-Fi TX up to 260 mA, WS2812-24 capped at brightness 40/255 ~220 mA, C4001 ~100 mA, fan ~120 mA, relay ~75 mA). On the real bench we power the 5 V rail from a regulated **5 V / 2 A supply** (backed by a 5 V pass-through power bank for Nigerian blackouts) with common ground. The OLED, C4001, and DHT22 run off the FireBeetle's regulated 3.3 V pin (~170 mA peak) so I2C pull-ups stay at 3.3 V.

**Q4: Why did you choose the Gravity DC Fan Module (`DFR0332`) instead of a bare DC motor, and why a standard relay (`DFR0473`) instead of a latching relay?**
> A bare DC motor cannot be driven directly from an ESP32 GPIO without an external transistor and flyback diode; `DFR0332` has an onboard driver stage and accepts a 3.3 V signal directly. For the gas valve, a latching relay is unsafe because a power cut or controller crash leaves the valve stuck open; `DFR0473` (3.3 V logic compatible, 2.8–5.5 V) is driven HIGH to hold a normally-closed LPG solenoid open, so any fault or blackout shuts the gas off automatically.

**Q5: Your code uses `RING_LEDS = 16` in Velxio, but the DFRobot part (`DFR0888-24`) has 24 LEDs.**
> Handled directly in `genguard.ino`: `const int RING_LEDS = DEMO_MODE ? 16 : 24;`. The bar-graph math (`ceilf(dose * RING_LEDS)`) scales automatically to 24 LEDs when `DEMO_MODE 0` is compiled, and `setBrightness(40)` keeps peak current safe even with 24 LEDs.

**Q6: Why didn't you apply a temperature/humidity correction formula to the MQ-7 ppm reading using the DHT22?**
> Applying an unverified datasheet polynomial downward on a life-safety sensor risks suppressing a real CO alarm (a late alarm is far worse than a slightly early one). Instead, GenGuard uses the DHT22 safely: it shows live bedroom climate, logs climate alongside every alarm event for calibration, warns when conditions leave the MQ datasheet range (-20..50 °C or ≥95% RH), and freezes MQ-2 baseline drift tracking during rapid humidity swings (>5% RH vs 5-minute average).

---

### Judge: David Montero (Velxio — *"It works"*, *"The idea"*, *"It is clear"*)

**Q7: You built from two gallery examples. What is genuinely original here?**
> We openly credit *Air-safety alarm* and *Radar distance warning*. What GenGuard adds is a cohesive real-world safety architecture: (1) a UL 2034 log-interpolated time-weighted dose integrator with exponential decay and live ETA countdown, (2) mmWave presence-driven alarm escalation for sleeping occupants, (3) dual-hazard separation where LPG leaks close a fail-safe valve while locking out fan switching to avoid ignition sparks, (4) humidity-guarded baseline learning with DHT22 datasheet bounds checking, (5) full fault monitoring across all four sensors, and (6) a read-only local HTTP dashboard built to work behind the Velxio IoT gateway without ever blocking offline alarms.

**Q8: Why can't the user reset the alarm from the Wi-Fi dashboard?**
> By design. A remote "reset" button lets someone silence a bedroom CO alarm from another room or phone without checking on the people inside. Requiring a physical press on the unit forces human verification in the room, and clearing the latch still requires CO to drop below 30 ppm.

**Q9: Does the `DEMO_MODE` shortcut cheat the simulation?**
> No. Every state transition, hysteresis band, debounce timer, I2C read, fault check, and dose integration step runs the exact same code path. `DEMO_MODE` only sets `TIME_SCALE = 60` (1 s = 1 min of CO exposure) and shortens warm-up/escalation timers so a judge can watch the full UL 2034 curve, pre-alarm fan, escalation, and reset in under two minutes.
