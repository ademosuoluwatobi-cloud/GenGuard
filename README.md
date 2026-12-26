<div align="center">

# GenGuard

**Simulation-first CO exposure and cooking-gas monitoring for generator-powered homes**

![GenGuard project presentation thumbnail](media/thumbnail.png)

[![FireBeetle ESP32-E](https://img.shields.io/badge/DFRobot-FireBeetle%202%20ESP32--E-0D9488?style=for-the-badge)](docs/wiring_and_bom.md)
[![Velxio](https://img.shields.io/badge/Velxio-Live%20Simulation-2563EB?style=for-the-badge)](https://velxio.dev/ademosuoluwatobi/smart-safety-environment-monitor/)
[![YouTube](https://img.shields.io/badge/YouTube-Demo-FF0000?style=for-the-badge&logo=youtube)](https://youtu.be/5KRzDTeZAl0)
[![Hackathon](https://img.shields.io/badge/Velxio%20%C3%97%20DFRobot-Top%2010%20Finalist-DAA520?style=for-the-badge)](docs/hackathon-entry.md)
[![Stage](https://img.shields.io/badge/Validation-Simulation%20only-475569?style=for-the-badge)](#engineering-status)
[![Arduino C++](https://img.shields.io/badge/Arduino-C%2B%2B-00878F?style=for-the-badge&logo=arduino)](firmware/GenGuard/GenGuard.ino)

**An ESP32-based engineering prototype exploring time-integrated CO exposure, occupancy-aware alarm escalation, simulated gas shutoff and an offline-first dashboard.**

**Top 10 finalist** · Velxio × DFRobot Hackathon 2026 · 94 submissions from 22 countries

</div>

> [!IMPORTANT]
> **Simulation-only engineering prototype.** GenGuard is not a certified CO, LPG, or fire alarm, has not been physically validated and must not be used for household life safety. Its dose model is inspired by UL 2034. The countdown is time to a modeled alarm threshold, not a prediction of poisoning, safe exposure duration, or clinical outcome. Use appropriately certified alarms and professionally installed safety equipment in real homes.

## Project demonstration

[Watch the full demonstration on YouTube](https://youtu.be/5KRzDTeZAl0) · [Run the original Velxio project](https://velxio.dev/ademosuoluwatobi/smart-safety-environment-monitor/) · [Open or download the 10-second project intro](media/GenGuard_Intro.mp4)

![Actual GenGuard simulation and dashboard capture](media/simulation-running.png)

*Actual simulator capture from the hackathon project. No physical installation or sensor calibration is claimed.*

## Why GenGuard?

Many Nigerian households depend on petrol generators during power outages. Generator exhaust can contain carbon monoxide, while cooking-gas leaks present a separate household hazard. GenGuard explores how environmental readings, alarm state, room presence and local user feedback can be brought together in one embedded system.

The original prototype demonstrates:

| Engineering feature | What the simulation models |
| :-- | :-- |
| Time-integrated CO dose | A modeled alarm countdown as virtual CO concentration changes |
| Occupancy-aware escalation | C4001 radar input, an unacknowledged alarm and escalating indications |
| Gas-leak response | A virtual MQ-2 baseline comparison and simulated valve-close command |
| Climate monitoring | Temperature, humidity, cooling indication and possible-heat-event warning |
| Local alarm interface | OLED, RGB ring, buzzer and physical acknowledge/reset/test input |
| Offline-first operation | Non-blocking monitoring and local alarm logic, with an optional Wi-Fi dashboard and event log |
| Fault awareness | Simulated missing-sensor indicators and latched CO alarm behavior |

## Architecture

```mermaid
flowchart LR
    A["MQ-7<br/>CO input"] --> M["FireBeetle ESP32-E<br/>Dose model + state machine"]
    B["MQ-2<br/>Gas input"] --> M
    C["C4001<br/>Presence input"] --> M
    D["DHT22<br/>Climate input"] --> M
    E["User pushbutton"] --> M
    M --> UI["OLED + RGB ring + buzzer"]
    M --> O["Fan / valve command indicators"]
    M -. "Optional Wi-Fi" .-> W["Read-only WebUI + event log"]
```

![Original Velxio circuit and connections](media/circuit.png)

*Original simulator circuit. This diagram is not a certified real-world wiring or installation plan.*

The firmware separates sampled inputs, alarm-state logic, local indications, actuator command logic and dashboard servicing. The experiment compares integrated virtual exposure with a single fixed threshold and demonstrates how different scenarios drive the prototype state machine.

[Read the technical architecture and proposal](docs/architecture_and_proposal.md) · [Explore the Arduino sketch](firmware/GenGuard/GenGuard.ino) · [Inspect simulation circuit JSON](simulation/diagram.json)

## Try it in Velxio

Open the [saved GenGuard project](https://velxio.dev/ademosuoluwatobi/smart-safety-environment-monitor/) and press **Run**.

The supplied simulator configuration uses `DEMO_MODE 1`: virtual CO exposure time is accelerated 60×. These observations are simulator scenarios, not validation of real alarm timing.

1. Change the **virtual CO** input and observe the modeled dose, countdown, pre-alarm and latched alarm.
2. Place a virtual target within the radar input and compare acknowledged and unacknowledged alarm states.
3. Raise the **virtual gas** input and inspect the valve/fan-command indications.
4. Change the simulated temperature and inspect climate and heat-event indications.
5. Exercise the simulated acknowledge/reset/test button and open the WebUI through the simulator's IoT gateway.

For the original project files, see [simulation/sketch.ino](simulation/sketch.ino), [diagram.json](simulation/diagram.json), and [libraries.txt](simulation/libraries.txt).

## Hardware

The competition submission listed a **$83.95** component budget against its $100 limit at the time of entry. It used the FireBeetle 2 ESP32-E, MQ-7 and MQ-2 modules, C4001 presence module, DHT22, OLED, RGB ring, fan module, relay and buzzer in simulation.

[Original bill of materials and pin-map documentation](docs/wiring_and_bom.md)

## Engineering status

| Area | Status |
| :-- | :-- |
| Hackathon | **Top 10 finalist**, not a top-three prize winner |
| Firmware | Arduino C++ source and simulator export available |
| Simulation | Recorded Velxio demonstration and dashboard screenshot available |
| Real hardware | **Not built or validated** |
| Gas sensing | No physical calibration, cross-sensitivity or environmental test results |
| Safety/actuation | No verified real valve performance, ignition protection or certified alarm compliance |

### Moving to the real bench

A future research prototype would need appropriate sensor selection, independent calibration, a professionally reviewed electrical design, controlled validation against certified reference equipment, and review by qualified safety professionals. The historical [bench planning notes](docs/bench_build_guide.md) are a record of concepts explored during the hackathon, not instructions for installing or relying on GenGuard. No hazardous gas should be intentionally released for a home test.

## Repository map

| Path | Purpose |
| :-- | :-- |
| [firmware/GenGuard](firmware/GenGuard/) | ESP32 Arduino source |
| [simulation](simulation/) | Original Velxio export, circuit and library list |
| [media](media/) | Project thumbnail, intro, actual simulation and circuit captures |
| [docs](docs/) | Technical proposal, BOM, historical development and competition documents |

**Competition documentation:** [Original entry](docs/hackathon-entry.md) · [Pitch and Q&A](docs/pitch_and_qa.md) · [Pre-submission checklist](docs/judge_review_and_checklist.md)

## Credits & author

GenGuard was developed from Velxio's **Air-safety alarm** example, with the time-to-contact idea adapted from **Radar distance warning**. AI-assisted tools (ChatGPT, Codex and Claude) supported development, debugging and documentation.

**Oluwatobi Peter Ademosu**  
Electrical & Electronics Engineer · Embedded Systems · Robotics · Edge AI

[Portfolio](https://oluwatobiademosu.lovable.app/) · [GitHub profile](https://github.com/ademosuoluwatobi-cloud) · [YouTube demo](https://youtu.be/5KRzDTeZAl0)

> Original source and third-party components remain subject to their respective copyright and license terms. This showcase does not grant any new licence.
