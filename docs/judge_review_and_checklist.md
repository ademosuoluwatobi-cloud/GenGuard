# Judge Review & Final Pre-Submission Checklist

This review audits GenGuard strictly against the four equally weighted **Velxio × DFRobot Hackathon** criteria (scored 1–5 by David Montero and Rockets Xia; tie-breaker: *"It can be built"*).

---

## 1. Scoring Audit (From a Judge's Perspective)

### Criterion 1: **It works** — *"Press Run and it does what the description says."*
- **What is already verified:**
  - [`firmware/genguard/genguard.ino`](../firmware/genguard/genguard.ino) compiles with **zero errors and zero warnings** (`--warnings all`) for `esp32:esp32:dfrobot_firebeetle2_esp32e` in both `DEMO_MODE 1` (Velxio) and `DEMO_MODE 0` (real bench).
  - Relative `fetch('api')` in the HTML dashboard works behind Velxio's `/api/gateway/{client_id}/` reverse proxy as well as direct LAN IP access.
  - Non-blocking `WiFi.begin()` guarantees the simulator runs identically even if Wi-Fi takes a few seconds or is offline.
- **Critical action still required from you in Velxio before submitting:**
  - In your attached screenshot, **MQ-2, C4001, WS2812 ring, Relay, and the fan were not yet wired**, and the canvas still had the **TT DC motor** instead of the **Gravity DC Fan Module**.
  - Complete every wire and test in [`02_velxio_editor_changes.md`](../02_velxio_editor_changes.md) and press **Run** to verify all 9 behaviours live.

### Criterion 2: **It can be built** — *"Real products within the prize, and the wiring, power supply and code would work on the real bench."* *(Tie-breaker criterion)*
- **Strengths (fixes every common bench trap Rockets Xia looks for):**
  - **100% official DFRobot price-list parts**, totaling **\$83.95 / \$100.00** (leaving \$16.05 headroom for breadboard/wires/supply if needed).
  - **Swapped TT motor → Gravity DC Fan Module (`DFR0332`, \$3.90):** eliminates the "driving a bare DC motor from an ESP32 GPIO" red flag.
  - **DHT22 (`SEN0137`, \$8.90) is actively used** (no dead/unused parts inflating the BOM).
  - **5 V → 3.3 V ADC protection:** 10 kΩ / 20 kΩ dividers documented and matched by `SENSOR_DIVIDER = 1.5f` when `DEMO_MODE 0`.
  - **ADC1 only (`IO36`, `IO39`):** works while ESP32 Wi-Fi is active.
  - **Zero strapping-pin or NC-pin conflicts:** avoids `IO0`, `IO2`, `IO12`, `IO15`, `IO1`, `IO3`, and `IO16`.
  - **3.3 V I2C safety:** OLED, C4001, and DHT22 run on 3.3 V so pull-ups never put 5 V on ESP32 pins; I2C addresses (`0x3C` and `0x2A`) do not conflict.
  - **Honest power budget (~1.1 A peak):** specifies a 5 V / 2 A supply + 5 V pass-through power bank backup, and caps WS2812-24 brightness at `40/255`.
  - **Honest MQ-7 limitation:** explicitly notes the 48 h burn-in and 5 V / 1.4 V heater-cycling datasheet requirement and provides a clean 1-MOSFET bench upgrade path.
  - **Physical ring size match:** `RING_LEDS = DEMO_MODE ? 16 : 24` matches `DFR0888-24`.

### Criterion 3: **The idea** — *"A real problem, a useful device, or a clever way of doing something."*
- **Strengths:**
  - Addresses a high-impact, documented real-world problem in Nigeria (overnight generator CO deaths + residential LPG leaks).
  - Goes far beyond a generic gas alarm: UL 2034 time-weighted dose + ETA countdown + mmWave sleeping-person escalation + spark-free LPG fan interlock + fail-safe NC valve relay + physical-only reset.

### Criterion 4: **It is clear** — *"The description, the comments in the code and a tidy circuit let anyone understand and rebuild it."*
- **Strengths:**
  - Clean 11-section firmware structure with plain-English comments explaining *why*, not just *what*.
  - Entry form answers include exact "Try it:" instructions so a judge can test every feature in 60 seconds.
  - Explicit disclosure of gallery examples used (*Air-safety alarm*, *Radar distance warning*) and AI tool assistance, complying with hackathon rules.
- **Action required from you:**
  - Tidy the wire routing on the Velxio canvas after wiring the remaining parts (orthogonal wires, consistent power/signal colours) and rename the project to **GenGuard: CO and Gas Guard for Bedrooms**.

---

## 2. Mandatory vs. Optional Submission Materials

### Mandatory (Required by Velxio Entry Form — Deadline: Dec 13, 2026 AoE)
- [ ] **Public Velxio project** saved with updated wiring, Gravity DC Fan Module (`DFR0332`), and `genguard.ino` (`DEMO_MODE 1`).
- [ ] **BOM auto-check passes** in entry form at **\$83.95** (≤ \$100, all DFRobot parts).
- [ ] **One-line summary** (10–140 chars) — ready in [`01_entry_form_answers.md`](../01_entry_form_answers.md) (127 chars).
- [ ] **What does it do?** — ready in [`01_entry_form_answers.md`](../01_entry_form_answers.md).
- [ ] **How did you build it? What was hard?** (includes example & AI attribution) — ready in [`01_entry_form_answers.md`](../01_entry_form_answers.md).
- [ ] **Rules & consent checkbox** ticked.

### Strongly Recommended (Boosts Judge Scores)
- [ ] **What would change on the real bench?** filled in — ready in [`01_entry_form_answers.md`](../01_entry_form_answers.md).
- [ ] **~110 s demo video** recorded using [`demo_video_script.md`](demo_video_script.md), uploaded to YouTube (Unlisted) or Google Drive (public view link), pasted in form.
- [ ] **Discord username** entered on form (so organizers can reach you fast within the 48-hour finalist confirmation window on Dec 18!).

### Supporting Engineering Package (Ready for GitHub / Finalist Follow-Up / Real Build)
- [x] [`README.md`](../README.md)
- [x] [`docs/wiring_and_bom.md`](wiring_and_bom.md)
- [x] [`docs/bench_build_guide.md`](bench_build_guide.md)
- [x] [`docs/architecture_and_proposal.md`](architecture_and_proposal.md)
- [x] [`docs/pitch_and_qa.md`](pitch_and_qa.md)

---

## 3. Final Pre-Submit Verification Checklist

- [ ] Replaced TT motor with **Gravity: DC Fan Module** (`grove-mini-fan` / `DFR0332`).
- [ ] Wired **MQ-2 (`IO39`)**, **C4001 (`IO21`/`IO22`, I2C)**, **WS2812 Ring (`IO18`)**, **Relay (`IO13`)**, **DC Fan (`IO25`)**, **DHT22 (`IO4`)**, **Buzzer (`IO26`)**, **Button (`IO14`)**, **FAN LED (`IO17`)**, **ALARM LED (`IO23`)**.
- [ ] Pasted [`firmware/genguard/genguard.ino`](../firmware/genguard/genguard.ino) with `#define DEMO_MODE 1`.
- [ ] Pressed **Run** and verified all 9 tests in [`02_velxio_editor_changes.md`](../02_velxio_editor_changes.md) (including IoT Gateway dashboard).
- [ ] Renamed project to **GenGuard: CO and Gas Guard for Bedrooms**, set visibility to **Public**, and **Saved** (remember: the jury reviews the project as saved when entries close on Dec 13).
- [ ] Recorded and linked the short demo video.
- [ ] Checked email/Discord plan for **December 18, 2026** (finalists have **48 hours** to confirm they will build the hardware within 8 weeks!).
