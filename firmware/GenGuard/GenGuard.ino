// ============================================================================
// GenGuard: CO & LPG Safety Monitor
// Generator-fume (carbon monoxide) and cooking-gas (LPG) guard for bedrooms
// Velxio x DFRobot Hackathon, November 2026 - FireBeetle 2 ESP32-E (DFR0654)
// ============================================================================
//
// Built from the Velxio gallery example "Air-safety alarm" (MQ-7, fan, latched
// alarm). It also reuses the "time to contact" idea from "Radar distance
// warning", applied to CO exposure instead of distance. AI-assisted tools
// (ChatGPT, Codex, Claude) were used for development, debugging and docs.
//
// THE PROBLEM
// Many Nigerian homes run a petrol generator at night. When it stands too
// close to the house, carbon monoxide (CO) gets in while people sleep. CO has
// no smell and no colour, and whole families have died this way. Cooking-gas
// (LPG) leaks are the second common household gas danger.
//
// WHAT GENGUARD DOES
// 1. CO alarm by DOSE, not by one threshold. Home CO alarms built to UL 2034
//    must sound within 4-15 min at 400 ppm, 10-50 min at 150 ppm and
//    60-240 min at 70 ppm, and must stay quiet at 30 ppm. GenGuard adds up
//    exposure over time and sounds at the earliest time those limits allow.
//    (Timing is INSPIRED by UL 2034. This prototype is not certified.)
// 2. Predicts the alarm ("Alarm in 4.2 min" at the current level) and starts
//    the exhaust fan early, at 25 % of the dose (pre-alarm).
// 3. Knows if someone is in the room (C4001 mmWave radar). If the alarm is
//    sounding, a person is in the room and nobody presses the button, it
//    escalates: they may be asleep or already confused by CO.
// 4. Cooking-gas leak (MQ-2): closes the gas valve through the relay and
//    does NOT switch the fan, because switching an electrical load inside a
//    gas leak can ignite it.
// 5. Room climate (DHT22): temperature, humidity and "feels like" heat
//    index on the screen and dashboard, with a "hot room" notice.
//    The exhaust fan also COOLS the room: it starts at 32 C and stops below
//    30 C (hysteresis, so it does not flicker on and off). Above 57 C, the
//    trip point of a standard fixed-temperature heat detector, GenGuard
//    treats the heat as a possible fire: HEAT ALARM, gas valve shut, and the
//    cooling fan is NOT used, because blowing air feeds a fire. (The fan
//    still runs for a CO alarm, which is the bigger danger while asleep.)
// 6. Wi-Fi dashboard (open it through the Velxio IoT gateway) with live
//    values and an event log. Everything works without Wi-Fi too.
// 7. Self-checks: unplugged MQ sensor, radar or DHT22 not answering, Wi-Fi
//    down. Faults give a yellow ring pixel, a red-LED flash and a chirp.
//
// INDICATORS
//   Green FAN LED   (GPIO 19): on whenever the exhaust fan is on (CO or
//                              cooling).
//   Red ALARM LED   (GPIO 2) : steady = CO pre-alarm, blinking = CO, gas or
//                              heat alarm (fast blink = escalated), short flash
//                              every 3 s = a sensor or radar fault, on during
//                              the self-test.
//   WS2812 ring              : dose bar (green / orange / red), blue spinner
//                              while warming up, flashing red = CO alarm
//                              (red/white = escalated), flashing orange = gas.
//   Buzzer          (GPIO 26): temporal-4 pattern for CO, temporal-3 (the
//                              fire pattern) for extreme heat, fast beeps for
//                              gas, a chirp every 10 s in pre-alarm, a short
//                              trouble chirp every 30 s for faults.
//
// HOW TO DRIVE THE DEMO
// Sliders: MQ-7 (CO ppm), MQ-2 (gas level), C4001 (move a target into the
// cone), DHT22 (temperature, humidity). Button: short press = "I am awake /
// reset", hold 2 s = self-test of siren, ring, LEDs, fan and valve.
// DEMO_MODE runs the exposure clock 60x faster: 1 s on screen = 1 min of CO.
// Try: CO slider to ~400 ppm -> pre-alarm in ~1 s, alarm in ~4 s.
//      CO slider to ~100 ppm -> "Alarm in ..." counts down, pre-alarm, alarm.
//      MQ-2 slider up        -> after 2 s: GAS LEAK, valve shut, fan frozen.
//      DHT22 to 33 C         -> cooling fan ON within 2.5 s; below 30 C off.
//      DHT22 to 60 C         -> HEAT ALARM: fire pattern, valve shut, no fan.
//
// LIBRARIES: Adafruit SSD1306 + Adafruit GFX, Adafruit NeoPixel,
// DHT sensor library (Adafruit), DFRobot_C4001. WiFi and WebServer come with
// the ESP32 core.

#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_NeoPixel.h>
#include <DHT.h>
#include "DFRobot_C4001.h"
#include <math.h>

// ============================================================================
// 1. BUILD SETTINGS: the only block to change between simulation and bench
// ============================================================================
#define DEMO_MODE 1  // 1 = Velxio demo, 0 = real hardware

// Exposure clock: how many minutes of CO exposure pass per real minute.
const float TIME_SCALE = DEMO_MODE ? 60.0f : 1.0f;
// MQ sensors must heat up before their readings mean anything.
const unsigned long WARMUP_MS = DEMO_MODE ? 5000UL : 180000UL;
// Alarm sounding + person in room + no button press for this long = escalate.
const unsigned long ESCALATE_MS = DEMO_MODE ? 15000UL : 120000UL;
// A short press during an alarm silences it for this long. If the CO is
// still there afterwards, the alarm sounds again and asks for a new press,
// like a commercial CO alarm.
const unsigned long SILENCE_MS = DEMO_MODE ? 10000UL : 360000UL;
// On the bench each MQ board runs on 5 V, so its output can reach 5 V. A
// 10k / 20k resistor divider brings it under 3.3 V for the ESP32, and this
// factor undoes the divider in code. In Velxio the sensors connect directly.
const float SENSOR_DIVIDER = DEMO_MODE ? 1.0f : 1.5f;
// Speed mode reports range (good for the demo). Presence mode also detects a
// person who is lying still, which is what a bedroom needs on the bench.
const bool RADAR_PRESENCE_MODE = !DEMO_MODE;
// A gas burner that burns badly is itself a CO source, so the gas valve is
// also closed during a CO alarm. Set to false to keep it for LPG leaks only.
const bool CLOSE_VALVE_ON_CO_ALARM = true;

const char *WIFI_SSID = "Velxio-GUEST";  // Velxio's virtual access point
const char *WIFI_PASS = "";              // on the bench: your own network

// ============================================================================
// 2. PINS (FireBeetle 2 ESP32-E, GPIO numbers)
// ============================================================================
const int CO_PIN = 36;         // A0: MQ-7 analog out. ADC1, so it works with Wi-Fi on
const int GAS_PIN = 39;        // A1: MQ-2 analog out. ADC1
const int SDA_PIN = 21;        // I2C bus: OLED (0x3C) and C4001 radar (0x2A)
const int SCL_PIN = 22;
const int DHT_PIN = 4;         // DHT22 data (3.3 V, 10k pull-up on the bench)
const int RING_PIN = 18;       // WS2812 ring data in
const int FAN_PIN = 25;        // fan module signal
const int BUZZER_PIN = 26;     // buzzer signal
const int VALVE_PIN = 13;      // relay IN. HIGH = relay on = gas valve open
const int BUTTON_PIN = 14;     // push button to GND (internal pull-up)
const int FAN_LED_PIN = 19;    // green FAN LED, through a 220-330 ohm resistor to GND
const int ALARM_LED_PIN = 2;   // red ALARM LED, through a 220-330 ohm resistor to GND
// GPIO 2 is a boot-strapping pin: it must not be pulled HIGH at reset. An LED
// and resistor from the pin to GND (active HIGH, as here) is safe; never wire
// this LED from 3.3 V into the pin. On the FireBeetle 2 ESP32-E the on-board
// LED is on the same pin, so it lights together with the red LED.
const int RING_LEDS = 16;

// ============================================================================
// 3. ALARM SETTINGS
// ============================================================================
const float CO_DOSE_START_PPM = 70;   // below this, no alarm dose builds up
const float CO_LOW_ON_PPM = 30;       // "LOW CO" notice (never an alarm)
const float CO_LOW_OFF_PPM = 25;      // hysteresis: notice clears below this
const float PREALARM_ON = 0.25f;      // 25 % of the dose: fan on, chirp
const float PREALARM_OFF = 0.15f;     // hysteresis: pre-alarm clears below 15 %
const float DOSE_HALF_LIFE_MIN = 30;  // in clean air the dose fades by half in 30 min
const float DOSE_MAX = 1.5f;          // cap, so a long exposure clears in reasonable time

// Gas leak: the MQ-2 voltage rises above the clean-air baseline that is
// learned during warm-up. A rise is used instead of a fixed voltage because
// every MQ-2 has a different clean-air reading.
const int GAS_ALARM_RISE_MV = 600;
const int GAS_CLEAR_RISE_MV = 300;          // hysteresis: reset allowed below this
const int GAS_DRIFT_MAX_RISE_MV = 150;      // baseline follows drift only below this
const unsigned long GAS_CONFIRM_MS = 2000;  // rise must last 2 s (no false alarms)
const int GAS_BASELINE_MAX_MV = 1500;       // a higher baseline means gas at start-up

const int FAULT_LOW_MV = 30;  // an unplugged sensor reads close to 0 V

// Room climate (DHT22). It informs; it never raises the CO or gas alarm.
const unsigned long DHT_PERIOD_MS = 2500;  // DHT22 needs at least 2 s between reads
const int DHT_FAIL_LIMIT = 3;              // 3 bad reads in a row = fault
const float HOT_ROOM_ON_C = 40;            // heat index ("feels like") notice on
const float HOT_ROOM_OFF_C = 38;           // hysteresis: notice clears below this
const float FAN_TEMP_ON_C = 32;            // room temperature: cooling fan on
const float FAN_TEMP_OFF_C = 30;           // hysteresis: cooling fan off below this
const float HEAT_ALARM_ON_C = 57;          // fixed-temperature heat detector point
const float HEAT_ALARM_OFF_C = 50;         // hysteresis: heat alarm clears below this
// The heat-index formula (Rothfusz) is only meant for normal weather. Above
// 50 C it gives nonsense (328 C at 80 C), so there "feels like" = air temp.
const float HEAT_INDEX_MAX_C = 50;

// ============================================================================
// 4. OBJECTS AND STATE
// ============================================================================
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
Adafruit_NeoPixel ring(RING_LEDS, RING_PIN, NEO_GRB + NEO_KHZ800);
DFRobot_C4001_I2C radar(&Wire, DEVICE_ADDR_0);
DHT dht(DHT_PIN, DHT22);
WebServer server(80);

enum CoState { CO_WARMUP, CO_CLEAR, CO_LOW, CO_PREALARM, CO_ALARM };
CoState coState = CO_WARMUP;

// CO
float coPpm = 0;     // CO level now
float dose = 0;      // 0 = none, 1 = alarm point
float etaMin = -1;   // minutes of exposure left before the alarm, -1 = not heading there
int coMv = 0;

// Gas
int gasMv = 0;
float gasBaseMv = 0;
int gasRiseMv = 0;
bool gasAlarm = false;

// Climate
float tempC = NAN, humidity = NAN, heatIndexC = NAN;
bool hotRoom = false;
bool coolingFan = false;  // the room is hot enough to want the fan
bool heatAlarm = false;   // extreme heat: possible fire

// Room
int people = 0;
float personRange = 0;

// Health
bool coFault = false, gasFault = false, dhtFault = false;
bool radarOk = false, oledOk = false;

// Alarm handling and outputs
bool acknowledged = false;  // someone pressed the button during this CO alarm
bool escalated = false;
bool fanOn = false, valveOpen = false, serverStarted = false;
unsigned long alarmStartMs = 0, gasHighSinceMs = 0, testUntilMs = 0;
unsigned long coSilencedUntilMs = 0, gasSilencedUntilMs = 0, heatSilencedUntilMs = 0;

// Event log: the last 12 events, shown on Serial and on the dashboard.
const int LOG_N = 12;
String eventLog[LOG_N];
int logCount = 0;

void logEvent(const String &msg) {
  String line = "[" + String(millis() / 1000) + " s] " + msg;
  eventLog[logCount % LOG_N] = line;
  logCount++;
  Serial.println(line);
}

bool anyFault() { return coFault || gasFault || dhtFault || !radarOk; }

// ============================================================================
// 5. SENSORS
// ============================================================================
// Average 8 readings to smooth ADC noise.
int readMv(int pin) {
  long sum = 0;
  for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(pin);
  return sum / 8;
}

// MQ-7 voltage to ppm. This is the curve of Velxio's MQ-7 model: 0.1 V in
// clean air, +2.8 V per 1000 ppm. A real MQ-7 needs its datasheet curve
// (Rs/R0 on a log-log scale), temperature/humidity correction and a
// calibration against a reference CO meter before it can be trusted.
float coPpmFromMv(int mv) {
  float v = mv * SENSOR_DIVIDER / 1000.0f;
  return max(0.0f, (v - 0.1f) / 2.8f * 1000.0f);
}

// Minutes of exposure at this CO level before the alarm must sound. It uses
// the earliest time UL 2034 allows at 70, 150 and 400 ppm and joins those
// points smoothly (log scale) for the levels in between:
//   70 ppm -> 60 min, 150 ppm -> 10 min, 400 ppm and above -> 4 min.
const float NEVER = 1e9;
float minutesToAlarmAt(float ppm) {
  if (ppm < CO_DOSE_START_PPM) return NEVER;
  if (ppm >= 400) return 4;
  if (ppm >= 150) return 10.0f * powf(4.0f / 10.0f, (ppm - 150) / 250.0f);
  return 60.0f * powf(10.0f / 60.0f, (ppm - 70) / 80.0f);
}

// Read the MQ-7 and add this step's share of the dose.
// dtMin = minutes of exposure that passed since the last call.
void updateCo(float dtMin) {
  coMv = readMv(CO_PIN);
  coFault = coMv < FAULT_LOW_MV;
  coPpm = coFault ? 0 : coPpmFromMv(coMv);
  if (coState == CO_WARMUP) return;  // readings are not valid yet

  float t = minutesToAlarmAt(coPpm);
  if (t >= NEVER) {
    dose *= powf(0.5f, dtMin / DOSE_HALF_LIFE_MIN);  // clean-ish air: fade
    etaMin = -1;
  } else {
    dose += dtMin / t;  // at a steady level, dose reaches 1 after t minutes
    etaMin = max(0.0f, (1.0f - dose) * t);
  }
  dose = constrain(dose, 0.0f, DOSE_MAX);
}

// Read the MQ-2 and decide on the gas-leak alarm.
void updateGas(unsigned long now) {
  static long baseSum = 0;
  static int baseCount = 0;
  gasMv = readMv(GAS_PIN);
  gasFault = gasMv < FAULT_LOW_MV;

  if (coState == CO_WARMUP) {  // learn the clean-air baseline while warming up
    if (!gasFault) {
      baseSum += gasMv;
      baseCount++;
      gasBaseMv = (float)baseSum / baseCount;
    }
    return;
  }
  gasRiseMv = gasMv - (int)gasBaseMv;

  if (gasAlarm) return;  // latched: only the button resets it (section 7)

  if (!gasFault && gasRiseMv >= GAS_ALARM_RISE_MV) {
    if (gasHighSinceMs == 0) gasHighSinceMs = now;
    if (now - gasHighSinceMs >= GAS_CONFIRM_MS) {
      gasAlarm = true;
      gasHighSinceMs = 0;  // the next leak needs its own 2 s confirmation
      gasSilencedUntilMs = 0;
      logEvent("GAS LEAK +" + String(gasRiseMv) + " mV: valve shut, fan not switched");
    }
  } else {
    gasHighSinceMs = 0;
    // Follow slow sensor drift, but only in clean air.
    if (!gasFault && gasRiseMv < GAS_DRIFT_MAX_RISE_MV) gasBaseMv += (gasMv - gasBaseMv) * 0.001f;
  }
}

// Read the DHT22 every 2.5 s. Three bad reads in a row = fault.
// Also decides the cooling fan and the extreme-heat alarm. Without a valid
// reading neither is asked for: a broken sensor must not start the fan or
// raise a heat alarm, and it shows as a fault instead.
void updateClimate(unsigned long now) {
  static unsigned long lastMs = 0;
  static int failCount = 0;
  if (now - lastMs < DHT_PERIOD_MS) return;
  lastMs = now;

  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (isnan(t) || isnan(h)) {
    if (failCount < DHT_FAIL_LIMIT) failCount++;
    if (failCount >= DHT_FAIL_LIMIT) {
      dhtFault = true;
      tempC = humidity = heatIndexC = NAN;
      hotRoom = false;
      if (coolingFan) logEvent("cooling fan released: no temperature reading");
      if (heatAlarm) logEvent("heat alarm cleared: no temperature reading");
      coolingFan = false;
      heatAlarm = false;
    }
    return;
  }
  failCount = 0;
  dhtFault = false;
  tempC = t;
  humidity = h;
  heatIndexC = t <= HEAT_INDEX_MAX_C ? dht.computeHeatIndex(t, h, false) : t;

  bool wasHot = hotRoom;
  hotRoom = heatIndexC >= HOT_ROOM_ON_C || (hotRoom && heatIndexC > HOT_ROOM_OFF_C);
  if (hotRoom != wasHot)
    logEvent(hotRoom ? "HOT ROOM: feels like " + String((int)heatIndexC) + " C" : "room temperature OK");

  // Extreme heat first: it overrules the cooling fan.
  bool wasHeat = heatAlarm;
  heatAlarm = t >= HEAT_ALARM_ON_C || (heatAlarm && t > HEAT_ALARM_OFF_C);
  if (heatAlarm != wasHeat) {
    if (heatAlarm) heatSilencedUntilMs = 0;
    logEvent(heatAlarm ? "HEAT ALARM " + String(t, 1) + " C: possible fire, no cooling fan"
                       : "heat alarm cleared at " + String(t, 1) + " C");
  }

  // Cooling fan by air temperature, with hysteresis.
  bool wasCooling = coolingFan;
  coolingFan = !heatAlarm && (t >= FAN_TEMP_ON_C || (coolingFan && t > FAN_TEMP_OFF_C));
  if (coolingFan != wasCooling)
    logEvent(coolingFan ? "room " + String(t, 1) + " C: cooling fan requested"
                        : "room " + String(t, 1) + " C: cooling fan released");
}

bool startRadar() {
  if (!radar.begin()) return false;
  radar.setSensorMode(RADAR_PRESENCE_MODE ? eExitMode : eSpeedMode);
  return true;
}

// Who is in the room. If the radar is missing, retry every 10 s and keep
// working without it (the CO and gas alarms never depend on the radar).
void readRadar(unsigned long now) {
  static unsigned long lastRetryMs = 0;
  if (!radarOk) {
    people = 0;
    personRange = 0;
    if (now - lastRetryMs > 10000) {
      lastRetryMs = now;
      radarOk = startRadar();
    }
    return;
  }
  if (RADAR_PRESENCE_MODE) {
    people = radar.motionDetection() ? 1 : 0;
    personRange = 0;  // presence mode gives no distance
  } else {
    people = radar.getTargetNumber();
    personRange = people > 0 ? radar.getTargetRange() : 0;
  }
}

// ============================================================================
// 6. CO STATE MACHINE
//    WARMUP -> CLEAR <-> LOW CO <-> PRE-ALARM -> ALARM (latched)
//    The alarm only ends when a person presses the button AND the air is clear.
// ============================================================================
// Log every fault when it appears and when it clears.
void logFaultChanges() {
  static bool lastCo = false, lastGas = false, lastDht = false, lastRadar = true;
  if (coFault != lastCo) logEvent(coFault ? "FAULT: CO sensor reads 0 V" : "CO sensor OK");
  if (gasFault != lastGas) logEvent(gasFault ? "FAULT: gas sensor reads 0 V" : "gas sensor OK");
  if (dhtFault != lastDht) logEvent(dhtFault ? "FAULT: DHT22 not answering" : "DHT22 OK");
  if (radarOk != lastRadar) logEvent(radarOk ? "radar OK" : "FAULT: radar not found");
  lastCo = coFault;
  lastGas = gasFault;
  lastDht = dhtFault;
  lastRadar = radarOk;
}

void updateCoState(unsigned long now) {
  CoState before = coState;
  switch (coState) {
    case CO_WARMUP:
      if (now >= WARMUP_MS) {
        coState = CO_CLEAR;
        if (gasBaseMv > GAS_BASELINE_MAX_MV) {
          gasBaseMv = GAS_BASELINE_MAX_MV;
          logEvent("gas baseline high at start-up: check the air");
        }
        logEvent("sensors ready, gas baseline " + String((int)gasBaseMv) + " mV");
      }
      break;

    case CO_CLEAR:
    case CO_LOW:
    case CO_PREALARM:
      if (dose >= 1.0f) {
        coState = CO_ALARM;
        alarmStartMs = now;
        acknowledged = false;
        escalated = false;
        coSilencedUntilMs = 0;
      } else if (dose >= PREALARM_ON || (coState == CO_PREALARM && dose > PREALARM_OFF)) {
        coState = CO_PREALARM;
      } else if (coPpm >= CO_LOW_ON_PPM || (coState != CO_CLEAR && coPpm > CO_LOW_OFF_PPM)) {
        coState = CO_LOW;
      } else {
        coState = CO_CLEAR;
      }
      break;

    case CO_ALARM:
      // Latched. If the silence ran out and CO is still there, ask again:
      // the person who pressed may have gone back to sleep.
      if (acknowledged && now >= coSilencedUntilMs && coPpm >= CO_LOW_ON_PPM) {
        acknowledged = false;
        alarmStartMs = now;
        logEvent("CO still " + String((int)coPpm) + " ppm: alarm sounding again");
      }
      // Escalate if a person stays in the room and does not respond.
      if (!escalated && !acknowledged && people > 0 && now - alarmStartMs > ESCALATE_MS) {
        escalated = true;
        logEvent("ESCALATED: person in room is not responding");
      }
      break;
  }
  if (coState != before) {
    static const char *names[] = {"warm-up", "clear", "low", "PRE-ALARM", "ALARM"};
    logEvent(String("CO ") + names[coState] + " at " + String((int)coPpm) + " ppm, dose " +
             String((int)(min(dose, 1.0f) * 100)) + " %");
  }
}

// ============================================================================
// 7. BUTTON: short press = "I am awake" / reset, hold 2 s = self-test
// ============================================================================
int readButton(unsigned long now) {  // 0 = nothing, 1 = short, 2 = long
  static bool lastRaw = HIGH, stable = HIGH, longSent = false;
  static unsigned long changedMs = 0, pressedMs = 0;
  bool raw = digitalRead(BUTTON_PIN);
  if (raw != lastRaw) {
    lastRaw = raw;
    changedMs = now;
  }
  if (now - changedMs < 30) return 0;  // 30 ms debounce
  if (raw != stable) {
    stable = raw;
    if (stable == LOW) {
      pressedMs = now;
      longSent = false;
    } else if (!longSent) {
      return 1;  // released before 2 s
    }
  }
  if (stable == LOW && !longSent && now - pressedMs > 2000) {
    longSent = true;
    return 2;
  }
  return 0;
}

void handleButton(unsigned long now) {
  int b = readButton(now);
  if (b == 2) {
    testUntilMs = now + 3000;
    logEvent("self-test: siren, ring, red+green LEDs, fan, valve");
    return;
  }
  if (b != 1) return;

  bool handled = false;
  if (heatAlarm) {  // not latched: it ends by itself when the room cools
    heatSilencedUntilMs = now + SILENCE_MS;
    logEvent("heat alarm silenced, still " + String(tempC, 1) + " C");
    handled = true;
  }
  if (gasAlarm) {
    if (gasRiseMv < GAS_CLEAR_RISE_MV) {
      gasAlarm = false;
      gasSilencedUntilMs = 0;
      logEvent("gas alarm reset by button");
    } else {
      gasSilencedUntilMs = now + SILENCE_MS;
      logEvent("gas alarm silenced, gas still present");
    }
    handled = true;
  }
  if (coState == CO_ALARM) {
    if (coPpm < CO_LOW_ON_PPM) {
      coState = CO_CLEAR;
      dose = 0;
      etaMin = -1;
      acknowledged = false;
      escalated = false;
      coSilencedUntilMs = 0;
      logEvent("CO alarm reset, air is clear");
    } else {
      acknowledged = true;
      escalated = false;
      coSilencedUntilMs = now + SILENCE_MS;
      logEvent("CO alarm acknowledged, CO still " + String((int)coPpm) + " ppm");
    }
    handled = true;
  }
  if (!handled && coState == CO_PREALARM) {
    coSilencedUntilMs = now + SILENCE_MS;
    logEvent("pre-alarm chirp silenced");
  }
}

// ============================================================================
// 8. OUTPUTS: fan, gas valve, buzzer, LED ring, indicator LEDs
// ============================================================================
bool coWantsFan() { return coState == CO_PREALARM || coState == CO_ALARM; }

// Why the fan is in its present state (for the log, OLED and dashboard).
const char *fanReason(unsigned long now) {
  if (!fanOn) return "off";
  if (now < testUntilMs) return "test";
  if (coWantsFan()) return "CO";
  if (coolingFan) return "cooling";
  return "held";  // a gas leak froze it on: it is not switched inside a leak
}

void updateFanAndValve(unsigned long now) {
  static bool loggedFan = false, loggedValve = false;
  bool testing = now < testUntilMs;

  // Fan: on for CO (pre-alarm and alarm) and for cooling a hot room. CO
  // always wins, so a CO alarm runs the fan even during a heat alarm.
  // During a gas leak it is never switched, on or off, because a switching
  // contact can spark.
  bool wantFan = testing || coWantsFan() || coolingFan;
  if (!gasAlarm && wantFan != fanOn) {
    fanOn = wantFan;
    digitalWrite(FAN_PIN, fanOn ? HIGH : LOW);
  }
  if (!testing && fanOn != loggedFan) {  // the self-test is not logged as a change
    loggedFan = fanOn;
    logEvent(fanOn ? String("exhaust fan ON (") + fanReason(now) + ")" : String("exhaust fan off"));
  }

  // Gas valve: fail-safe. The relay must be powered to keep the valve open,
  // so a gas leak, a warm-up, a CO alarm, a possible fire or a dead
  // controller all leave it closed.
  bool coWantsClosed = CLOSE_VALVE_ON_CO_ALARM && coState == CO_ALARM;
  bool wantOpen = !testing && !gasAlarm && !heatAlarm && !coWantsClosed && coState != CO_WARMUP;
  if (wantOpen != valveOpen) {
    valveOpen = wantOpen;
    digitalWrite(VALVE_PIN, valveOpen ? HIGH : LOW);
  }
  if (!testing && valveOpen != loggedValve) {
    loggedValve = valveOpen;
    logEvent(valveOpen ? "gas valve open" : "gas valve CLOSED");
  }
}

// Buzzer through the ESP32 LEDC PWM. The pin is attached ONCE in setup and
// then only the tone changes. (Arduino tone()/noTone() re-attach the pin on
// every beep, which floods the log with "ledc: GPIO 26 is not usable".)
// Works on ESP32 Arduino core 2.x (channel API) and 3.x (pin API).
#ifndef ESP_ARDUINO_VERSION_MAJOR
#define ESP_ARDUINO_VERSION_MAJOR 2
#endif
const int BUZZER_CH = 0;  // LEDC channel, core 2.x only (the ring uses RMT, not LEDC)

void buzzerWrite(int freq) {  // 0 = silent
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWriteTone(BUZZER_PIN, freq);
#else
  ledcWriteTone(BUZZER_CH, freq);
#endif
}

void buzzerBegin() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(BUZZER_PIN, 2000, 10);
#else
  ledcSetup(BUZZER_CH, 2000, 10);
  ledcAttachPin(BUZZER_PIN, BUZZER_CH);
#endif
  buzzerWrite(0);
}

bool buzzOn = false;
int buzzFreq = 0;
void setBuzz(bool on, int freq) {  // only touch the buzzer when something changes
  if (on == buzzOn && (!on || freq == buzzFreq)) return;
  buzzOn = on;
  buzzFreq = freq;
  buzzerWrite(on ? freq : 0);
}

// The standard CO alarm sound ("temporal 4"): 4 short beeps, then a pause.
bool t4(unsigned long now, unsigned long pauseMs) {
  unsigned long p = now % (800 + pauseMs);
  return p < 800 && (p / 100) % 2 == 0;
}

// The standard fire alarm sound ("temporal 3"): three 0.5 s beeps, 1.5 s pause.
bool t3(unsigned long now) {
  unsigned long p = now % 4000;
  return p < 2500 && (p / 500) % 2 == 0;
}

void updateBuzzer(unsigned long now) {
  bool coSilenced = now < coSilencedUntilMs;
  bool gasSilenced = now < gasSilencedUntilMs;
  bool heatSilenced = now < heatSilencedUntilMs;
  if (now < testUntilMs) setBuzz(t4(now, 0), 3000);
  else if (coState == CO_ALARM && escalated) setBuzz(t4(now, 0), 3000);       // no pause
  else if (heatAlarm && !heatSilenced) setBuzz(t3(now), 3200);                // fire pattern
  else if (gasAlarm && !gasSilenced) setBuzz((now / 250) % 2 == 0, 3400);     // fast beeps
  else if (coState == CO_ALARM && !coSilenced) setBuzz(t4(now, 5000), 3000);  // temporal 4
  else if (coState == CO_PREALARM && !coSilenced) setBuzz(now % 10000 < 60, 2500);  // chirp
  else if (anyFault() && coState != CO_WARMUP) setBuzz(now % 30000 < 40, 2000);     // trouble
  else setBuzz(false, 0);
}

// Ring: a bar that fills with the CO dose, flashing colours for alarms.
void updateRing(unsigned long now) {
  static unsigned long lastMs = 0;
  if (now - lastMs < 100) return;
  lastMs = now;
  bool blink = (now / 250) % 2 == 0;
  ring.clear();
  if (now < testUntilMs) {
    for (int i = 0; i < RING_LEDS; i++) ring.setPixelColor(i, ring.Color(255, 255, 255));
  } else if (gasAlarm) {
    for (int i = 0; i < RING_LEDS; i++)
      ring.setPixelColor(i, blink ? ring.Color(255, 90, 0) : 0);  // orange
  } else if (heatAlarm && coState != CO_ALARM) {
    for (int i = 0; i < RING_LEDS; i++)  // red and orange, chasing
      ring.setPixelColor(i, (i + now / 150) % 2 ? ring.Color(255, 0, 0) : ring.Color(255, 90, 0));
  } else if (coState == CO_ALARM) {
    for (int i = 0; i < RING_LEDS; i++) {
      uint32_t alt = (escalated && i % 2) ? ring.Color(255, 255, 255) : ring.Color(255, 0, 0);
      ring.setPixelColor(i, blink ? alt : 0);
    }
  } else if (coState == CO_WARMUP) {
    ring.setPixelColor((now / 100) % RING_LEDS, ring.Color(0, 0, 255));  // blue spinner
  } else {
    int lit = max(1, (int)ceilf(dose * RING_LEDS));
    uint32_t c = dose < PREALARM_ON ? ring.Color(0, 200, 0)
               : dose < 0.6f        ? ring.Color(255, 140, 0)
                                    : ring.Color(255, 0, 0);
    for (int i = 0; i < lit && i < RING_LEDS; i++) ring.setPixelColor(i, c);
    if (coolingFan && lit < RING_LEDS) ring.setPixelColor(RING_LEDS - 2, ring.Color(0, 120, 255));  // cooling
    if (anyFault()) ring.setPixelColor(RING_LEDS - 1, ring.Color(255, 200, 0));  // yellow
  }
  ring.show();
}

// Green FAN LED follows the real fan output. Red ALARM LED shows how serious
// things are, so the room can be read at a glance in the dark.
void updateLeds(unsigned long now) {
  digitalWrite(FAN_LED_PIN, fanOn ? HIGH : LOW);

  bool red;
  if (now < testUntilMs) red = true;
  else if (coState == CO_ALARM && escalated) red = (now / 125) % 2 == 0;  // fast blink
  else if (gasAlarm || heatAlarm || coState == CO_ALARM) red = (now / 250) % 2 == 0;  // blink
  else if (coState == CO_PREALARM) red = true;                            // steady
  else if (coState != CO_WARMUP && anyFault()) red = now % 3000 < 80;     // short flash
  else red = false;
  digitalWrite(ALARM_LED_PIN, red ? HIGH : LOW);
}

// ============================================================================
// 9. SCREEN AND MESSAGES (shared by the OLED, Serial and the dashboard)
// ============================================================================
const char *stateName(unsigned long now) {
  if (now < testUntilMs) return "TEST";
  if (gasAlarm) return "GAS LEAK";
  if (coState == CO_ALARM) return "CO ALARM";
  if (heatAlarm) return "HEAT ALARM";
  switch (coState) {
    case CO_WARMUP: return "WARM-UP";
    case CO_PREALARM: return "PRE-ALARM";
    case CO_LOW: return "LOW CO";
    default: return (coFault || gasFault) ? "FAULT" : "ALL CLEAR";
  }
}

// One line of advice, 21 characters at most (OLED width).
String messageLine(unsigned long now) {
  if (coState == CO_WARMUP) {
    unsigned long left = now < WARMUP_MS ? (WARMUP_MS - now) / 1000 + 1 : 0;
    return "Sensors heating " + String(left) + " s";
  }
  if (gasAlarm) return "Valve shut. Air out";
  if (coState == CO_ALARM) {
    if (escalated) return "NO RESPONSE IN ROOM";
    if (acknowledged) return "Get out. Fresh air";
    return "Press button if awake";
  }
  if (heatAlarm) return "Fire? " + String(tempC, 0) + "C. Get out";
  if (coFault) return "FAULT: CO sensor";
  if (gasFault) return "FAULT: gas sensor";
  if (etaMin >= 0) return "Alarm in " + String(etaMin, 1) + " min";
  if (coolingFan) return "Cooling fan: " + String(tempC, 1) + "C";
  if (hotRoom) return "Hot room: feels " + String((int)heatIndexC) + "C";
  if (dhtFault) return "FAULT: temp sensor";
  return "Gas " + String(gasRiseMv >= 0 ? "+" : "") + String(gasRiseMv) + " mV";
}

String roomLine() {
  if (!radarOk) return "Radar offline";
  if (people == 0) return "Room empty";
  if (personRange > 0) return "Person at " + String(personRange, 1) + " m";
  return "Person in room";
}

String climateLine() {
  if (dhtFault) return "Climate: no reading";
  if (isnan(tempC)) return "Climate: waiting";
  return "Room " + String(tempC, 1) + "C " + String((int)humidity) + "% RH";
}

void drawOled(unsigned long now) {
  if (!oledOk) return;
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.print("GENGUARD");
  oled.setCursor(DEMO_MODE ? 80 : 98, 0);
  oled.print(DEMO_MODE ? "DEMO x60" : (WiFi.status() == WL_CONNECTED ? "WiFi" : ""));
  oled.setTextSize(2);
  oled.setCursor(0, 11);
  oled.print(stateName(now));
  oled.setTextSize(1);
  oled.setCursor(0, 31);
  oled.printf("CO %d ppm dose %d%%", (int)coPpm, (int)(min(dose, 1.0f) * 100));
  oled.setCursor(0, 42);
  oled.print(messageLine(now));
  oled.setCursor(0, 53);
  // The last line takes turns: who is in the room, then the room climate.
  oled.print((now / 3000) % 2 == 0 ? roomLine() : climateLine());
  oled.display();
}

// ============================================================================
// 10. WI-FI DASHBOARD
// The page fetches "api" (a relative path) so it also works behind the
// Velxio IoT gateway, which serves the board under its own URL prefix.
// Reset is only possible with the physical button: someone must be there.
// ============================================================================
const char PAGE[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>GenGuard</title>
<style>body{font-family:sans-serif;background:#111;color:#eee;margin:16px;max-width:520px}
.card{background:#222;padding:12px;border-radius:8px;margin:10px 0}#st{font-size:2em;font-weight:bold}
td{padding:3px 10px 3px 0}pre{white-space:pre-wrap;margin:0}small{color:#999}</style></head><body>
<h2>GenGuard: CO &amp; LPG Safety Monitor</h2>
<div class="card"><div id="st">...</div><div id="msg"></div></div>
<div class="card"><table>
<tr><td>CO</td><td id="co"></td></tr><tr><td>Dose to alarm</td><td id="dose"></td></tr>
<tr><td>Alarm in</td><td id="eta"></td></tr><tr><td>Gas rise</td><td id="gas"></td></tr>
<tr><td>Room</td><td id="room"></td></tr><tr><td>Temperature</td><td id="temp"></td></tr>
<tr><td>Humidity</td><td id="hum"></td></tr><tr><td>Feels like</td><td id="hi"></td></tr>
<tr><td>Exhaust fan</td><td id="fan"></td></tr><tr><td>Gas valve</td><td id="valve"></td></tr>
<tr><td>Faults</td><td id="faults"></td></tr>
</table></div><div class="card"><b>Events</b> <small>(newest first)</small><pre id="log"></pre></div>
<small>Prototype, not a certified CO or gas alarm.</small>
<script>
const $=id=>document.getElementById(id);
const C={'ALL CLEAR':'#4caf50','LOW CO':'#cddc39','PRE-ALARM':'#ff9800','CO ALARM':'#f44336',
'GAS LEAK':'#f44336','HEAT ALARM':'#f44336','WARM-UP':'#42a5f5','TEST':'#ba68c8','FAULT':'#ffc107'};
const n=(v,u)=>v===null?'--':v+u;
async function u(){try{const d=await (await fetch('api')).json();
$('st').textContent=d.state;$('st').style.color=C[d.state]||'#eee';$('msg').textContent=d.msg;
$('co').textContent=d.co_ppm+' ppm';$('dose').textContent=d.dose_pct+' %';
$('eta').textContent=d.eta_min<0?'not heading to alarm':d.eta_min+' min';
$('gas').textContent=d.gas_rise_mv+' mV above clean air';$('room').textContent=d.room;
$('temp').textContent=n(d.temp_c,' °C');$('hum').textContent=n(d.humidity,' %');
$('hi').textContent=n(d.heat_index_c,' °C')+(d.hot_room?' (HOT)':'');
$('fan').textContent=d.fan?'ON ('+d.fan_reason+')':'off';$('valve').textContent=d.valve_open?'open':'CLOSED';
$('faults').textContent=d.faults||'none';$('log').textContent=d.log.join('\n');
}catch(e){$('st').textContent='no connection';$('st').style.color='#999';}}
setInterval(u,1000);u();
</script></body></html>)HTML";

// A JSON string with quotes and backslashes escaped.
String jsonStr(const String &s) {
  String o = "\"";
  for (unsigned int i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') {
      o += '\\';
      o += c;
    } else if ((unsigned char)c < 0x20) {
      o += ' ';
    } else {
      o += c;
    }
  }
  return o + "\"";
}

// A JSON number, or null when there is no reading (NaN is not valid JSON).
String jsonNum(float v, int decimals) { return isnan(v) ? String("null") : String(v, decimals); }

void handleRoot() { server.send_P(200, "text/html", PAGE); }

void handleApi() {
  unsigned long now = millis();
  String faults = "";
  if (coFault) faults += "CO sensor, ";
  if (gasFault) faults += "gas sensor, ";
  if (dhtFault) faults += "DHT22, ";
  if (!radarOk) faults += "radar, ";
  if (faults.length() > 0) faults.remove(faults.length() - 2);

  String j = "{";
  j += "\"state\":" + jsonStr(stateName(now)) + ",";
  j += "\"msg\":" + jsonStr(messageLine(now)) + ",";
  j += "\"co_ppm\":" + String((int)coPpm) + ",";
  j += "\"dose_pct\":" + String((int)(min(dose, 1.0f) * 100)) + ",";
  j += "\"eta_min\":" + String(etaMin, 1) + ",";
  j += "\"gas_rise_mv\":" + String(gasRiseMv) + ",";
  j += "\"room\":" + jsonStr(roomLine()) + ",";
  j += "\"people\":" + String(people) + ",";
  j += "\"temp_c\":" + jsonNum(tempC, 1) + ",";
  j += "\"humidity\":" + jsonNum(humidity, 0) + ",";
  j += "\"heat_index_c\":" + jsonNum(heatIndexC, 1) + ",";
  j += "\"hot_room\":" + String(hotRoom ? "true" : "false") + ",";
  j += "\"heat_alarm\":" + String(heatAlarm ? "true" : "false") + ",";
  j += "\"fan\":" + String(fanOn ? "true" : "false") + ",";
  j += "\"fan_reason\":" + jsonStr(fanReason(now)) + ",";
  j += "\"valve_open\":" + String(valveOpen ? "true" : "false") + ",";
  j += "\"escalated\":" + String(escalated ? "true" : "false") + ",";
  j += "\"faults\":" + jsonStr(faults) + ",";
  j += "\"log\":[";
  int n = min(logCount, LOG_N);
  for (int i = 0; i < n; i++) {  // newest first
    int idx = (logCount - 1 - i) % LOG_N;
    j += jsonStr(eventLog[idx]);
    if (i < n - 1) j += ",";
  }
  j += "]}";
  server.send(200, "application/json", j);
}

// Start the web server once Wi-Fi is up, and log when Wi-Fi drops or comes
// back. The board keeps working without it.
void updateWifi() {
  static bool wasConnected = false;
  bool connected = WiFi.status() == WL_CONNECTED;
  if (connected != wasConnected) {
    wasConnected = connected;
    if (connected && serverStarted) logEvent("Wi-Fi back");
    if (!connected) logEvent("Wi-Fi down: alarms keep working");
  }
  if (!connected) return;
  if (!serverStarted) {
    server.begin();
    serverStarted = true;
    logEvent("dashboard ready at http://" + WiFi.localIP().toString());
  }
  server.handleClient();
}

// ============================================================================
// 11. SETUP AND LOOP
// ============================================================================
void setup() {
  Serial.begin(115200);

  // Outputs to a safe state first: fan off, valve closed, LEDs off.
  pinMode(FAN_PIN, OUTPUT);
  pinMode(VALVE_PIN, OUTPUT);
  pinMode(FAN_LED_PIN, OUTPUT);
  pinMode(ALARM_LED_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  digitalWrite(FAN_PIN, LOW);
  digitalWrite(VALVE_PIN, LOW);  // valve stays closed until the gas sensor is ready
  digitalWrite(FAN_LED_PIN, LOW);
  digitalWrite(ALARM_LED_PIN, LOW);

  buzzerBegin();  // attach the buzzer PWM once

  ring.begin();
  ring.setBrightness(40);  // limits current: 16 LEDs at full white would draw ~1 A
  ring.show();

  // Lamp test: both indicator LEDs light for a moment at power-up.
  digitalWrite(FAN_LED_PIN, HIGH);
  digitalWrite(ALARM_LED_PIN, HIGH);
  delay(300);
  digitalWrite(FAN_LED_PIN, LOW);
  digitalWrite(ALARM_LED_PIN, LOW);

  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(400000);  // fast I2C: the OLED redraws in a few ms
  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  if (oledOk) oled.setTextColor(SSD1306_WHITE);
  radarOk = startRadar();
  dht.begin();

  // Boot self-test: every module reports OK or FAULT.
  Serial.println();
  Serial.println("=== GenGuard self-test ===");
  Serial.printf("OLED        %s\n", oledOk ? "OK" : "FAULT");
  Serial.printf("C4001 radar %s\n", radarOk ? "OK" : "FAULT (retrying every 10 s)");
  int co = readMv(CO_PIN), gas = readMv(GAS_PIN);
  Serial.printf("MQ-7 CO     %d mV %s\n", co, co < FAULT_LOW_MV ? "FAULT" : "OK");
  Serial.printf("MQ-2 gas    %d mV %s\n", gas, gas < FAULT_LOW_MV ? "FAULT" : "OK");
  Serial.println("DHT22       first reading in 2.5 s");
  Serial.printf("LEDs        green GPIO %d, red GPIO %d, buzzer GPIO %d\n", FAN_LED_PIN,
                ALARM_LED_PIN, BUZZER_PIN);
  Serial.printf("Mode        %s\n", DEMO_MODE ? "DEMO (exposure clock x60)" : "REAL TIME");
  Serial.println("==========================");

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);  // non-blocking: alarms do not wait for Wi-Fi
  server.on("/", handleRoot);
  server.on("/api", handleApi);

  logEvent("started, sensors warming up");
}

void loop() {
  unsigned long now = millis();
  static unsigned long lastSampleMs = 0, lastDrawMs = 0, lastPrintMs = 0;

  // Sensors and decisions, 5 times a second.
  if (now - lastSampleMs >= 200) {
    float dtMin = (now - lastSampleMs) / 60000.0f * TIME_SCALE;
    lastSampleMs = now;
    updateCo(dtMin);
    updateGas(now);
    readRadar(now);
    updateCoState(now);
    logFaultChanges();
  }
  updateClimate(now);  // keeps its own 2.5 s pace

  handleButton(now);
  updateFanAndValve(now);
  updateBuzzer(now);
  updateRing(now);
  updateLeds(now);

  if (now - lastDrawMs >= 250) {
    lastDrawMs = now;
    drawOled(now);
  }

  // One status line every 2 s, so the Serial monitor reads like a log.
  if (now - lastPrintMs >= 2000) {
    lastPrintMs = now;
    String climate = isnan(tempC) ? String("--") : String(tempC, 1) + "C " + String((int)humidity) + "%";
    Serial.printf("%-9s | CO %4d ppm | dose %3d%% | %s | gas %+5d mV | %s | %s | fan %s | valve %s\n",
                  stateName(now), (int)coPpm, (int)(min(dose, 1.0f) * 100),
                  messageLine(now).c_str(), gasRiseMv, roomLine().c_str(), climate.c_str(),
                  fanReason(now), valveOpen ? "open" : "SHUT");
  }

  updateWifi();
}
