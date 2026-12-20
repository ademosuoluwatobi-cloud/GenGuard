# Hackathon entry: Velxio × DFRobot Hackathon 2026

The text submitted with the entry form (each long field is limited to 1,200 characters).

- **Project:** GenGuard: Generator CO & Gas-Leak Guard for Bedrooms
- **Parts:** $83.95 of the $100 limit
- **Video:** https://youtu.be/5KRzDTeZAl0

## One-line summary

A bedroom guard that predicts generator CO poisoning, shuts the gas on an LPG leak, and raises the alarm if a sleeping person doesn't wake.

## What does it do?

In Nigeria, many homes run a petrol generator at night. If it is too close to the house, carbon monoxide (CO) gets in while people sleep. CO has no smell or colour, and whole families have died this way. Cooking-gas (LPG) leaks are the second danger.

GenGuard:
1. Measures CO DOSE over time, not one fixed level. It sounds at the earliest time UL 2034 home CO alarms allow (4 min at 400 ppm, 10 at 150, 60 at 70; never at 30). Prototype, not certified.
2. Predicts the alarm ("Alarm in 2.8 min") and turns on the fan at 25 % of the dose.
3. Uses a C4001 radar: if the alarm sounds, a person is in the room and nobody presses "I'm awake", it escalates.
4. On an LPG leak, closes the gas valve and does NOT switch the fan (a spark can ignite gas).
5. Uses the DHT22: fan cools the room above 32 C; above 57 C it warns of fire, shuts the gas, keeps the fan off.
6. Fails safe (no power = valve closed), reports faulty sensors, and has a Wi-Fi dashboard. Works offline.

Try it (1 s = 1 min of CO):
- MQ-7 to 400 ppm: alarm in about 4 s
- Radar target, no button press: escalates in 15 s
- MQ-2 up: gas leak in 2 s
- DHT22 to 33 C, then 60 C
- Hold button 2 s: self-test

## How did you build it? What was hard?

I started from Velxio's "Air-safety alarm" example and borrowed the "time to contact" idea from "Radar distance warning". Instead of "seconds until you hit the wall", GenGuard predicts "minutes until the CO alarm".

The core is a dose model. I took the UL 2034 alarm times at 70, 150 and 400 ppm and joined them into a smooth curve. Every 200 ms the code adds (time passed / time allowed at this level). The alarm sounds when the total reaches 1, and the dose slowly fades in clean air. The same maths gives the alarm and the countdown.

What was hard:
- Making alarms act like real ones: the CO alarm stays on until a person resets it in clean air, and asks again if CO is still there.
- Deciding when the fan must NOT run: during a gas leak or a possible fire.
- Making the MQ-2 work with any sensor, by measuring the rise above its clean-air level.
- Fixing bugs found in testing: buzzer log flooding (tone() fixed with one-time PWM setup), a wrong "feels like 328 C" reading, and a gas check that could be skipped.

One DEMO_MODE switch changes the code from simulation to real hardware. I used AI tools (ChatGPT, Codex, Claude) for coding, debugging and docs.

## What would change on the real bench?

- Set DEMO_MODE to 0: real-time CO clock, 3-minute sensor warm-up, and radar presence mode, which also detects a person lying still.
- MQ-7 and MQ-2 need 5 V. Their outputs go through a 10k/20k resistor divider so the ESP32 sees under 3.3 V. The code already corrects for it. OLED, radar and DHT22 use 3.3 V, all with a shared ground.
- Calibrate the MQ-7 against a real CO meter, correct for temperature and humidity using the DHT22, and add the MQ-7 heater cycle for better accuracy.
- Gas valve: a normally-closed 12 V LPG solenoid valve on the relay, with a flyback diode. No power means no gas.
- Fan: a 5 V DC exhaust fan on the fan module.
- Power: a 5 V 2 A supply plus a Li-ion battery on the FireBeetle, so it keeps working when the power fails and the generator stops.
- The red LED is on GPIO 2, a boot pin: wire it pin to resistor to LED to GND, and check the board starts normally.
- Test with real CO and LPG in a safe, ventilated setup before anyone relies on it. It is a prototype, not a certified alarm.
