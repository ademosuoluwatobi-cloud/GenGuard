# GenGuard Demo Video Script (Velxio Screen Recording — ~110 seconds)

A short, clean screen recording of GenGuard running in Velxio is optional on the entry form, but strongly recommended — it proves **"It works"** in under two minutes before a judge even opens the simulator.

**Recording setup:**
- Record at **1080p** (OBS Studio, Loom, or built-in OS screen recorder), audio on (clear voiceover, or clean captions if recording silently).
- Arrange the Velxio workspace so the **circuit canvas** (OLED, LED ring, fan, relay, LEDs, MQ-7, MQ-2, C4001, DHT22) and the **Serial Monitor** are both visible.
- Keep a second browser tab ready for the **IoT Gateway dashboard** (or split-screen it).
- Upload to YouTube as **Unlisted** (or Google Drive with *"Anyone with the link can view"*) and paste the link in the entry form.

---

## Scene-by-Scene Script

| Time | On-Screen Action in Velxio | Voiceover / Caption |
| --- | --- | --- |
| **0:00–0:15** | Show the full wired GenGuard circuit on the FireBeetle 2 ESP32-E. Hover briefly over MQ-7, MQ-2, C4001 radar, DHT22, OLED, WS2812 ring, DC Fan, and Relay. | *"This is GenGuard — a bedroom carbon monoxide and cooking-gas guard built for homes that run petrol generators overnight. All ten DFRobot modules come to \$83.95, under the \$100 limit."* |
| **0:15–0:28** | Press **Run**. Point to Serial Monitor boot self-test (`OLED OK`, `C4001 radar OK`, `MQ-7 OK`, `MQ-2 OK`, `DHT22 OK`). Show OLED `WARM-UP` countdown, blue spinning ring, and relay OFF (valve closed). After 5 s, show `ALL CLEAR`, room climate (`25C 50%`), and relay turning ON (valve open). | *"At boot, GenGuard self-tests every module, holds the gas valve closed during warm-up, and learns the MQ-2 clean-air baseline. Five seconds later it is ready."* |
| **0:28–0:50** | Drag **MQ-7 slider to ~400 ppm**. Watch `dose` climb (1 s = 1 min in `DEMO_MODE`). At 25% (~1 s): show `PRE-ALARM`, OLED `Alarm in 3.0 min`, exhaust fan spinning, green `FAN` LED ON, steady red `ALARM` LED. At 100% (~4 s): show latched `CO ALARM`, red flashing ring, temporal-4 buzzer, blinking red LED. | *"Instead of a single ppm threshold, GenGuard tracks CO dose against the UL 2034 response curve: 4 minutes at 400 ppm, 10 minutes at 150 ppm, 60 minutes at 70 ppm. At 25% dose it predicts the alarm time and starts the exhaust fan early. At 100%, the alarm latches."* |
| **0:50–1:12** | Place a target inside the **C4001 radar cone** (OLED shows `Person at X.X m`). Wait 15 s without touching the button. Show escalation: OLED `NO RESPONSE IN ROOM`, continuous siren, red-and-white flashing ring. Then short-press **RESET** (silences for 10 s, stays latched); drop MQ-7 below 30 ppm and press **RESET** again to return to `ALL CLEAR`. | *"Because the C4001 mmWave radar sees someone still in the room and nobody pressed the button, GenGuard escalates — they may be asleep or confused by CO. One button press acknowledges; only a physical press in clean air resets the alarm."* |
| **1:12–1:30** | Drag **MQ-2 slider up** (rise ≥ 600 mV) and hold > 2 s. Point out: OLED switches to `GAS LEAK`, relay drops OFF (valve closes), ring flashes orange, buzzer switches to fast beeps — and **the fan does not switch**. Drop MQ-2 back to clean air and press **RESET**. | *"On a cooking-gas leak, GenGuard waits 2 seconds to rule out spikes, shuts the fail-safe gas valve, and deliberately refuses to switch the fan — because a relay or motor spark can ignite LPG."* |
| **1:30–1:42** | Open the **Velxio IoT Gateway** tab showing the live GenGuard web dashboard (CO ppm, dose %, ETA, gas rise, room presence, room climate from DHT22, fan, valve, faults, and timestamped event log). Briefly push DHT22 humidity to ≥ 95% to show the `outside MQ sensor range` climate warning. | *"The ESP32 also serves a read-only Wi-Fi dashboard through Velxio's IoT gateway with live readings, DHT22 climate checks, and an event log — while keeping every alarm 100% offline-capable."* |
| **1:42–1:52** | Hold the **RESET** button for 2 s to trigger `TEST` (white ring, fan, valve check, siren for 3 s). End on the clean `ALL CLEAR` view. | *"Hold the button two seconds for a full self-test. One `DEMO_MODE` switch moves the exact same code to the real DFRobot bench. Thanks for watching!"* |
