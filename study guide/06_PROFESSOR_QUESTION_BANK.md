# 6. Professor's Question Bank

**200 questions** in 25 categories (8 each). Every question has a difficulty level and a relevance rating:

- **Level:** L1 Fundamental · L2 Intermediate · L3 Technical implementation · L4 Advanced engineering · L5 Challenging defense
- **Relevance:** ★★★★ Very likely · ★★★ Likely · ★★ Possible · ★ Unlikely but technically relevant

Format of every entry: **Q** (the professor's question) · **Short** (15–45 s verbal answer) · **Detailed** · **Math** (when relevant) · **Code** · **Follow-up → answer** · **Avoid** (common mistakes).

Answers reference the current code; numbers marked *(measured)* come from the project's recordings or build. See `07` for 40 harder defense questions and `08` for code-snippet questions.

---

## 1. General project understanding

**Q1.1 · L1 · ★★★★ What is HealthWatch?**
- **Short:** A wrist prototype with an ESP32, an accelerometer/gyroscope and an optical pulse sensor that counts steps, measures heart rate, estimates blood oxygen on the device, and sends the results to an iPhone app over Bluetooth Low Energy once a second.
- **Detailed:** Firmware in C++ (Arduino on ESP32): drivers for the MPU6050 and MAX30102, three algorithm classes (`Steps`, `HeartRate`, `SpO2`), and a `Bluetooth` class that packs two 20-byte packets. The app (SwiftUI, CoreBluetooth, Charts) decodes, displays the last hour, keeps 30 days of per-minute history and exports CSV. Desktop tools replay recorded data through the same algorithm code and show the filters live.
- **Code:** `HealthWatch/HealthWatch.ino`, `HealthWatch/src/*`, `ios/HealthWatch/*`, `replay/*`.
- **Follow-up:** "Is it a medical device?" → No. It has not been validated against reference instruments; SpO₂ is uncalibrated.
- **Avoid:** calling it accurate or medical-grade.

**Q1.2 · L1 · ★★★★ What problem does it solve?**
- **Short:** It makes the complete chain of a fitness wearable, from sensor physics to the phone screen, transparent and testable, instead of a closed commercial box.
- **Detailed:** The engineering problem is extracting reliable information from weak, noisy signals on a small processor and deciding when *not* to report a value. The wrist pulse is only about 0.06% of the light level, and drift is 3–10 times larger.
- **Code:** Whole repository; the reasoning behind the wrist difficulty is in `archive/docs-full/PPG_TEST.md`.
- **Follow-up:** "Who would use it?" → As a learning and research platform; as a product it would need validation, power management and an enclosure.
- **Avoid:** vague claims like "it improves people's health".

**Q1.3 · L1 · ★★★★ What does the system measure, and what does it compute?**
- **Short:** It measures acceleration, rotation rate, and red and infrared light. It computes steps, walking state, cadence, heart rate, contact, pulse size and an SpO₂ estimate.
- **Detailed:** Measured by the sensors: `ax, ay, az` (g), `gx, gy, gz` (°/s), `red`, `ir` (18-bit counts). Computed by software: stride correlation and average rotation, steps (`count`), `walking`, `cadence`, the filtered pulse, beats and gaps, `bpm`, `valid`, `contact`, `amplitude`, `ratio`, `percent`, and the most common value of each second.
- **Code:** `IMU.h` (ax..gz), `MAX30102.h` (red, ir), `Steps.h`, `HeartRate.h`, `SpO2.h` public members.
- **Follow-up:** "Which of these are actually validated?" → None against a reference instrument; steps against a hand count (86 of 88 on a recorded walk), heart rate against one hand count.
- **Avoid:** saying the gyroscope is unused: it decides whether the wrist is swinging.

**Q1.4 · L2 · ★★★★ Walk me through the data flow from sensor to screen.**
- **Short:** Sensors → I2C → ESP32 loop (IMU every 10 ms, FIFO drained continuously) → Steps/HeartRate/SpO2 → the most common heart rate and SpO₂ of each second → a 20-byte BLE notification once a second → iOS decode → `@Published` snapshot and held values → SwiftUI view.
- **Detailed:** see `01` §9.4. Key points: the FIFO decouples the PPG timing; every sample's rounded rate is counted, and the packet carries the value seen most often in that second; the app stores per-minute vitals and one record per minute.
- **Code:** `HealthWatch.ino` `loop()` and `most_common_reading`, `Bluetooth::send`, `BluetoothManager.swift` `didUpdateValueFor`, `WatchSnapshot.decode`.
- **Follow-up:** "What happens if the phone is away?" → Processing continues; nothing is stored on the watch; `count` keeps growing and the app adds the difference on reconnection, which happens automatically.
- **Avoid:** Saying the phone does the signal processing: it only decodes, stores and displays.

**Q1.5 · L2 · ★★★ What are the main objectives and which did you meet?**
- **Short:** Acquire at 100 Hz, process on the device, show only confident values, deliver over BLE, make it testable offline. All are implemented; accuracy has not been validated.
- **Detailed:** Met: acquisition (recordings), on-device processing, quality gates, BLE delivery, replay testing. Not met: validated accuracy, real-walk step testing, power/battery.
- **Code:** `replay/ppg_replay.cpp` is the offline-testing objective in code.
- **Follow-up:** "What would count as meeting the accuracy objective?" → A defined error bound against a reference, e.g. heart-rate MAE under 5 bpm at rest, measured on held-out recordings.
- **Avoid:** Claiming the objectives are "fully met" without separating implemented from validated.

**Q1.6 · L2 · ★★★ What was the hardest part?**
- **Short:** Heart rate at the wrist, especially standing: the pulse shrank to the size of the sensor's noise, and my code reported 61 bpm while I counted 108 by hand.
- **Detailed:** Three steps fixed it. Light: 40 mA LEDs with a four times wider ADC range doubled the standing pulse and cut the noise from 6–9.5 to 1.5–2 counts. Method: the old autocorrelation method was replaced by finding individual beats and taking the median of the last 5 gaps, which recovers within a second after a movement. Noise: a 10-sample rolling average against a 4 Hz ripple, and the 10 bpm rule against extra dips.
- **Code:** `MAX30102.cpp` lines 60–62; `HeartRate::find_beat`, `median_gap`.
- **Follow-up:** "How did you find the problem?" → I counted my pulse by hand while standing and compared; then I streamed the raw samples to a live viewer and watched the filter stages.
- **Avoid:** generic "debugging was hard".

**Q1.7 · L2 · ★★★★ What are the main limitations?**
- **Short:** No validation against reference devices; SpO₂ uncalibrated; steps tested on one recorded walk; a 4 Hz ripple that is only weakened; no power management.
- **Detailed:** Each limitation has a cause: no reference instruments were available; SpO₂ needs a device-specific calibration curve; I only recorded one walk of one person; the ripple's origin is unknown, and at the old LED setting it caused false 120–130 bpm readings on recordings with no pulse; the firmware never sleeps.
- **Code:** See `05_SOURCE_CODE_EXPLANATION.md` §5.10 for code-level weaknesses.
- **Follow-up:** "Which would you fix first?" → Validation: record with a chest strap and more walks, because every other improvement needs ground truth to evaluate.
- **Avoid:** Listing limitations without causes or fixes.

**Q1.8 · L1 · ★★★ How does this relate to computer engineering?**
- **Short:** It combines embedded hardware interfacing, bus protocols, real-time scheduling, digital signal processing, wireless communication, mobile software and testing methodology in one system.
- **Detailed:** Hardware: register-level sensor configuration and bus timing. Software: modular C++, memory and types. Systems: scheduling, soft real-time. Signals: IIR and FIR filters, beat detection, medians, autocorrelation. Networks: BLE GATT, serialisation. Methods: testing with recorded data.
- **Code:** Not applicable (whole-system question).
- **Follow-up:** "Which part is most 'computer engineering' rather than software?" → The hardware-software interface: I2C transactions, register configuration, FIFO handling and timing.
- **Avoid:** Answering only "it uses a microcontroller".

---

## 2. Hardware selection

**Q2.1 · L1 · ★★★★ Why did you choose the ESP32?**
- **Short:** Integrated BLE, a single-precision FPU for the float filters, 520 KB of RAM and Arduino support on a cheap board.
- **Detailed:** The algorithms need about 7 KB of state (mostly the step counter's 5.2 s of acceleration) and a stride search of about 250,000 multiply-adds once a second; BLE avoids an extra radio module. Build: 46% flash, 13% RAM *(measured)*.
- **Code:** Build output from `arduino-cli compile --fqbn esp32:esp32:esp32 HealthWatch`.
- **Follow-up:** "What would you use for a real product?" → An nRF52-class BLE SoC for low power, with sleep modes.
- **Avoid:** "because it's the most powerful": power was not the criterion.

**Q2.2 · L1 · ★★★★ Why the MPU6050?**
- **Short:** A common, cheap 6-axis IMU with 16-bit ADCs, programmable ranges, a built-in digital low-pass filter and simple I2C register access.
- **Detailed:** ±4 g and ±500 °/s ranges, DLPF 44 Hz, 100 Hz output, a 14-byte burst read of all axes. Only the accelerometer feeds the algorithms.
- **Code:** `IMU.cpp` `init()` lines 26–35.
- **Follow-up:** "Any drawbacks?" → Noticeable gyro bias (a still board reads −4 to +3 °/s), no magnetometer, an older part. Modern IMUs (LSM6DSO, BMI270) include hardware step counters.
- **Avoid:** Claiming you use the gyroscope for steps.

**Q2.3 · L1 · ★★★★ Why the MAX30102?**
- **Short:** It integrates red and IR LEDs, a photodiode, an 18-bit ADC, ambient light cancellation and a 32-sample FIFO behind I2C, so it gives a clean digital PPG at 100 sps.
- **Detailed:** The FIFO means the ESP32 does not need to read at exact 10 ms instants: the sensor's own clock times the samples and the loop drains them whenever it can. SpO2 mode gives both colours for the oxygen estimate.
- **Code:** `MAX30102.cpp` `init()` lines 40–65.
- **Follow-up:** "Its main weakness for a watch?" → No green LED; red/IR at the wrist is very sensitive to motion and pressure.
- **Avoid:** Saying it has a green LED (it doesn't).

**Q2.4 · L2 · ★★★ Why not an Arduino Uno?**
- **Short:** 2 KB of RAM (the step counter's history alone is 6.2 KB), no FPU, 16 MHz, and no radio.
- **Detailed:** The ATmega328P has 2 KB SRAM, 32 KB flash, no FPU (float in software, ~100× slower), 16 MHz, and no radio; the BLE stack alone would not fit. The once-a-second stride search would take seconds in software float.
- **Math:** 3 axes × 520 samples × 4 B = 6,240 B for `Steps` alone.
- **Code:** `Steps.h`: `float ax_history[HISTORY];` (and `ay`, `az`), `HISTORY = 520`.
- **Follow-up:** "Could you make it fit?" → 8-bit samples, a 25 Hz history and an external BLE module, at much greater effort.
- **Avoid:** Saying it's "too slow" without numbers: RAM is the decisive limit.

**Q2.5 · L2 · ★★ Why not a Raspberry Pi (Linux)?**
- **Short:** Far more power and boot time than needed, no deterministic timing without extra work, and it's bigger. A microcontroller is the right class for a wearable sensor node.
- **Detailed:** A Linux board adds an OS boot of tens of seconds, non-deterministic scheduling, hundreds of mA, and SD-card fragility; none of its advantages (networking, filesystems) are needed.
- **Code:** Not applicable.
- **Follow-up:** "When would a Pi make sense?" → As a base station for logging and analysing data from many watches.
- **Avoid:** Dismissing it without a reason.

**Q2.6 · L3 · ★★ Which ESP32 resources do you use and which not?**
- **Short:** Used: one CPU (`loop()`), the FPU, one I2C controller, BLE. Not used: Wi-Fi, ADC, DAC, SPI (except flash), the UART (except for the temporary debug copy), hardware timers directly, interrupts, sleep modes, the second core for my own code.
- **Detailed:** The project is single-threaded on one core with polling; the second core runs radio tasks. Using sleep, interrupts and hardware timers is where the unused capacity lies.
- **Code:** `setup()`: `Wire.begin(21, 22)`, `Wire.setClock(400000)`, `ble.init(...)`.
- **Follow-up:** "Why not use the second core for the algorithms?" → Not needed for the load, and it would add synchronisation between cores.
- **Avoid:** Claiming you use both cores for your code.

**Q2.7 · L2 · ★★★ How are the sensors wired?**
- **Short:** Both on one I2C bus: SDA to GPIO 21, SCL to GPIO 22, 3.3 V and ground. The INT pins are not used.
- **Detailed:** Both sensors' SDA and SCL lines connect in parallel to GPIO 21/22 (I2C allows many devices on one pair of wires); each answers only to its address.
- **Code:** `HealthWatch.ino` line 81.
- **Follow-up:** "Pull-ups?" → Required (open-drain); usually on the breakout boards; the ESP32's internal ~45 kΩ pull-ups are too weak for 400 kHz. Not documented for this build; check.
- **Avoid:** Saying each sensor needs its own pins.

**Q2.8 · L3 · ★★ What would change if you used the MAX30101?**
- **Short:** It adds a green LED. Green is absorbed strongly near the surface, giving a larger, less motion-sensitive pulse at the wrist. I would use the green LED for heart rate and keep red/IR for SpO₂, with multi-LED mode and new registers.
- **Detailed:** Multi-LED mode with time slots (registers 0x11–0x12), a third LED-current register, and an algorithm change: heart rate from the green channel, SpO₂ from red/IR. The FIFO sample grows to 9 bytes.
- **Code:** Would change `MAX30102::init` and `MAX30102::read`.
- **Follow-up:** "Why green for heart rate?" → Stronger, shallower absorption gives a larger, less motion-sensitive wrist pulse.
- **Avoid:** Assuming a drop-in replacement with no code change.

---

## 3. ESP32 architecture

**Q3.1 · L1 · ★★★ What CPU does the ESP32 have?**
- **Short:** Two 32-bit Tensilica Xtensa LX6 cores up to 240 MHz with single-precision FPUs *(datasheet)*.
- **Detailed:** Harvard-style Xtensa LX6 cores with a hardware single-precision FPU, caches for external flash, and a separate ultra-low-power co-processor; clocked from a 40 MHz crystal and PLL.
- **Code:** Not applicable (board setting).
- **Follow-up:** "Do you run at 240 MHz?" → The Arduino ESP32 default is 240 MHz; I didn't change it.
- **Avoid:** Saying it's an ARM processor.

**Q3.2 · L2 · ★★★ How much memory, and how much do you use?**
- **Short:** 520 KB SRAM and 4 MB external flash on this module *(datasheet)*. The firmware uses 607,116 bytes of the 1.25 MB app partition (46%) and 44,892 bytes of global RAM (13%) *(measured)*.
- **Detailed:** Flash holds the program (executed through the cache); SRAM holds globals, the heap and task stacks. Project objects: `Steps` about 6.3 KB, `HeartRate` about 290 B, `SpO2` about 160 B, the sketch's count arrays 714 B.
- **Code:** `arduino-cli compile` output.
- **Follow-up:** "What uses most of it?" → The BLE stack and Arduino core; the project's own objects total about 7.5 KB.
- **Avoid:** Confusing flash (program) with RAM (data).

**Q3.3 · L2 · ★★★ Where does `loop()` run? Is there an RTOS?**
- **Short:** The ESP32 Arduino core runs on FreeRTOS. `setup()`/`loop()` are one task (by default on core 1); NimBLE and the Bluetooth controller run in their own tasks. I don't create tasks myself.
- **Detailed:** The Arduino core creates a task that calls `setup()` once and `loop()` forever; it also feeds the watchdog. NimBLE's host task processes radio events concurrently, which is why the connect/disconnect callbacks run outside `loop()`.
- **Code:** `Bluetooth.cpp` lines 27–35.
- **Follow-up:** "Is there any shared data between tasks?" → `phone_connected` is written by the NimBLE task and read in `loop()`; a single `bool` is atomic on the ESP32, though strictly it should be `volatile`.
- **Avoid:** "There is no operating system."

**Q3.4 · L2 · ★★ What operating voltage?**
- **Short:** 3.3 V logic (3.0–3.6 V supply); the dev board regulates 5 V USB down to 3.3 V. The sensors' breakouts must be 3.3 V compatible on I2C.
- **Detailed:** The NodeMCU-32S board's regulator turns USB 5 V into 3.3 V for the module; the sensors are powered from 3.3 V and their I2C pull-ups go to 3.3 V, matching the ESP32's logic levels (it is not 5 V tolerant).
- **Code:** Not applicable.
- **Follow-up:** "What if a breakout pulled I2C up to 5 V?" → It could damage the ESP32's pins; a level shifter would be needed.
- **Avoid:** Saying the ESP32 is 5 V.

**Q3.5 · L3 · ★★★ Why does float vs double matter on the ESP32?**
- **Short:** The FPU is single precision. `double` math is done in software and is many times slower. All filter constants have an `f` suffix (`0.02f`) so expressions stay in float.
- **Detailed:** Single-precision operations run in one or a few cycles on the FPU; double-precision ones call library routines. C++ promotes `float * double` to `double`, so one missing `f` can make a whole line slow.
- **Code:** `IR_baseline = IR_baseline + 0.02f * ((float)ir - IR_baseline);`
- **Follow-up:** "Is float precise enough?" → 24-bit mantissa ≈ 7 significant digits; IR ~170,000 with fractions to 0.01 fits; the correlation subtracts each window's mean first, so its sums do not cancel badly.
- **Avoid:** Saying float is "less accurate so worse": its precision is sufficient here.

**Q3.6 · L3 · ★★ Which timers do `micros()`/`millis()` use?**
- **Short:** On the ESP32 Arduino core they come from the 64-bit `esp_timer` (µs since boot), returned as 32-bit unsigned values, so `micros()` wraps every 71.6 minutes and `millis()` every 49.7 days.
- **Detailed:** `esp_timer_get_time()` is a 64-bit µs counter; Arduino truncates it to 32 bits for `micros()` and divides by 1000 for `millis()`. The project handles the 32-bit wrap with unsigned arithmetic.
- **Code:** Sketch lines 101, 170.
- **Follow-up:** "Why not use the 64-bit value?" → Possible, but the Arduino API and 32-bit arithmetic are simpler and the wrap is handled.
- **Avoid:** Saying `micros()` never wraps.

**Q3.7 · L3 · ★★ Do you use interrupts?**
- **Short:** Not in my code. Everything is polled in `loop()`. The libraries (Wire, BLE, UART) use interrupts internally.
- **Detailed:** A design with interrupts would connect the MAX30102 INT pin to a GPIO, set FIFO_A_FULL (register 0x08) to trigger at, say, 17 samples, and read the FIFO in `loop()` when a `volatile` flag is set; the CPU could sleep in between.
- **Code:** Not implemented.
- **Follow-up:** "How would you use them?" → MAX30102 FIFO almost-full on its INT pin to set a flag; MPU6050 data-ready; then read in `loop()` and sleep in between.
- **Avoid:** Doing I2C inside an ISR (too slow, not allowed by the driver).

**Q3.8 · L4 · ★★ How much power does it consume?**
- **Short:** I haven't measured it. Datasheet orders of magnitude: tens of mA with the CPU busy, around 100 mA with the radio receiving, peaks higher when transmitting; light sleep under 1 mA. My firmware never sleeps, so it is in the tens of mA continuously plus the LEDs (40 mA each, pulsed).
- **Detailed:** Contributors: CPU always on at 240 MHz, I2C polling continuously, BLE advertising/connection, two LEDs at 40 mA × about 4% duty (411 µs per 10 ms), the IMU (~4 mA datasheet order), the USB-serial chip and regulator on the dev board.
- **Code:** Not applicable.
- **Follow-up:** "How would you measure it?" → A USB power meter for the total, then a shunt resistor and oscilloscope for the current profile over time.
- **Avoid:** inventing a battery life.

---

## 4. MPU6050 operation

**Q4.1 · L1 · ★★★★ What is an IMU and what does the MPU6050 measure?**
- **Short:** An inertial measurement unit. The MPU6050 measures 3-axis linear acceleration and 3-axis angular velocity: 6 degrees of freedom.
- **Detailed:** Three orthogonal accelerometer axes and three gyroscope axes in one package, each with its own 16-bit ADC, sampled simultaneously; no magnetometer, so no absolute heading.
- **Code:** `IMU.h` lines 15–16.
- **Follow-up:** "What is 9-DoF?" → Adding a 3-axis magnetometer.
- **Avoid:** Saying it measures position or orientation directly.

**Q4.2 · L2 · ★★★★ How does a MEMS accelerometer work?**
- **Short:** A tiny proof mass on silicon springs moves when accelerated; the displacement changes the capacitance between comb fingers, which is measured and digitised.
- **Detailed:** Differential capacitive sensing: the proof mass moves between fixed electrodes, increasing one capacitance and decreasing the other; the difference is converted to a voltage, filtered (DLPF) and digitised (16-bit).
- **Math:** $ma = kx \Rightarrow x = ma/k$; capacitance ∝ 1/gap.
- **Code:** Not applicable (physics).
- **Follow-up:** "Why does it read 1 g at rest?" → It measures specific force: the springs push the mass up against gravity.
- **Avoid:** Saying it measures velocity.

**Q4.3 · L2 · ★★★ How does the gyroscope work?**
- **Short:** A vibrating proof mass; rotation produces a Coriolis force $-2m\,\vec\Omega\times\vec v$ perpendicular to the vibration, proportional to the rotation rate, sensed capacitively.
- **Detailed:** The drive mode oscillates at kHz; the Coriolis force excites the sense mode at the same frequency with an amplitude proportional to Ω; synchronous demodulation recovers Ω.
- **Code:** Gyro only printed: sketch line 99.
- **Follow-up:** "Why does gyro integration drift?" → Any bias b integrates to an angle error b·t; 2 °/s gives 120° per minute.
- **Avoid:** Saying the gyro gives the angle.

**Q4.4 · L2 · ★★★★ What ranges and sensitivities did you configure?**
- **Short:** ±4 g (8192 LSB/g) and ±500 °/s (65.5 LSB per °/s), via registers 0x1C = 0x08 and 0x1B = 0x08.
- **Detailed:** FS_SEL and AFS_SEL are bits 4:3 of registers 0x1B and 0x1C; 0x08 sets them to 01. The sensitivities follow from dividing the signed 16-bit range by the full scale.
- **Math:** $32768/4 = 8192$; $32768/500 = 65.5$.
- **Code:** `IMU.cpp` lines 32–33, 58–63.
- **Follow-up:** "Why not ±2 g for more resolution?" → Wrist impacts can exceed 2 g; ±4 g still gives 0.12 mg per count, far finer than needed.
- **Avoid:** Mixing up the ±2 g sensitivity (16384) with ±4 g (8192).

**Q4.5 · L3 · ★★★ How do you get 100 Hz from the MPU6050?**
- **Short:** The DLPF is on (CONFIG = 3), so the internal rate is 1 kHz; SMPLRT_DIV = 9 gives 1000/(1+9) = 100 Hz.
- **Detailed:** With the DLPF enabled the gyroscope output rate is 1 kHz (8 kHz without); the sample-rate divider decimates to 100 Hz, which also sets the register update rate for the accelerometer.
- **Code:** `IMU.cpp` lines 30–31.
- **Follow-up:** "Why set the DLPF at 44 Hz?" → An anti-aliasing filter below the 50 Hz Nyquist frequency of a 100 Hz output.
- **Avoid:** Saying the read loop alone sets the sensor's rate.

**Q4.6 · L3 · ★★★ Why read 14 bytes in one transaction?**
- **Short:** So all six axes come from the same sample (atomic snapshot) and to save bus time: one address/register setup instead of six.
- **Detailed:** The MPU6050 latches all data registers together; a single burst read guarantees that the six values come from one sample (no axis from the next sample). Auto-increment of the register address makes the burst possible.
- **Code:** `IMU.cpp` lines 48–66.
- **Follow-up:** "Why 14, not 12?" → The temperature registers sit between the accelerometer and gyro registers; reading through them is cheaper than two transactions.
- **Avoid:** Reading axes in separate transactions.

**Q4.7 · L3 · ★★★ Is the IMU calibrated?**
- **Short:** No. There's no offset or scale correction: at rest it reads about 1.08 g and the gyro −4 to +3 °/s. For steps it doesn't matter: the correlation subtracts each window's average, and the rotation limit (25 °/s) is far above the bias.
- **Detailed:** Constant offsets disappear in the correlation; a scale error changes all values in proportion and the Pearson correlation does not depend on scale. The motion flag compares with 1.0 g, and 1.08 is inside its 0.15 g margin.
- **Code:** No calibration code exists.
- **Follow-up:** "How would you calibrate?" → Gyro: average 1–2 s at rest and subtract. Accelerometer: the 6-position test (each axis ±1 g) to find offset and scale.
- **Avoid:** Claiming it is calibrated.

**Q4.8 · L4 · ★★ Can the accelerometer saturate during use?**
- **Short:** At ±4 g, impacts above 4 g clip. On my recorded walk the acceleration reached about 1.7 g and the rotation about 220 °/s, so walking fits both ranges with margin; hard impacts or running might clip.
- **Detailed:** Saturated samples clip at ±32767 counts (±4 g); a clipped stride would still repeat, so the stride search would mostly survive.
- **Code:** `IMU.cpp` line 65 (no saturation check).
- **Follow-up:** "How would you check?" → Record running and look for values at ±32767.
- **Avoid:** Assuming it never saturates.

---

## 5. MAX30102 operation

**Q5.1 · L1 · ★★★★ What does the MAX30102 measure?**
- **Short:** The light from a red and an infrared LED that returns from the skin, as 18-bit numbers, 100 times per second per colour.
- **Detailed:** In SpO2 mode each sample holds one red and one IR reading of photodiode current, after ambient light cancellation, as 18-bit unsigned counts (0–262,143).
- **Code:** `MAX30102.h` line 16.
- **Follow-up:** "Does it measure heart rate itself?" → No; it only measures light. The heart rate is computed by my code.
- **Avoid:** Saying the sensor outputs bpm.

**Q5.2 · L2 · ★★★★ What registers did you configure and why?**
- **Short:** Reset; clear the FIFO pointers; FIFO_CONFIG 0x00 (no averaging, no rollover); SPO2_CONFIG 0x67 (16384 nA range, 100 sps, 411 µs = 18-bit); LED currents 0xC8 = 40 mA; MODE 0x03 (red + IR).
- **Detailed:** The order matters: reset first, configure everything, start sampling last (MODE = 0x03), so no samples are produced with a half-configured chip. The writes are joined with `&&`, so the first failure skips the rest and marks the sensor as missing.
- **Code:** `MAX30102.cpp` lines 46–64.
- **Follow-up:** "Why disable FIFO rollover?" → So a full FIFO is detectable through the overflow counter instead of silently overwriting samples.
- **Avoid:** Forgetting the part-ID check before configuring.

**Q5.3 · L2 · ★★★ Why 40 mA LED current?**
- **Short:** Measured: standing with the arm horizontal, the pulse at 8.8 mA was about 5 counts RMS, the size of the noise, and the heart rate was wrong. At 40 mA with the 16384 nA range the standing pulse was 15–21 and the no-pulse noise 1.5–2.
- **Detailed:** More current gives more light, a larger AC and DC, and better SNR, until the ADC saturates. An earlier sweep had found 20 mA saturating at the 4096 nA range; widening the range fourfold keeps skin at 140,000–190,000 of 262,143 counts. An object with no pulse then gave no heart rate at all.
- **Code:** `MAX30102.cpp` `LED_CURRENT = 0xC8`; line 60 (0x67).
- **Follow-up:** "Would a different person need a different current?" → Possibly (skin tone, wrist anatomy); an automatic gain control loop would adjust it.
- **Avoid:** Claiming 40 mA was calculated theoretically.

**Q5.4 · L3 · ★★★★ How does the FIFO work and how do you read it?**
- **Short:** 32 entries; the chip writes at its write pointer, I read at the read pointer. `available()` returns (write − read) & 0x1F, and `read()` takes 6 bytes from register 0x07, after which the chip advances the read pointer.
- **Detailed:** Pointers are 5 bits (0–31). The mask handles the wrap-around: write 3, read 30 gives (3 − 30) & 0x1F = 5. Reading register 0x07 six times returns one sample, then the chip increments the read pointer.
- **Code:** `MAX30102.cpp` lines 67–112.
- **Follow-up:** "What if it fills?" → Rollover is off, so it stops and counts overflows; full looks like empty (pointers equal), so I check the overflow counter first, clear the FIFO, and the sketch resets the heart-rate history.
- **Avoid:** Assuming write − read can never be negative.

**Q5.5 · L3 · ★★★ What is the pulse width setting and why 411 µs?**
- **Short:** How long the LED is on per sample. 411 µs gives the full 18-bit resolution and the most light per sample (best SNR) at the cost of LED energy.
- **Detailed:** Pulse width options 69/118/215/411 µs give 15/16/17/18-bit resolution. A longer pulse integrates more photons (less shot noise) and spends more LED energy.
- **Code:** `MAX30102.cpp` line 60 (0x67, low two bits = 11).
- **Follow-up:** "What limits the pulse width at higher sample rates?" → Both LEDs must fit in one sample period; at high rates long pulses are not allowed.
- **Avoid:** Confusing pulse width with sample period.

**Q5.6 · L2 · ★★★ What is ambient light cancellation?**
- **Short:** The chip measures the photodiode with the LED off and subtracts it, removing steady ambient light. It does not remove strong flicker or light that saturates the front end.
- **Detailed:** It also has a limited range: strong sunlight can saturate the photodiode or the ALC itself. Shielding the sensor mechanically remains important.
- **Code:** Not configurable in code; always on.
- **Follow-up:** "Does your code check for ambient light?" → No, only for saturation (≥ 0x3FFF0) and contact.
- **Avoid:** Saying ambient light has no effect.

**Q5.7 · L3 · ★★ What is the ADC resolution in physical terms?**
- **Short:** 18 bits over a 16384 nA range: about 62.5 pA per count.
- **Detailed:** 16384 nA / 2^18 ≈ 62.5 pA. A wrist IR reading of 170,000 counts ≈ 10.6 µA of photodiode current; a pulse of ~40 counts RMS ≈ 2.5 nA.
- **Code:** `MAX30102.cpp` line 60.
- **Follow-up:** "Why the 16384 nA range?" → With the 40 mA LEDs, a smaller range would saturate; at 16384 nA skin sits at 55–70% of full scale.
- **Avoid:** Saying 18 bits = 18 decimal digits.

**Q5.8 · L3 · ★★★ How do you detect saturation and contact?**
- **Short:** Saturation: a reading ≥ 0x3FFF0 or exactly 0 resets the algorithms. Contact: IR baseline above 5000 counts after 200 samples (air reads about 1,000, skin 140k–190k).
- **Detailed:** Clipping resets the heart-rate and SpO₂ state; contact requires 2 s of settled baseline. The 5000 level sits far between air and skin.
- **Code:** `HeartRate.cpp` lines 189, 236; `SpO2.cpp` line 109.
- **Follow-up:** "Any failure case?" → The board face-down on a desk read about 7,600, so `contact` is true; the amplitude check then blocks a reading.
- **Avoid:** Saying there is a contact sensor.

---

## 6. Sensor physics

**Q6.1 · L1 · ★★★★ What is photoplethysmography?**
- **Short:** Measuring blood volume changes with light: each heartbeat briefly increases arterial blood in the light path, which absorbs more light, so less returns to the photodiode.
- **Detailed:** Reflectance PPG: LED and photodiode side by side; light scattered back through tissue is modulated by arterial blood volume. The pulse is about 0.06% of the signal on the wrist.
- **Code:** `HeartRate::update` processes the IR PPG.
- **Follow-up:** "Transmission vs reflection?" → A finger clip shines through tissue: larger pulse; a watch must use reflection.
- **Avoid:** Saying PPG measures electrical heart activity (that's ECG).

**Q6.2 · L2 · ★★★★ Why does the PPG signal have DC and AC parts?**
- **Short:** DC: light absorbed by tissue, bone, venous and non-pulsatile blood (constant). AC: the small part from pulsatile arterial blood (periodic with the heart).
- **Detailed:** The DC part also drifts slowly with pressure, breathing and temperature; that drift is what the high-pass stages remove before beats are looked for.
- **Math:** measured AC/DC ≈ 0.056% (IR, strapped wrist, old 8.8 mA setting), 0.32% (fingertip).
- **Code:** `IR_baseline`, `pulse_signal` in `HeartRate.cpp` lines 200–211.
- **Follow-up:** "Why normalise AC by DC for SpO₂?" → It removes LED brightness and tissue thickness, leaving a property of the blood.
- **Avoid:** Saying DC is useless: it's needed for contact detection and SpO₂.

**Q6.3 · L2 · ★★★ Why red and infrared?**
- **Short:** Oxygenated and deoxygenated haemoglobin absorb them differently: at red, deoxygenated absorbs much more; at IR, oxygenated slightly more. The ratio of their pulses depends on oxygen saturation.
- **Detailed:** The isosbestic point (equal absorption) is near 800 nm; red (660 nm) and IR (~880 nm) sit on either side, so their ratio is sensitive to saturation.
- **Code:** `HealthWatch.ino` line 147: `heart.update(ppg.ir, wrist_moving);`.
- **Follow-up:** "Which colour does your heart rate use?" → Infrared: its pulse is larger here (0.056% vs 0.031% of the baseline).
- **Avoid:** Saying IR is used because it's invisible.

**Q6.4 · L2 · ★★★★ Why do commercial watches use green light?**
- **Short:** Green is absorbed strongly near the surface, so it gives a larger pulsatile signal from superficial capillaries and is less affected by deep-tissue motion; red/IR penetrate deeper and pick up more motion and pressure artifacts.
- **Detailed:** Green's penetration depth is about 1 mm; it samples the capillary bed with a high AC/DC ratio and is less affected by tendon and bone motion; red/IR reach deeper tissue and venous blood.
- **Code:** Not applicable.
- **Follow-up:** "So why use red/IR at all?" → They're required for SpO₂, and this is the sensor I had.
- **Avoid:** Claiming the MAX30102 has a green LED.

**Q6.5 · L2 · ★★★ Why is the wrist harder than the fingertip?**
- **Short:** Less perfusion and thicker tissue (smaller AC/DC), tendons and bones that move, varying contact pressure, ambient light leaks, and arm swing at heart-rate-like frequencies. Standing with the arm horizontal, the pulse got even smaller.
- **Detailed:** Measured here: wrist AC/DC 0.056% vs fingertip 0.32%; the hand-held wrist baseline moved 3–10% per 2 s versus 0.3% in a good trace; standing, the pulse at 8.8 mA was about the size of the noise.
- **Code:** Not applicable.
- **Follow-up:** "What placement worked best?" → Strapped to the back of the wrist, and more LED light.
- **Avoid:** Blaming only the algorithm.

**Q6.6 · L3 · ★★★ State the Beer–Lambert law and how it relates to AC/DC.**
- **Short:** Normalising by DC removes the dependence on LED brightness and skin colour; that's why SpO₂ uses AC/DC.
- **Detailed:** For two wavelengths, the ratio of their AC/DC values depends on the extinction coefficients of Hb and HbO₂, which leads to the ratio of ratios R and a calibration curve to SpO₂.
- **Math:** $I = I_0 e^{-\varepsilon c d}$; a small change in path length gives $\ln(I_{max}/I_{min}) \approx \varepsilon c \Delta d \approx AC/DC$.
- **Code:** `SpO2.cpp` line 178.
- **Follow-up:** "Why is a calibration still needed?" → Scattering in real tissue breaks the simple Beer–Lambert assumptions, so the R-to-SpO₂ relation is found empirically.
- **Avoid:** Claiming Beer–Lambert gives SpO₂ exactly.

**Q6.7 · L2 · ★★★ What is the Coriolis effect, and where does it appear?**
- **Short:** The apparent force on a mass moving in a rotating frame, $\vec F = -2m\vec\Omega\times\vec v$. MEMS gyros use it: rotation pushes a vibrating mass sideways.
- **Detailed:** It's not a real force but appears in the rotating frame; in a MEMS gyro the vibrating mass's velocity is known, so the measured Coriolis deflection gives Ω.
- **Code:** Not applicable.
- **Follow-up:** "Where else does it matter?" → Weather systems, Foucault pendulum.
- **Avoid:** Confusing it with centrifugal force.

**Q6.8 · L3 · ★★ Why does accelerometer magnitude include gravity?**
- **Short:** An accelerometer measures specific force (everything except free fall), so at rest it measures the support force: 1 g. Gravity cannot be separated from linear acceleration by a single accelerometer except by frequency or by orientation estimation.
- **Detailed:** Einstein's equivalence: locally, gravity and acceleration are indistinguishable. The step counter doesn't need to separate them: it subtracts each window's average and only looks for a repeating pattern. The sketch's motion check compares the magnitude with 1 g.
- **Code:** sketch lines 121–127 (the motion check compares the magnitude with 1.0 g).
- **Follow-up:** "How else could you separate them?" → Estimate the gravity direction (low-pass the vector or fuse with the gyro) and subtract it as a vector.
- **Avoid:** Saying the magnitude removes gravity.

---

## 7. I2C communication

**Q7.1 · L1 · ★★★★ What is I2C?**
- **Short:** A two-wire synchronous serial bus (SDA data, SCL clock) where a controller addresses multiple peripherals by 7-bit address; lines are open-drain with pull-up resistors.
- **Detailed:** Synchronous (clocked by the controller), half-duplex, multi-drop; speeds 100 kHz/400 kHz/1 MHz; each byte is followed by an ACK bit.
- **Code:** `Wire` library calls in the drivers.
- **Follow-up:** "Who generates the clock?" → The controller (the ESP32); peripherals can only hold it low (clock stretching).
- **Avoid:** Calling it asynchronous.

**Q7.2 · L2 · ★★★★ What are START, STOP, ACK and NACK?**
- **Short:** START: SDA falls while SCL is high. STOP: SDA rises while SCL is high. After each byte, the receiver pulls SDA low on the 9th clock (ACK) or leaves it high (NACK).
- **Detailed:** START and STOP are the only times SDA changes while SCL is high; in normal data transfer SDA changes only while SCL is low. That rule is how devices recognise frame boundaries.
- **Code:** `Wire.endTransmission()` returns 0 on all-ACK.
- **Follow-up:** "What does the controller send after the last byte of a read?" → NACK, then STOP, to tell the peripheral to stop sending.
- **Avoid:** Saying ACK is sent by the controller on writes (it's the peripheral).

**Q7.3 · L2 · ★★★★ What addresses do your sensors use?**
- **Short:** MPU6050 0x68, MAX30102 0x57. Different, so they share the bus without conflict.
- **Detailed:** The 7-bit address is sent in the top bits of the first byte, the R/W bit in bit 0. The MPU6050's AD0 pin selects 0x68/0x69; the MAX30102 is fixed at 0x57.
- **Code:** `#define MPU6050_ADDR 0x68`, `#define MAX30102_ADDR 0x57`.
- **Follow-up:** "As bytes on the wire?" → address << 1 | R/W: 0xD0/0xD1 and 0xAE/0xAF.
- **Avoid:** Quoting 0xD0 as the 7-bit address.

**Q7.4 · L3 · ★★★★ Describe a register read transaction.**
- **Short:** START, address+write, register number, repeated START, address+read, data bytes (controller ACKs all but the last), STOP. In code: `beginTransmission`, `write(reg)`, `endTransmission(false)`, `requestFrom(addr, n)`, `read()`.
- **Detailed:** Writing the register number first sets the peripheral's internal pointer; the repeated start then switches direction to read while keeping the bus; the peripheral auto-increments the pointer for burst reads.
- **Code:** `MAX30102::read_register` lines 22–32.
- **Follow-up:** "What does `requestFrom` return?" → The number of bytes actually received; the code treats anything else as failure.
- **Avoid:** Omitting the register-pointer write.

**Q7.5 · L3 · ★★★ Why `endTransmission(false)`?**
- **Short:** It sends a repeated start instead of a stop, keeping the bus and the register pointer for the following read: the standard atomic register read.
- **Detailed:** With a STOP, another controller could take the bus, and some peripherals reset their pointer; the repeated start makes write-then-read one indivisible transaction.
- **Code:** `Wire.endTransmission(false)` in all reads.
- **Follow-up:** "Does it matter with one controller?" → Less, but it's the documented protocol for these sensors.
- **Avoid:** Saying `false` means the transmission failed.

**Q7.6 · L3 · ★★★★ Can both sensors talk at the same time?**
- **Short:** No. I2C is a shared half-duplex bus with one controller; transactions are sequential, and my loop issues them one after another.
- **Detailed:** Arbitration exists for multiple controllers, not multiple peripherals; with one controller, transactions are strictly serial. The firmware's order is: IMU read (when due), then FIFO polling and sample reads.
- **Code:** `loop()` lines 100–162.
- **Follow-up:** "Could a stuck sensor block the other?" → Yes: a device holding SDA low blocks the whole bus.
- **Avoid:** Saying they communicate in parallel.

**Q7.7 · L3 · ★★★ How long does an IMU read take?**
- **Short:** About 0.4 ms, so 4% of each 10 ms slot.
- **Detailed:** One bit = 2.5 µs at 400 kHz; 9 bits per byte; plus START, repeated START and STOP. The ESP32's driver adds setup time, so the real time is somewhat longer.
- **Math:** 17 bytes × 9 bits + START/Sr/STOP ≈ 156 bit times × 2.5 µs ≈ 0.39 ms at 400 kHz (ideal, plus driver overhead).
- **Code:** `IMU::read()`.
- **Follow-up:** "And the MAX30102 per sample?" → available() ≈ 0.29 ms + read() ≈ 0.21 ms.
- **Avoid:** Forgetting the ACK bit (8 bits per byte is wrong).

**Q7.8 · L2 · ★★★ Why pull-up resistors?**
- **Short:** The outputs are open-drain: devices can only pull low. The resistors pull the lines high when nobody pulls. Their value and the bus capacitance set the rise time, which limits the speed.
- **Detailed:** Rise time ≈ 0.85·R·C; fast mode requires ≤ 300 ns, so with 100 pF R must be ≲ 3.5 kΩ. Multiple breakout boards' pull-ups in parallel lower the effective R.
- **Code:** Not applicable (hardware).
- **Follow-up:** "Too large a resistor?" → Slow rising edges, data errors at 400 kHz. "Too small?" → Devices can't pull low enough (sink current limit).
- **Avoid:** Saying the pull-ups are optional because "it works".

---

## 8. Bluetooth Low Energy

**Q8.1 · L1 · ★★★★ Why BLE and not Bluetooth Classic or Wi-Fi?**
- **Short:** BLE is designed for small periodic sensor data at low power and is natively supported by iOS through CoreBluetooth; Classic is for streams like audio, and Wi-Fi needs a network and much more power.
- **Detailed:** BLE uses short connection events and long sleeps between them; a GATT characteristic maps naturally onto "the latest values". Wi-Fi would need network configuration and an IP stack on both ends.
- **Code:** `Bluetooth::init` uses NimBLE (BLE only).
- **Follow-up:** "What BLE version does the ESP32 support?" → Bluetooth 4.2 (LE and Classic) on the original ESP32.
- **Avoid:** Saying BLE is chosen for range or speed.

**Q8.2 · L2 · ★★★★ What are GAP and GATT?**
- **Short:** GAP handles discovery and connections (advertising, scanning, roles: peripheral/central). GATT defines the data model once connected: a server with services and characteristics that a client reads, writes or subscribes to.
- **Detailed:** GAP is about being found and connected (advertising data, connection parameters, roles). After connection, ATT/GATT defines attributes with handles and UUIDs; the client discovers them and accesses them.
- **Code:** the ESP32 is the GATT server (`Bluetooth::init`); the iPhone is the client (`BluetoothManager`).
- **Follow-up:** "Which device is the server?" → The watch: it owns the data. The phone is the client and the central.
- **Avoid:** Assuming the central must be the server.

**Q8.3 · L2 · ★★★★ Describe your service and characteristics.**
- **Short:** One custom 128-bit service `f0a1c001-…` with two characteristics, both READ and NOTIFY: the snapshot `f0a1c002-…` (the 20-byte packet with the values) and the diagnostics `f0a1c003-…` (20 bytes describing what the heart-rate code is doing).
- **Detailed:** A custom 128-bit UUID avoids clashes with Bluetooth SIG-assigned 16-bit services. NOTIFY needs a Client Characteristic Configuration Descriptor (0x2902), which NimBLE adds automatically. The diagnostics were added as a second characteristic so the snapshot format, which the app already decoded, did not change.
- **Code:** `Bluetooth.h` (the UUIDs), `Bluetooth.cpp` lines 46–55.
- **Follow-up:** "Why not the standard Heart Rate Service (0x180D)?" → It doesn't carry steps or SpO₂; using it for heart rate would make the watch compatible with generic apps; a good improvement.
- **Avoid:** Saying there is one characteristic per value.

**Q8.4 · L3 · ★★★★ Why exactly 20 bytes?**
- **Short:** The default ATT MTU is 23 bytes; a notification uses 3 for the opcode and handle, leaving 20 for data. So the packet fits one notification without MTU negotiation.
- **Detailed:** ATT_MTU defaults to 23 bytes; a Handle Value Notification has a 1-byte opcode and a 2-byte handle. Larger packets would need an MTU exchange (supported by iOS and NimBLE) or splitting.
- **Code:** `uint8_t packet[20]` in `Bluetooth::send`.
- **Follow-up:** "And below ATT?" → +4 L2CAP = 27 bytes, which is exactly the BLE 4.0/4.1 link-layer maximum, so no fragmentation either.
- **Avoid:** Saying BLE packets are limited to 20 bytes in general (that's only the default MTU).

**Q8.5 · L3 · ★★★ Notification vs indication?**
- **Short:** A notification is pushed without an application-level confirmation; an indication requires the client to confirm each one, so only one is outstanding at a time. Notifications are faster and enough here; the link layer still acknowledges and retransmits.
- **Detailed:** With a notification the server can send as many as fit in a connection event; with an indication it must wait for the client's confirmation, one round trip per value.
- **Code:** `snapshot->notify()`.
- **Follow-up:** "How would you detect a lost packet?" → Gaps in `sequence_number` (bytes 4–7).
- **Avoid:** Saying notifications are "unreliable UDP-like": the link layer acknowledges them.

**Q8.6 · L3 · ★★★ What is the data rate and latency?**
- **Short:** Two 20-byte notifications once a second. Latency: up to 1 s of schedule plus one connection interval (30 ms, chosen by the phone) plus app processing; the heart rate itself is the median of the last 5 gaps, so it follows a change after about 3 beats.
- **Detailed:** One notification is 37 bytes on air (≈ 296 µs at 1 Mbit/s); at 2 per second the radio's on-air time for data is under 0.1%.
- **Math:** 2 × 20 B × 1/s = 40 B/s = 320 bit/s payload.
- **Code:** `BLE_PERIOD_MS = 1000`.
- **Follow-up:** "Why not faster?" → The display doesn't need it, and the value sent is the most common of the second, which is steadier than an instantaneous one.
- **Avoid:** Confusing the 1 Hz BLE rate with the 100 Hz sampling rate.

**Q8.7 · L3 · ★★★★ What happens when the connection drops?**
- **Short:** The watch keeps measuring and counting and advertises again; the app reconnects by itself, without a time limit, unless the user tapped Disconnect. The step count is kept since boot, so no steps are lost.
- **Detailed:** Firmware: `onDisconnect` clears `phone_connected`; NimBLE restarts advertising (`advertiseOnDisconnect(true)`), and `keep_advertising()` restarts it if it ever stopped (seen once in testing: `conn_count=0 adv=0`). App: `didDisconnectPeripheral` clears the live `snapshot` (the held values stay on screen in grey) and calls `central.connect` again; a CoreBluetooth connect request never times out, so iOS connects as soon as the watch is in range. Heart-rate values during the gap are not stored anywhere.
- **Code:** `Bluetooth.cpp` lines 32–35, 148–164; `BluetoothManager.swift` lines 111–119, 168–184.
- **Follow-up:** "How would you avoid losing heart-rate history?" → Log minute summaries to flash and sync them on reconnection.
- **Avoid:** Saying the watch stops measuring.

**Q8.8 · L4 · ★★★ Is your BLE link secure?**
- **Short:** No: no pairing, bonding or encryption; anyone in range can connect and read. For health data I'd require bonding with LE Secure Connections and encrypted characteristics.
- **Detailed:** LE Secure Connections pairing uses ECDH key exchange; characteristics can require encryption, so reads fail until the link is bonded and encrypted.
- **Code:** No security settings in `Bluetooth::init`.
- **Follow-up:** "Is it a real risk for this prototype?" → For a lab prototype low, but health data is sensitive, so a product must encrypt.
- **Avoid:** Saying BLE is secure by default.

---

## 9. Sampling theory

**Q9.1 · L1 · ★★★★ What is your sampling frequency and period?**
- **Short:** 100 Hz for both sensors: a 10 ms period. `IMU_PERIOD_US = 10000`; MAX30102 SR = 100 sps (measured 99.58).
- **Detailed:** IMU: `IMU_PERIOD_US = 10000` and SMPLRT_DIV = 9 (1 kHz/10). PPG: SR bits in SPO2_CONFIG = 100 sps; measured 99.58 Hz from timestamps.
- **Code:** Sketch line 10; `MAX30102.cpp` line 60.
- **Follow-up:** "Are the two synchronised?" → No: different clocks; they're processed independently.
- **Avoid:** Quoting the BLE rate as the sampling rate.

**Q9.2 · L2 · ★★★★ State the Nyquist theorem and show your rate is enough.**
- **Short:** Sample faster than twice the highest frequency present. The heart rate is at most 2.5 Hz (150 bpm) with harmonics to a few Hz; the arm swing while walking is about 0.8 Hz (stride) and 1.6 Hz (steps). 100 Hz has a 50 Hz Nyquist frequency, so there's a large margin.
- **Detailed:** Heart rate 0.67–2.5 Hz; harmonics measured up to ~2.8 Hz; motion events up to ~10–20 Hz. Nyquist at 100 Hz is 50 Hz.
- **Code:** Not applicable.
- **Follow-up:** "Is Nyquist sufficient in practice?" → You also need margin for filter transition bands, plus time resolution, hence oversampling.
- **Avoid:** Saying you need exactly 2× the heart rate (5 Hz) and nothing more.

**Q9.3 · L3 · ★★★★ If Nyquist only needs ~5–10 Hz, why 100 Hz?**
- **Short:** Time resolution: beat gaps and strides are measured in whole samples. At 100 Hz one sample is 10 ms, about 1.2 bpm at 85 bpm; at 25 Hz it would be about 5 bpm.
- **Detailed:** Interpolating the dip position (a parabola through the lowest three samples) would improve resolution without a higher rate; the current code uses whole samples only.
- **Math:** $\Delta HR = 6000/(G(G+1))$; at G = 70, 1.21 bpm.
- **Code:** `bpm = 6000.0f / median_gap();`
- **Follow-up:** "Could you lower the rate to save power?" → Yes, to 50 Hz with every constant in samples rescaled; resolution would be ~2.5 bpm.
- **Avoid:** Saying a higher rate is needed for Nyquist.

**Q9.4 · L2 · ★★★ What is aliasing and how do you prevent it?**
- **Short:** Frequencies above $f_s/2$ fold back to lower ones. For the IMU, the MPU6050's DLPF at 44 Hz limits the bandwidth below the 50 Hz Nyquist frequency. For the PPG, the physiological signal is narrow-band; mains flicker could alias but is reduced by ambient light cancellation.
- **Detailed:** Aliasing can't be removed after sampling, so filtering must be analog or in the sensor before decimation. The MPU6050's DLPF does that; the MAX30102 has no adjustable anti-alias filter.
- **Code:** `IMU.cpp` line 30 (DLPF).
- **Follow-up:** "Where would mains flicker alias to?" → 100 Hz flicker sampled at 100 Hz aliases to ~0 Hz (DC drift); 120 Hz aliases to 20 Hz.
- **Avoid:** Claiming a software filter after sampling prevents aliasing.

**Q9.5 · L3 · ★★★ What is the highest frequency in your PPG signal?**
- **Short:** The fundamental is about 1.4 Hz (85 bpm) with a 2nd harmonic near 2.8 Hz in the sitting recording's spectrum; above ~5 Hz it is essentially noise, apart from a 4 Hz ripple seen live.
- **Detailed:** The raw spectrum is dominated by drift below 1 Hz; after the filter chain the heartbeat line stands out, with its harmonic. Walking would add arm motion near 0.8 and 1.6 Hz.
- **Code / figure:** `Study_Guide/images/ppg_spectrum.svg` (real data).
- **Follow-up:** "How did you obtain it?" → An FFT of the recorded IR, raw and after the same filter chain.
- **Avoid:** Inventing a number without data.

**Q9.6 · L2 · ★★★ What is quantization and does it matter here?**
- **Short:** Rounding to integer ADC levels: error RMS = Δ/√12. For the accelerometer 0.035 mg, for the PPG 0.29 counts: far below the motion and optical noise, so no.
- **Detailed:** Quantization noise is uniform over ±Δ/2 with variance Δ²/12; it's white and small compared with sensor noise (0.4 mg/√Hz for the accelerometer) and the PPG's no-pulse noise after the filters (1.5–2 counts RMS).
- **Code:** Not applicable.
- **Follow-up:** "When would quantization matter?" → With a low-resolution ADC (e.g. 10-bit) or a tiny signal relative to full scale.
- **Avoid:** Confusing resolution with accuracy.

**Q9.7 · L3 · ★★ What happens if the sampling rate is slightly off?**
- **Short:** The heart-rate code counts samples and assumes 100 Hz. An older recording measured 99.58 Hz, so reported bpm would be about 0.4% high (≈ 0.35 bpm at 85).
- **Detailed:** The timestamps in the raw stream come from the ESP32 crystal (tens of ppm); averaging 6,000 intervals gives a reliable rate estimate even though individual timestamps are read times.
- **Code:** `bpm = 6000.0f / median_gap();`
- **Follow-up:** "How would you correct it?" → Measure the rate and use it in the bpm formula instead of 100.
- **Avoid:** Assuming the sensor clock is exact.

**Q9.8 · L3 · ★★ Is the IMU sampled at exactly the instant you read it?**
- **Short:** No. The sensor samples on its own 100 Hz clock and I read its latest registers on my own 10 ms grid; the two are unsynchronised, so occasionally a sample is read twice or skipped. Harmless for a stride of about 1.2 s.
- **Detailed:** Two free-running 100 Hz clocks with a small frequency difference slip by one sample every 1/Δf seconds. The read gets the latest completed sample, so occasionally one is repeated or skipped.
- **Code:** Sketch lines 100–130.
- **Follow-up:** "How would you fix it?" → Use the data-ready interrupt, or the MPU6050's FIFO.
- **Avoid:** Saying the sample is taken when `read()` is called.

---

## 10. Digital signal processing

**Q10.1 · L1 · ★★★★ What filters do you use?**
- **Short:** In the heart-rate and SpO₂ chains: first-order IIR exponential moving averages used as high-pass (input minus its average) or low-pass, then a 10-sample moving average; plus a running mean square for the pulse size. The step counter uses no filters, only autocorrelation.
- **Detailed:** Heart rate: α = 0.02, 0.045, 0.045 high-pass stages, α = 0.18 low-pass, the 10-sample average; energy α = 0.01. SpO₂: the same per colour, and a 0.9/0.1 smoothing of the estimate.
- **Code:** `HeartRate.cpp` 200–233, `SpO2.cpp` 73–94.
- **Follow-up:** "Any FIR?" → The 10-sample rolling average is one.
- **Avoid:** Confusing the rolling (moving) average with the exponential moving average: they are different filters.

**Q10.2 · L2 · ★★★★ Are your filters FIR or IIR?**
- **Short:** Both. The four stages are IIR (recursive): the output depends on the previous output, `y = y + α(x − y)`. The rolling average is FIR: the mean of the last 10 inputs.
- **Detailed:** IIR means an infinite impulse response: a single input sample influences all future outputs, decaying as (1−α)^n. The FIR average's impulse response is 0.1 for 10 samples and then 0.
- **Code:** `pulse_signal = pulse_signal + 0.18f * (signal - pulse_signal);` and the `average_sum` loop.
- **Follow-up:** "What's the IIR impulse response?" → h[n] = α(1−α)^n for n ≥ 0.
- **Avoid:** Calling the exponential filter FIR because it's short.

**Q10.3 · L2 · ★★★ What is a DC offset and how do you remove it?**
- **Short:** The slowly varying mean level. In the PPG I estimate it with a slow EMA (`IR_baseline`, α = 0.02) and subtract it. In the step counter each 3 s window's average is subtracted inside the correlation.
- **Detailed:** The baseline follows slow changes; subtracting it is a high-pass with a zero at DC. In `HeartRate` the first sample seeds `IR_baseline` to avoid a startup transient.
- **Code:** `HeartRate.cpp` lines 195–202.
- **Follow-up:** "Why not subtract a fixed number?" → The DC level varies per person and over time (pressure, temperature).
- **Avoid:** Forgetting the startup seeding.

**Q10.4 · L3 · ★★★★ Why remove drift twice more in the heart-rate chain?**
- **Short:** On the strapped wrist, 0.5–0.7 Hz pressure and breathing drift was 3–10× the pulse. Two extra 0.73 Hz high-pass stages cut it to 0.25 at 0.5 Hz (from 0.82) while the pulse at 1.3 Hz passes at about 0.63.
- **Detailed:** Slow drift makes slow, deep swings; a beat finder looking for dips would find them as false beats, and the amplitude (RMS) would be dominated by drift, so real beats would look too small. The stages were added for the earlier method (documented in `archive/docs-full/PPG_TEST.md`) and are still needed.
- **Code:** `HeartRate.cpp` lines 205–208.
- **Follow-up:** "Cost?" → 40 bpm passes at only 0.38.
- **Avoid:** Saying they remove noise above the heartbeat (that's the low-pass and the average).

**Q10.5 · L3 · ★★★ What do the low-pass α = 0.18 and the rolling average do?**
- **Short:** The low-pass removes noise above ~3.2 Hz; the 10-sample average then weakens a 4 Hz ripple to about 0.76 while keeping about 0.97 of an 80 bpm pulse. Their delays (~4.6 and 4.5 samples) delay every beat equally, so the gaps don't change.
- **Detailed:** Low-pass cutoff 3.17 Hz (exact). The moving average has zeros at 10, 20, ... 50 Hz. Its length was chosen live: 5 let the ripple back, 25 slowed recovery after movement, 50 cancelled the pulse itself (a zero at 2 Hz = 120 bpm).
- **Code:** `HeartRate.cpp` lines 211–223.
- **Follow-up:** "Why not a longer average?" → It would attenuate fast heart rates and slow the recovery after a movement.
- **Avoid:** Saying they determine the heart rate range.

**Q10.6 · L3 · ★★★★ How do you find the beats?**
- **Short:** A beat is a dip: blood arriving absorbs more IR light. I keep the last 41 averaged samples; the middle one, taken 0.2 s ago, is a beat if it is the lowest of the window, at least 0.8 times the RMS pulse size deep, and at least 0.4 s after the previous beat.
- **Detailed:** Waiting 0.2 s lets the code see both sides of the dip. The depth test against the RMS amplitude adapts to the signal size: after a movement spike the RMS is large, so ordinary dips stop counting until it settles. Gaps of 40–150 samples between beats are kept; the rate is 6000 divided by the median of the last 5.
- **Code:** `HeartRate::find_beat`, lines 77–144.
- **Follow-up:** "Why the lowest within ±0.2 s?" → It stops the dicrotic notch and small wiggles near a beat from counting as beats; ±0.2 s still allows 150 bpm (0.4 s between beats).
- **Avoid:** Saying you use the FFT or the autocorrelation (that was the earlier version).

**Q10.7 · L2 · ★★ What is the SNR of your signal?**
- **Short:** After the filters, a sitting-wrist pulse of about 38 counts RMS against a no-pulse noise of about 2: about 26 dB. Standing, 15–21 against 2: about 18–20 dB. At the old 8.8 mA setting the standing pulse was the size of the noise: about 0 dB.
- **Detailed:** SNR in dB = 20 log10(A_signal/A_noise) for amplitudes. Before filtering, drift was larger than the pulse (negative SNR), which is why the filters target drift first.
- **Code:** `MIN_AMPLITUDE = 12` sits between the no-pulse noise (up to 5.8) and the standing pulse (15–21).
- **Follow-up:** "Why is drift not 'noise' in your SNR?" → It is, and before filtering it's the dominant one; electronic SNR alone is misleading here.
- **Avoid:** Quoting SNR without saying what noise you mean.

**Q10.8 · L4 · ★★ Why not just take the FFT peak?**
- **Short:** With a few seconds of data the FFT bins are tens of bpm apart (2 s gives 0.5 Hz = 30 bpm); harmonics and drift can be bigger than the fundamental. The gap between beats gives the period directly with 10 ms resolution and follows the heart beat by beat.
- **Detailed:** Frequency resolution is fs/N. Zero-padding interpolates but doesn't separate close components; harmonics can exceed the fundamental in PPG.
- **Code:** Not implemented.
- **Follow-up:** "When is the FFT better?" → For multi-component signals and for removing a known motion frequency.
- **Avoid:** Saying an FFT can't measure heart rate.

---

## 11. Filter design

**Q11.1 · L2 · ★★★★ Write the difference equation and transfer function of your filter.**
- **Short:** A first-order IIR low-pass with a pole at $1-\alpha$ and unity DC gain.
- **Detailed:** Derived by Z-transforming y[n] − (1−α)y[n−1] = αx[n]; the frequency response is H(e^{jω}); the DC gain is 1.
- **Math:** $y[n] = \alpha x[n] + (1-\alpha) y[n-1]$; $H(z) = \dfrac{\alpha}{1-(1-\alpha)z^{-1}}$.
- **Code:** Any `x += alpha * (input - x)` line.
- **Follow-up:** "Impulse response?" → α(1−α)^n.
- **Avoid:** Forgetting the z^{-1} on the output term.

**Q11.2 · L3 · ★★★★ What is the cutoff frequency for α = 0.02 at 100 Hz?**
- **Short:** About 0.32 Hz: the baseline follows changes slower than about 3 seconds per cycle.
- **Detailed:** For small α the approximation αfs/2π is close; for α = 0.18 it underestimates (2.86 vs 3.17 Hz).
- **Math:** $\cos\omega_c = 1 - \frac{\alpha^2}{2(1-\alpha)}$, giving $f_c = 0.322$ Hz; approximately $\alpha f_s/2\pi = 0.318$ Hz.
- **Code:** `IR_baseline = IR_baseline + 0.02f * ((float)ir - IR_baseline);`
- **Follow-up:** "What's the time constant?" → 1/α = 50 samples = 0.5 s.
- **Avoid:** Using f_c = α·f_s (off by 2π).

**Q11.3 · L3 · ★★★★ Is it stable? How do you know?**
- **Short:** Yes: the only pole is at $z = 1-\alpha$, and for $0<\alpha<2$ it lies inside the unit circle. All my α are between 0.001 and 0.30.
- **Detailed:** A positive real pole gives a monotonic, non-oscillating step response; the cascade is stable because every stage is.
- **Code:** Coefficients in `Steps.cpp` and `HeartRate.cpp`.
- **Follow-up:** "What α would make it unstable?" → α ≥ 2 (pole outside the unit circle); for 1 < α < 2 it's stable but oscillating.
- **Avoid:** Saying IIR filters are always unstable.

**Q11.4 · L3 · ★★★ What is the transfer function of your high-pass?**
- **Short:** One minus the low-pass: the same pole at 1 − α plus a zero at z = 1, so DC is removed completely.
- **Detailed:** The code subtracts the *updated* low-pass, which gives exactly (1−α)(1−z^{-1})/(1−(1−α)z^{-1}): a zero at DC removes constants completely.
- **Math:** $H_{HP} = 1 - H_{LP} = \dfrac{(1-\alpha)(1-z^{-1})}{1-(1-\alpha)z^{-1}}$: the same pole, a zero at z = 1, so zero DC gain.
- **Code:** `signal = (float)ir - IR_baseline` after `IR_baseline` is updated.
- **Follow-up:** "High-pass cutoff for α = 0.02?" → 0.322 Hz.
- **Avoid:** Saying a high-pass needs a separate design.

**Q11.5 · L4 · ★★★ What order is the heart-rate chain and what does it look like?**
- **Short:** The IIR part is fourth order: poles at 0.98, 0.955 (double) and 0.82; a triple zero at z = 1. Then a 10-tap moving average (FIR). Band-pass peaking at 0.66 near 1.74 Hz, −3 dB at about 0.81–3.71 Hz.
- **Detailed:** A triple zero at z = 1 gives a 60 dB/decade low-frequency roll-off; the pole at 0.82 and the moving average set the upper roll-off; the average adds zeros at 10, 20, ... 50 Hz.
- **Code:** `HeartRate.cpp` lines 200–223.
- **Follow-up:** "Gain at 0.5 Hz?" → 0.25; at 1.33 Hz 0.63; at 4 Hz 0.43.
- **Avoid:** Calling it a second-order filter.

**Q11.6 · L4 · ★★★ How much delay does it introduce, and does it matter?**
- **Short:** About 17 samples at 1.33 Hz from the IIR part plus 4.5 from the average, roughly 0.2 s. It doesn't bias the heart rate, because every beat is delayed by the same amount and the rate comes from the gap between beats; it only delays when a beat is found.
- **Detailed:** Group delay is −dφ/dω; for the IIR part it's 24 samples at 1 Hz and 9.5 at 2 Hz, so non-constant (non-linear phase), which slightly changes the waveform shape but not the time between beats. The moving average has linear phase (constant 4.5 samples).
- **Code:** Not applicable.
- **Follow-up:** "Would it matter for HRV?" → Beat-to-beat intervals would shift slightly when the rate changes quickly, because the delay depends on frequency; for the average rate it cancels.
- **Avoid:** Saying IIR delay makes the bpm wrong.

**Q11.7 · L3 · ★★★ How were the coefficients chosen?**
- **Short:** Each α sets a time constant of 1/α samples, chosen for the physics (0.5 s optical baseline, 0.73 Hz to sit just under 40 bpm, 3.2 Hz smoothing) and then tuned on recordings; the average length by trying 5, 10, 25 and 50 live. They were not produced by a formal design method such as a bilinear-transform Butterworth.
- **Detailed:** Each change was replayed through the real `HeartRate.cpp` on all recordings, comparing the fraction of time with a value and the false values on recordings with no pulse, and checked live in the filter-stage viewer.
- **Code:** `replay/ppg_replay.cpp`, `replay/filter_stages.py`, `docs/tools/make_figures.py`.
- **Follow-up:** "Would you redesign them formally?" → Yes, e.g. a 2nd-order Butterworth band-pass 0.7–3.5 Hz via the bilinear transform, then compare on the same recordings.
- **Avoid:** claiming a formal optimisation that wasn't done.

**Q11.8 · L4 · ★★ What happens if fs changes and α stays?**
- **Short:** All cutoffs scale with fs ($f_c \approx \alpha f_s/2\pi$), and the moving average's zeros move. Worse, the constants in samples change meaning: `6000/gap`, `MIN_GAP`, `BEAT_HALF_WIDTH`, `HOLD_SAMPLES`, and in `Steps` the window and stride limits, all assume 100 Hz.
- **Detailed:** At 50 Hz the HR band-pass would move to ~0.4–1.9 Hz (attenuating fast rates) and every sample-based constant would be off by 2×.
- **Code:** `HeartRate.cpp`, `Steps.cpp` constants.
- **Follow-up:** "How would you make the code rate-independent?" → Define `SAMPLE_RATE_HZ` and derive sample counts and α from seconds.
- **Avoid:** Saying the filters adapt automatically.

---

## 12. Step detection

**Q12.1 · L1 · ★★★★ How do you count steps?**
- **Short:** Once a second I look for the stride: the time after which the arm movement repeats. I compare the last 3 seconds of acceleration (three axes) with themselves shifted by 0.8–2.2 s; if the best match is good enough, the wrist is really swinging and the stride agrees with the previous second's, that second is walking and adds two steps per stride.
- **Detailed:** In code: store the axes and add up the rotation (`Steps.cpp` 122–132), once a second (135–143), best lag 80–220 (146–154), twice-the-lag check (158–164), agreement (167–170), walking (173–175), held steps (178–191), counting (194–202).
- **Code:** `Steps::update`, `Steps::correlation`.
- **Follow-up:** "When does a step get counted?" → At the end of each walking second, `200 / stride` steps go into a credit, and whole steps move into `count`.
- **Avoid:** Saying you count peaks (that was the earlier version, which counted 22 of 88).

**Q12.2 · L2 · ★★★★ Why the stride and not each step?**
- **Short:** At the wrist each step makes two or three uneven bumps, and the left and right steps look different. The arm swing repeats exactly once per stride (two steps), so the stride is the clean period.
- **Detailed:** On the recorded walk each axis repeated most strongly at 120–130 samples (about 1.25 s), with scores up to 0.49. A single step also repeats a little, which is why the code checks whether twice the found lag scores almost as well.
- **Code:** `Steps.cpp` lines 158–164, `DOUBLE_MARGIN = 0.1`.
- **Follow-up:** "What happened without that check?" → Some seconds took the single step as the stride and counted twice: 93 instead of 88.
- **Avoid:** Saying one stride is one step.

**Q12.3 · L3 · ★★★★ How do you reject taps on a table?**
- **Short:** With the gyroscope. Taps repeat and can pass the correlation test, but the wrist barely turns: 10–17 °/s on average, against 35–110 °/s while walking. A second only counts if the average rotation is at least 25 °/s.
- **Detailed:** The rotation is $\sqrt{g_x^2+g_y^2+g_z^2}$, added every sample and divided by 100 once a second. On the tap recording the counter stayed at 0.
- **Code:** `Steps.cpp` line 131, `MIN_ROTATION_DPS = 25`.
- **Follow-up:** "What if you tap with your whole arm?" → If the wrist turns faster than 25 °/s rhythmically, it could count; I haven't tested that.
- **Avoid:** Saying the threshold on acceleration rejects taps (the earlier version tried and failed).

**Q12.4 · L3 · ★★★★ Why 0.8 s and 2.2 s?**
- **Short:** They are stride limits: 0.8 s is 150 steps per minute, 2.2 s is 55. Below 0.8 s the search found single steps; 60 samples (the first value) doubled the count.
- **Detailed:** `MIN_LAG` was raised from 60 to 80 after double counting on the recorded walk. Running (above 150 spm) is therefore outside the range.
- **Code:** `MIN_LAG = 80`, `MAX_LAG = 220`.
- **Follow-up:** "How would you support running?" → Lower the limit and use the cadence history to decide between a fast stride and a step.
- **Avoid:** Calling them step-interval limits.

**Q12.5 · L3 · ★★★ What are held steps?**
- **Short:** A second where the wrist is swinging but the rhythm wasn't clear (an uneven step, a turn) holds its steps for up to 3 seconds. If walking is confirmed again, they are added; if not, they are dropped.
- **Detailed:** Without holding, one uneven step lost a second of steps: the recorded walk counted 72 of 88. With holding, 86–87. The limit of 3 seconds stops a swinging arm that never confirms walking from adding steps later.
- **Code:** `Steps.cpp` lines 178–191, `MAX_HELD_SECONDS = 3`.
- **Follow-up:** "Can held steps add false steps?" → Only if walking is confirmed within 3 s, so at most about 4–5 extra steps before a real walk.
- **Avoid:** Saying the first seconds of a walk are counted (they are only if the history is full and two seconds agree).

**Q12.6 · L3 · ★★★ How is cadence computed?**
- **Short:** 12,000 divided by the stride in samples: two steps per stride, 100 samples per second, 60 seconds per minute. A stride of 128 samples gives 93.8 steps per minute.
- **Detailed:** It is set every walking second and cleared to 0 in a second that is not walking; sent truncated as a 16-bit integer.
- **Math:** $cadence = 2 \times 6000 / L = 12000/L$.
- **Code:** `Steps.cpp` line 194.
- **Follow-up:** "What's the resolution?" → One sample out of about 125 is under 1%: about 0.75 spm.
- **Avoid:** Saying it's an average over a minute.

**Q12.7 · L4 · ★★★★ How do you distinguish a step from moving your arm?**
- **Short:** Three conditions together: the movement must repeat (correlation ≥ 0.15), the wrist must swing (≥ 25 °/s), and the stride must be steady (within 15% of the previous second). Irregular gestures fail the first and third, taps fail the second.
- **Detailed:** Rhythmic arm motion that also turns the wrist at a walking-like rate (brushing teeth, waving) would pass; I haven't tested those. Walking with the arm still (carrying something) is not counted: walking while holding the laptop with the watch arm gave nothing.
- **Code:** `Steps.cpp` lines 173–175.
- **Follow-up:** "How would you improve it?" → Record those activities and either tighten the limits or add features (the shape of the vertical acceleration, the ratio of rotation to acceleration) and a small classifier.
- **Avoid:** Claiming it can tell every activity apart.

**Q12.8 · L3 · ★★★ How did you test it?**
- **Short:** On real recordings through the real `Steps.cpp`: a walk of 88 hand-counted steps gave 86; tapping on a table gave 0; sitting gave 0. Each change was tried on the recordings before flashing, and checked live by walking with the app.
- **Detailed:** The recordings (`t_ms,ax,ay,az,gx,gy,gz` at 100 Hz) were captured over USB with a temporary debug firmware; `docs/tools/dump_steps.cpp` prints every once-a-second search with all 141 scores.
- **Code:** `docs/tools/dump_steps.cpp`.
- **Follow-up:** "Is one walk enough?" → No: one person, one speed, tuned on the same data it was tested on. More walks and people are the next step.
- **Avoid:** Presenting one walk as a validated accuracy.

---

## 13. Heart rate calculation

**Q13.1 · L1 · ★★★★ How do you compute heart rate?**
- **Short:** Filter the IR signal to remove the baseline and drift, smooth it and average the last 0.1 s; find each beat as a dip; measure the gaps between beats; the rate is 6000 divided by the median of the last 5 gaps.
- **Detailed:** Pipeline: clip check, four filter stages, the 10-sample rolling average, the RMS amplitude, contact and amplitude gates, the beat test (lowest within ±0.2 s, ≥ 0.8 × RMS deep, ≥ 0.4 s apart), gaps of 40–150 samples, the 10 bpm rule, agreement of the first 3 gaps, median, 10 s hold.
- **Code:** `HeartRate::update`, `find_beat`, `median_gap`.
- **Follow-up:** "Where is the beat detected?" → In `find_beat`, 0.2 s after it happened, once both sides of the dip have been seen.
- **Avoid:** Describing the correlation method (that was the earlier version).

**Q13.2 · L2 · ★★★★ Derive bpm = 6000/gap.**
- **Short:** The gap is the time between beats in samples; at 100 samples per second that's gap/100 seconds, and 60 divided by that is 6000/gap beats per minute.
- **Detailed:** Dividing by fs gives seconds per beat; 60 divided by that gives beats per minute.
- **Math:** IBI = G/fs seconds; HR = 60/IBI = 60·fs/G = 6000/G at fs = 100. G = 70 gives 85.71 bpm.
- **Code:** `HeartRate.cpp` lines 114, 288.
- **Follow-up:** "What if fs were 99.58 Hz?" → bpm = 5975/G; the code's 6000 is 0.4% high.
- **Avoid:** Writing 60/G.

**Q13.3 · L3 · ★★★★ You used autocorrelation before. Why change to beats?**
- **Short:** The correlation needed several agreeing seconds and gave a value only about 40% of the time on the wrist; every movement broke its 4-second history, so the value disappeared. Standing, it reported 61 when I counted 108. Beats recover within a second after a movement, and the median keeps the rate steady.
- **Detailed:** The correlation was robust to the waveform's shape but slow; its strict rules traded coverage for trust. The beat method's weakness is extra dips (dicrotic notch, ripple, noise); it is handled by the lowest-within-±0.2 s test, the 0.8 × RMS depth, the median and the 10 bpm rule. I tried the new method on the recordings and live with the viewer before switching.
- **Code:** `HeartRate::find_beat` (the old version is in the git history).
- **Follow-up:** "Anything you lost?" → The correlation ignored amplitude completely; the beat test depends on the pulse being clearly larger than the noise, which is why the LED current had to go up.
- **Avoid:** Saying peak detection can't work, or that correlation can't.

**Q13.4 · L3 · ★★★★ What stops wrong values?**
- **Short:** Four layers: the beat test (a real dip, deep enough, far enough apart); the median of 5 gaps (two bad gaps can't move it); the 10 bpm rule (while a rate is shown, a gap more than 10 bpm away is ignored unless 3 such gaps agree); and the first 3 gaps must agree within 10 bpm before anything is shown.
- **Detailed:** Real example: on the sitting recording the gaps 51, 40 and 57 samples (117.6, 150 and 105.3 bpm) were noise between real beats; the 10 bpm rule ignored all of them and the rate stayed at 84.5–85.7.
- **Code:** `HeartRate.cpp` lines 97–140, 160–177, 270–284.
- **Follow-up:** "What if the first reading is wrong?" → That happened before the agreement rule: a wrong first value locked in, because the 10 bpm rule then ignored the right gaps. Now the first gaps must agree with each other.
- **Avoid:** Saying the median alone is enough.

**Q13.5 · L3 · ★★★ When is a reading considered valid?**
- **Short:** Contact (IR baseline > 5000 after 2 s), a pulse of at least 12 counts RMS, and at least 3 stored gaps (which agreed with each other when the first value was made). It stays valid while new gaps arrive, and for up to 10 s without one.
- **Detailed:** While the pulse is too small, the rate is held but no beats are looked for. After 1000 samples without a new gap, `forget_beats()` sets `valid = false`. Losing contact forgets everything at once.
- **Code:** `HeartRate.cpp` lines 236–293.
- **Follow-up:** "Why hold 10 s?" → A movement or a weak stretch lasts a few seconds; the user preferred a held value to a blank, and the app also shows it in grey with its time.
- **Avoid:** Saying one beat is enough.

**Q13.6 · L2 · ★★★ How long until the first reading?**
- **Short:** About 4 beats after contact: contact needs 2 s, then 4 beats give 3 gaps that must agree. In the sitting recording the first value came at 5.6 s.
- **Detailed:** In that recording the first three gaps (84, 64, 70) did not agree, so only the newest was kept; 70, 70, 63 then agreed, giving 85.7 bpm.
- **Code:** `MIN_GAPS = 3`, lines 270–293.
- **Follow-up:** "How would you make it faster?" → Show a value after 2 agreeing gaps marked as provisional.
- **Avoid:** Saying it's instantaneous.

**Q13.7 · L3 · ★★★ Instantaneous vs averaged heart rate?**
- **Short:** Instantaneous: one gap. Mine is the median of the last 5 gaps, about 4 seconds of beats, and the phone gets the value seen most often in each second.
- **Detailed:** A real change of more than 10 bpm needs 3 agreeing gaps before the stored gaps are replaced; smaller changes move the median within 2–3 beats. There is no further smoothing.
- **Code:** `median_gap`; sketch `most_common_reading`.
- **Follow-up:** "Is that acceptable?" → For a resting and walking display yes; for interval training you'd want faster tracking.
- **Avoid:** Calling the displayed value instantaneous.

**Q13.8 · L4 · ★★★ How accurate is it?**
- **Short:** I don't know: I have no reference device. I can say it reports 84.5–85.7 bpm, valid 81% of the time, on the sitting recording; standing, calm stretches read 100–117 when I counted 108 by hand; an object with no pulse at the current LED setting gives nothing.
- **Detailed:** Coverage and ranges are facts from replaying the real code; accuracy requires a simultaneous reference. A known risk: recordings at the old dim LED setting with no pulse gave false 120–130 bpm values through the current code.
- **Code:** `replay/ppg_replay`.
- **Follow-up:** "Then why should we believe 85 bpm?" → It is consistent with the spectrum's main line (about 1.4 Hz) and with what I felt on my pulse while watching the live viewer; that supports plausibility, not accuracy.
- **Avoid:** any percentage accuracy claim.

---

## 14. Mathematics

**Q14.1 · L2 · ★★★★ Convert a raw accelerometer value of 12288 to g.**
- **Short:** 12288 / 8192 = 1.5 g.
- **Detailed:** At ±4 g the 16-bit range gives 8192 counts per g; the code divides by `8192.0f`.
- **Code:** `IMU.cpp` line 69.
- **Follow-up:** "And raw −4096?" → −0.5 g.
- **Avoid:** dividing by 16384 (that's ±2 g).

**Q14.2 · L2 · ★★★★ Compute the magnitude of (0.3, 0.4, 0.866) g.**
- **Short:** 1.0 g: that's just gravity seen in a tilted orientation, which is why the magnitude is orientation-independent.
- **Detailed:** Any orientation at rest gives |a| = 1 g; only changes in the total force (arm swing, jolts) move it away from 1. The sketch's motion check uses exactly this: more than 0.15 g away from 1 g means the arm is moving.
- **Math:** $\sqrt{0.09 + 0.16 + 0.75} = \sqrt{1.0} = 1.0$ g.
- **Code:** sketch line 121.
- **Follow-up:** "What does the baseline subtraction leave?" → About 0, so no step.
- **Avoid:** thinking a tilt produces a step.

**Q14.3 · L3 · ★★★★ What is the time constant of `IR_baseline = IR_baseline + 0.02f * ((float)ir - IR_baseline)`?**
- **Short:** 0.5 seconds: slow enough to keep the heartbeat out of the baseline, fast enough to follow pressure changes.
- **Detailed:** After a step change, the error shrinks by (1−α) each sample: 63% after 1/α samples, 95% after about 3/α, 99% after about 4.6/α.
- **Math:** τ ≈ 1/α = 50 samples = 0.5 s; −3 dB at 0.322 Hz.
- **Code:** `HeartRate.cpp` line 201.
- **Follow-up:** "How long to settle to 1%?" → $(1-\alpha)^n = 0.01$ gives $n = \ln 0.01/\ln 0.98 \approx 228$ samples ≈ 2.3 s, which is why contact is only judged after 200 samples.
- **Avoid:** confusing the time constant with the full settling time.

**Q14.4 · L3 · ★★★ The stride search finds 128 samples, and the previous second found 120. Is it walking?**
- **Short:** The stride agrees (8 samples is within 15% of 120 = 18), so if the score is at least 0.15 and the average rotation at least 25 °/s, yes. It adds 200/128 = 1.56 steps; cadence 12000/128 = 93.75 spm.
- **Detailed:** The tolerance is relative to the previous stride, so slower walkers get a larger absolute window.
- **Math:** $|128-120| = 8 \le 0.15 \times 120 = 18$.
- **Code:** `Steps.cpp` lines 167–175.
- **Follow-up:** "And 150 after 120?" → 30 > 18: not walking this second; its steps are held if the wrist is swinging.
- **Avoid:** using 15% of the *new* stride (the code uses the previous one).

**Q14.5 · L3 · ★★★★ A gap of 80 samples is measured. What heart rate, and what is the resolution there?**
- **Short:** 75 bpm, with roughly 1 bpm steps.
- **Detailed:** Because bpm ∝ 1/gap, the resolution gets coarser at high heart rates: one-sample steps are 0.27 bpm at 40 bpm but 3.7 bpm at 150 bpm.
- **Math:** 6000/80 = 75 bpm; neighbours 6000/79 = 75.95 and 6000/81 = 74.07, so about ±1 bpm.
- **Code:** `HeartRate.cpp` line 114.
- **Follow-up:** "At 150 bpm?" → gap 40, step 3.7 bpm.
- **Avoid:** forgetting the resolution is non-uniform (it's 1/gap).

**Q14.6 · L3 · ★★★ Compute the cutoff of α = 0.045 approximately and exactly.**
- **Short:** About 0.73 Hz. That is slightly *above* 40 bpm (0.67 Hz), which is why the whole chain passes 40 bpm at only 0.38.
- **Detailed:** Exact: cos ω_c = 1 − α²/(2(1−α)) = 1 − 0.002025/1.91 = 0.99894, ω_c = 0.04606 rad/sample, f_c = 0.04606 × 100/2π = 0.733 Hz.
- **Math:** approximate $0.045 \times 100/2\pi = 0.716$ Hz; exact 0.733 Hz.
- **Code:** `HeartRate.cpp` lines 205–208.
- **Follow-up:** "Is that a problem?" → For very slow hearts, yes; it was a trade-off against drift.
- **Avoid:** Forgetting that the chain multiplies the attenuation of three high-pass stages at low frequency.

**Q14.7 · L3 · ★★★ How many floating-point operations does the stride search need?**
- **Short:** About 250,000 multiply-adds once a second, roughly 20 ms on the ESP32 (estimated): the heaviest job in the firmware, but well inside the 320 ms the PPG FIFO can buffer.
- **Detailed:** Per lag: 3 axes × 2 passes × 300 samples, with index wrap checks; 141 lags plus one double check; one square root and division per lag. The heart-rate work per sample is about 15 filter operations, a 10-term sum and a 41-sample minimum search.
- **Math:** 142 × 3 × 600 ≈ 256,000 loop iterations.
- **Code:** `Steps::correlation`.
- **Follow-up:** "How could you make it cheaper?" → Search only near the last stride, keep running sums, or use the magnitude of the acceleration at 50 Hz.
- **Avoid:** Claiming a measured execution time on the ESP32 (it hasn't been measured).

**Q14.8 · L4 · ★★ Estimate the battery life.**
- **Short:** I can show the method, but I haven't measured the current, so I won't quote a number as a result.
- **Detailed:** Average current = Σ I_k·t_k/T over the states (CPU active, radio events, LED pulses); battery capacity is derated (η ≈ 0.8–0.9) for cut-off voltage and ageing. The planned battery is a 9 V Li-ion of 1100 mAh (9.9 Wh), through a buck converter to 5 V.
- **Math:** energy-based: $t = E\eta/P$; e.g. 9.9 Wh × 0.85 / (5 V × 0.12 A) ≈ 14 h, **if** the board draws 120 mA, which I haven't measured.
- **Code:** Not applicable.
- **Follow-up:** "Why a buck converter?" → The board's linear regulator would draw the same current from 9 V and burn the difference as heat, cutting the battery life by about a third.
- **Avoid:** presenting an assumed current as fact.

---

## 15. C++ programming

**Q15.1 · L1 · ★★★★ Why `uint32_t` for times?**
- **Short:** `millis()`/`micros()` return 32-bit unsigned values; using the same type keeps unsigned wrap-around arithmetic exact.
- **Detailed:** Unsigned arithmetic wraps modulo 2³² by definition, so `now - then` is the true elapsed time even if `now` has wrapped past zero, provided less than 2³² units have passed.
- **Code:** Sketch lines 30–34.
- **Follow-up:** "What if you used `int`?" → Signed overflow is undefined behaviour in C++; the wrap trick relies on unsigned arithmetic.
- **Avoid:** "uint32_t is faster".

**Q15.2 · L2 · ★★★★ Explain `(int32_t)(current_time_us - next_imu_time_us) >= 0`.**
- **Short:** Unsigned subtraction modulo 2³² gives the wrapped difference; casting to signed tells you whether the deadline is in the past (≥ 0) or the future (< 0), correct even across the 71.6-minute wrap.
- **Detailed:** Example: deadline 4,294,967,290 and now 5 give an unsigned difference of 11, signed +11: due. A deadline 100 µs in the future gives 4,294,967,196 unsigned, −100 signed: not due.
- **Code:** sketch line 62.
- **Follow-up:** "When does it fail?" → If the deadline is more than 2³¹ µs (35.8 min) away.
- **Avoid:** Writing `if (now >= deadline)`, which fails at the wrap.

**Q15.3 · L2 · ★★★ What does the `f` in `0.02f` do?**
- **Short:** Makes the literal a `float`; without it it's a `double`, and the whole expression would be promoted to slow software double precision.
- **Detailed:** C++ promotes mixed float/double arithmetic to double; with all-float operands the compiler emits FPU instructions.
- **Code:** `HeartRate.cpp` line 201: `0.02f`.
- **Follow-up:** "How would you check?" → Look at the disassembly, or time a loop of each.
- **Avoid:** Thinking the `f` only affects printing.

**Q15.4 · L2 · ★★★ What does `static const` mean at file scope?**
- **Short:** A constant visible only in that file (internal linkage), usually placed in flash, costing no RAM.
- **Detailed:** `static` at namespace scope gives internal linkage (the name is not visible to the linker from other files), so `MIN_CORRELATION` in `Steps.cpp` can't clash with another file's constant.
- **Code:** `Steps.cpp` lines 5–13.
- **Follow-up:** "Why not `#define`?" → A typed constant is checked by the compiler and scoped; the project style keeps settings as `static const`.
- **Avoid:** Saying `static` here means "keeps its value between calls" (that's for local variables).

**Q15.5 · L3 · ★★★★ Why `(int16_t)` in `(int16_t)((high_byte << 8) | low_byte)`?**
- **Short:** The sensor sends two's-complement values; the cast reinterprets the 16-bit pattern as signed so 0xE000 becomes −8192 instead of 57344.
- **Detailed:** `(high_byte << 8) | low_byte` is computed as `int` (0–65535); casting to `int16_t` keeps the 16-bit pattern and interprets bit 15 as the sign.
- **Code:** `IMU.cpp` line 65.
- **Follow-up:** "What if you cast to `uint16_t`?" → Negative accelerations would appear as ~8 g positive values.
- **Avoid:** Saying the cast changes the bits.

**Q15.6 · L3 · ★★★ What is a reference parameter and where do you use one?**
- **Short:** `float&` passes the caller's variable itself, not a copy. `SpO2::filter` uses references so the same function updates the red or the IR state.
- **Detailed:** Without references the function would need to return five values or take pointers; with them, `filter(red, red_baseline, ..., red_pulse_energy)` updates the red state in place.
- **Code:** `SpO2.cpp` lines 59–95.
- **Follow-up:** "Pointer vs reference?" → A reference can't be null or reseated; cleaner when the argument must exist.
- **Avoid:** Saying references copy the data.

**Q15.7 · L3 · ★★ What are include guards?**
- **Short:** `#ifndef X_H / #define X_H / #endif` stops a header's content from being compiled twice in the same translation unit (duplicate class definitions).
- **Detailed:** The Arduino build includes headers from several files; `Bluetooth.h` includes `Arduino.h`, which others include too. Guards make repeated inclusion harmless.
- **Code:** `IMU.h` lines 1–2, 24.
- **Follow-up:** "Alternative?" → `#pragma once` (widely supported, not standard).
- **Avoid:** Confusing include guards with linking errors (duplicate definitions across `.cpp` files are a separate issue).

**Q15.8 · L3 · ★★★ Do you use dynamic memory?**
- **Short:** Not in project code: all objects are globals (static storage) and buffers are fixed arrays. No `new`, no `malloc`, so no fragmentation or allocation failures. NimBLE uses the heap internally.
- **Detailed:** Static allocation means the memory map is known at link time (44,892 B globals reported by the build); the stack holds small local arrays.
- **Code:** `HeartRate::median_gap` (`int sorted_gaps[GAP_COUNT]` on the stack).
- **Follow-up:** "What's the largest stack use?" → Small: `sorted_gaps[5]`, `packet[20]`, `raw[7]`; the big arrays are members of the global objects.
- **Avoid:** Saying "no memory is allocated".

---

## 16. Source code implementation

**Q16.1 · L2 · ★★★★ What does `loop()` do on every pass?**
- **Short:** Check the IMU deadline (read, update steps, check for motion); retry the pulse sensor if it is missing; drain the PPG FIFO into `heart` and `oxygen` and count their values; reset them if the FIFO overflowed; once a second send the most common values and the diagnostics and check advertising; `delay(1)`.
- **Detailed:** The motion flag is computed every pass but is false while `PAUSE_WHEN_MOVING` is off.
- **Code:** Sketch lines 99–194.
- **Follow-up:** "What runs most often?" → The FIFO poll: every pass.
- **Avoid:** Saying `loop()` runs every 10 ms.

**Q16.2 · L3 · ★★★★ Why `next_imu_time_us += IMU_PERIOD_US` instead of `= now + period`?**
- **Short:** `+=` keeps a fixed 10 ms grid regardless of how late each read was, so the average stays 100 Hz; `now + period` would add every lateness and drift below 100 Hz.
- **Detailed:** With `+=`, if one read is 0.3 ms late the next deadline is still on the 10 ms grid; with `now + period`, the next is 10.3 ms after the previous, and the rate becomes 1/(10 ms + lateness).
- **Code:** Sketch line 62.
- **Follow-up:** "Then why do you use `now + period` for printing?" → A few ms of drift in a 10 Hz status line doesn't matter.
- **Avoid:** Saying they're equivalent.

**Q16.3 · L3 · ★★★★ Why is there a second check right after `+=`?**
- **Short:** If the loop stalled more than one period, the deadline is still in the past; without the resync it would fire several reads back to back. It skips the missed slots instead.
- **Detailed:** Example: 25 ms stall: the deadline is 15 ms in the past after `+=`, so it is reset to now + 10 ms; the two missed samples are skipped.
- **Code:** Sketch lines 103–108.
- **Follow-up:** "Does skipping hurt the steps?" → The step timing uses `millis()`, so intervals stay correct; filters see a small gap.
- **Avoid:** Saying the IMU samples are buffered (they're not: only the latest register values exist).

**Q16.4 · L3 · ★★★ Why is `heart.update` called before `oxygen.update`?**
- **Short:** `oxygen.update` takes `heart.valid` as `pulse_valid`; calling heart first means oxygen sees the decision for the current sample.
- **Detailed:** The validity of the oxygen estimate depends on the heart-rate decision; calling it after ensures it sees the current state for each sample.
- **Code:** Sketch lines 147–148.
- **Follow-up:** "What if swapped?" → The oxygen code would use the previous sample's `heart.valid`, a negligible 10 ms difference, but conceptually wrong.
- **Avoid:** Saying they're independent.

**Q16.5 · L3 · ★★★★ What does `forget_beats` do, and when is it called instead of `reset`?**
- **Short:** It clears the beats, gaps and the rate but keeps the filters. It is called when contact is lost and when no new gap came for 10 s; `reset` (everything, filters too) is for clipped samples, FIFO overflow and the sensor retry.
- **Detailed:** Keeping the filters means a weak stretch or a short lift doesn't force 2 s of settling again; a clipped sample or a hole in the data does, because the filter states would be wrong.
- **Code:** `HeartRate.cpp` lines 57–69, 236–248.
- **Follow-up:** "Why `last_beat_sample = -1`?" → So the next gap is only measured from a beat found after the reset, never across the gap.
- **Avoid:** Saying the filters restart whenever the rate is lost.

**Q16.6 · L3 · ★★★ Why does the low-amplitude branch keep the rate?**
- **Short:** So a pulse hovering around the 12-count limit doesn't make the value blink: the rate is held, no beats are looked for, and only after 10 s without a new gap is it marked as not valid.
- **Detailed:** The beat window keeps filling while the pulse is small, so the beat test can resume immediately when it grows again.
- **Code:** `HeartRate.cpp` lines 259–262.
- **Follow-up:** "Could a held value be wrong?" → It is the last value that passed all the checks; the app shows it in grey with its time when it isn't live.
- **Avoid:** Saying the value disappears whenever the pulse is weak.

**Q16.7 · L3 · ★★★ How does `Steps` avoid counting each step twice?**
- **Short:** Two ways: the shortest stride allowed is 0.8 s, longer than one step at normal speed; and if twice the found lag scores within 0.1 of it, twice the lag is taken as the stride.
- **Detailed:** A single step partly repeats the movement, so its lag sometimes scored slightly higher than the stride. Without the check, those seconds counted 2.5 steps instead of 1.25.
- **Code:** `Steps.cpp` lines 158–164.
- **Follow-up:** "Could it then halve a real fast walk?" → If the true stride were under 1.1 s and twice it scored almost as well, yes; on the recorded walk it didn't.
- **Avoid:** Saying the peak timing rules prevent it (that was the earlier version).

**Q16.8 · L3 · ★★ What does `Bluetooth::send` do when no phone is connected?**
- **Short:** It still builds the packet and calls `setValue` (so a later read gets fresh data) but skips `notify()`.
- **Detailed:** `setValue` stores the bytes in the GATT table; a client that later reads (or subscribes and reads) gets the latest values.
- **Code:** `Bluetooth.cpp` lines 131–135.
- **Follow-up:** "Is that wasteful?" → Negligible: 20 bytes once a second.
- **Avoid:** Saying packets are queued for later delivery.

---

## 17. Object-oriented programming

**Q17.1 · L1 · ★★★★ What classes are there?**
- **Short:** `IMU`, `MAX30102`, `Steps`, `HeartRate`, `SpO2`, `Bluetooth` (with a nested `ServerCallbacks`).
- **Detailed:** Drivers: IMU, MAX30102. Algorithms: Steps, HeartRate, SpO2. Communication: Bluetooth. Each has a header (declaration) and a source file (definition).
- **Code:** `HealthWatch/src/*.h`.
- **Follow-up:** "Any classes in the app?" → `BluetoothManager`, `HistoryStore` (classes), `WatchSnapshot` (struct), enums.
- **Avoid:** Counting the sketch as a class.

**Q17.2 · L2 · ★★★★ Where do you use encapsulation?**
- **Short:** Filter states, buffers and counters are private; only results are public. The sketch can't corrupt the algorithm's state.
- **Detailed:** E.g. `HeartRate::beat_gaps`, `last_beat_sample`, `ignored_count` are private: only `update()` and `reset()` change them, so the algorithm's invariants hold (for example, `gap_count` never exceeds 5).
- **Code:** `HeartRate.h` lines 8–43.
- **Follow-up:** "Why are `ax, ay, az` public then?" → Simple read access for a tiny driver; getters would add boilerplate. A trade-off. `HeartRate` does use one getter, `baseline()`, for the diagnostics.
- **Avoid:** Saying encapsulation is just "using classes".

**Q17.3 · L2 · ★★★ What does the constructor of `HeartRate` do?**
- **Short:** Calls `reset()`, so the object is valid from creation; it does no I/O because global objects are constructed before `setup()`.
- **Detailed:** The global `heart` is constructed during C++ static initialisation, before `setup()`; `reset()` only touches memory.
- **Code:** `HeartRate.cpp` lines 19–21.
- **Follow-up:** "Why not initialise the I2C sensors in constructors?" → `Wire.begin()` hasn't run yet, and constructor order across files is unspecified.
- **Avoid:** Saying the constructor starts the sensor.

**Q17.4 · L3 · ★★★ Where is inheritance used?**
- **Short:** Only `Bluetooth::ServerCallbacks : public NimBLEServerCallbacks`, overriding `onConnect` and `onDisconnect`: the library's way to call back into my code.
- **Detailed:** NimBLE defines virtual callbacks with default empty implementations; overriding two of them lets the library notify the class of connection events.
- **Code:** `Bluetooth.h` lines 13–21.
- **Follow-up:** "Why a nested class?" → It's an implementation detail of `Bluetooth`; nesting keeps it private.
- **Avoid:** Saying the project uses inheritance between its own classes.

**Q17.5 · L3 · ★★★ What is the relationship between the sketch and the classes?**
- **Short:** Composition: the sketch owns one global instance of each and passes values between them. The only class that sees another is `Bluetooth`, whose `send_diagnostics` reads a `const HeartRate&`.
- **Detailed:** The sketch reads public results from one object and passes them as arguments to another (`oxygen.update(ppg.red, ppg.ir, heart.valid, wrist_moving)`), so dependencies are explicit and one-way.
- **Code:** Sketch lines 145–148.
- **Follow-up:** "Why not give SpO2 a pointer to HeartRate?" → Looser coupling; `SpO2` stays testable alone.
- **Avoid:** Saying the classes call each other.

**Q17.6 · L3 · ★★ Why are `find_beat()` and `Steps::correlation()` private?**
- **Short:** They're internal steps of the algorithms; nobody outside needs them, and keeping them private lets me change them freely.
- **Detailed:** Private member functions can be changed without affecting users; only `reset()` and `update()` form the public interface.
- **Code:** `HeartRate.h` lines 40–43, `Steps.h` line 25.
- **Follow-up:** "How do the dump tools call them then?" → `#define private public` before including the header, a study-tool trick, not for production.
- **Avoid:** Saying private members can't be tested.

**Q17.7 · L4 · ★★ Would you make an abstract sensor interface?**
- **Short:** With two different sensors with different data, an interface would add abstraction without reuse. If I added several PPG sensors, an interface (`read()`, `available()`) would make sense.
- **Detailed:** An interface pays off when several implementations share the same use: e.g. different PPG chips feeding the same `HeartRate`.
- **Code:** Not applicable.
- **Follow-up:** "What does `HeartRate` already depend on?" → Only a `uint32_t` per sample: it's already decoupled from the sensor.
- **Avoid:** Adding abstractions for their own sake.

**Q17.8 · L3 · ★★ Why `override`?**
- **Short:** The compiler checks the function really overrides a virtual base function; a signature typo would otherwise create a new function that is never called.
- **Detailed:** In NimBLE 2.x the callback signatures include `NimBLEConnInfo&`; with `override`, an old signature would be a compile error instead of a silently unused function.
- **Code:** `Bluetooth.h` lines 19–20.
- **Follow-up:** "What does `virtual` do?" → Calls are resolved at run time to the derived class's function.
- **Avoid:** Saying `override` is required to override (it's a check).

---

## 18. Software architecture

**Q18.1 · L2 · ★★★★ Describe the architecture.**
- **Short:** Layered: drivers (IMU, MAX30102), algorithms (Steps, HeartRate, SpO2), communication (Bluetooth), and a cooperative scheduler in `loop()`; the phone app is separate: manager, store, views.
- **Detailed:** Firmware: a hardware abstraction (drivers), signal processing (algorithms), communication, and the scheduler; the app: model (`WatchSnapshot`), services (`BluetoothManager`, `HistoryStore`), views (`ContentView`).
- **Code:** See the class diagram.
- **Follow-up:** "Where would you add a new sensor?" → A new driver class and a call in `loop()`; no other module changes.
- **Avoid:** Describing files instead of responsibilities.

**Q18.2 · L3 · ★★★★ Why separate the algorithms from the hardware?**
- **Short:** The algorithm classes include no hardware headers, so they compile on a PC: the replay tool runs the production `HeartRate.cpp` on recordings. That's how I tuned and tested them.
- **Detailed:** Hardware-independent algorithms + deterministic inputs make the results reproducible: the same CSV always gives the same output, which made tuning and the restyle verification possible.
- **Code:** `replay/build.sh`.
- **Follow-up:** "How did you verify the restyle didn't change behaviour?" → Replayed all recordings through the old and new code and compared outputs bit for bit.
- **Avoid:** Saying separation is only for readability.

**Q18.3 · L3 · ★★★ How would the code look in a single `.ino`?**
- **Short:** Shorter to set up but untestable off-device, harder to read and change; algorithms would be tangled with `Wire` and `millis()`.
- **Detailed:** Shared global state, no unit boundaries, and longer compile-edit cycles; also no way to compile only the algorithms on a PC. Replacing the heart-rate and step methods completely would have touched everything.
- **Code:** Not applicable.
- **Follow-up:** "Is there any advantage?" → Fewer files for a tiny demo; but not at this size.
- **Avoid:** Saying it wouldn't work.

**Q18.4 · L3 · ★★★ How do you debug the algorithms?**
- **Short:** `replay/debug_firmware.py` flashes a temporary copy of the firmware that streams raw samples over USB, then restores the normal one. With it: `capture_ppg.py` records, `live_pulse.py` shows the pulse, the beats and the rate live in the browser, and `filter_stages.py` shows every filter stage. Recordings are replayed through the same code with `ppg_replay`, and `docs/tools/dump_*.cpp` print the internal states.
- **Detailed:** The normal firmware has no Serial code at all, so nothing debug-related ships. On the phone, the diagnostics characteristic reports why there is or isn't a heart rate once a second, shareable as CSV.
- **Code:** `replay/`, `docs/tools/`, `Bluetooth::send_diagnostics`.
- **Follow-up:** "Why a copy and not a debug flag?" → So the normal firmware stays clean and identical to what I present; the script patches a temporary copy and puts the original back.
- **Avoid:** Saying you debugged only with prints.

**Q18.5 · L4 · ★★ What would you change for maintainability?**
- **Short:** Constants describing the sample rate in one place (derive the sample counts from `SAMPLE_RATE_HZ`), unit tests for each class, and a protocol definition shared between firmware and app.
- **Detailed:** Right now 100 Hz is implicit in `6000.0f`, `MIN_GAP`, `BEAT_HALF_WIDTH`, `HOLD_SAMPLES` and in `Steps` (`WINDOW`, `MIN_LAG`, `12000.0f`); a single `SAMPLE_RATE_HZ` would prevent silent errors if the rate changed.
- **Code:** `HeartRate.cpp`, `Steps.cpp` constants.
- **Follow-up:** "Unit tests?" → Feed synthetic pulses with a known gap to `HeartRate` and assert the bpm; the recorded walk to `Steps` and assert 86.
- **Avoid:** Proposing a rewrite.

**Q18.6 · L3 · ★★ Why a polling loop and not tasks?**
- **Short:** Simple, deterministic, no locking. The workload is small; the FIFO absorbs timing jitter. Tasks or interrupts would matter for low power.
- **Detailed:** A cooperative loop has no preemption among my jobs, so no data races between them; the cost is that a slow job delays the others.
- **Code:** `loop()`.
- **Follow-up:** "What if the stride search took 20 ms?" → It does, roughly, once a second: one or two IMU slots are late and resynced; the FIFO absorbs the PPG.
- **Avoid:** Saying there's no concurrency at all (NimBLE runs in its own task).

**Q18.7 · L3 · ★★ How is configuration managed?**
- **Short:** As `static const` settings at the top of each file, named in capitals with units and an aligned comment. No run-time configuration.
- **Detailed:** Settings are compile-time constants; changing them means recompiling, which is fine for a prototype. `PAUSE_WHEN_MOVING` is a compile-time switch.
- **Code:** Top of each `.cpp`.
- **Follow-up:** "Run-time configuration?" → A BLE write characteristic could set them.
- **Avoid:** Saying values are hard-coded "magic numbers" (they're named constants).

**Q18.8 · L4 · ★★ What are the single points of failure?**
- **Short:** The I2C bus (one stuck device blocks both), the `loop()` (a long block delays everything; the FIFO allows 320 ms), and the BLE link (no storage on the watch).
- **Detailed:** The I2C bus is shared; `loop()` is the only scheduler; the phone is the only storage; the IMU is only checked at boot (the PPG is retried every 2 s while missing).
- **Code:** Not applicable.
- **Follow-up:** "How would you reduce the bus risk?" → An I2C bus-recovery routine (toggle SCL) and periodic re-initialisation.
- **Avoid:** Saying there are none.

---

## 19. Mobile application

**Q19.1 · L1 · ★★★★ What is the app written in?**
- **Short:** Swift with SwiftUI for the screens, CoreBluetooth for BLE, Charts for the graph and Codable/JSON for storage.
- **Detailed:** SwiftUI views are functions of state; `@Published` properties in `ObservableObject` classes drive updates; `@MainActor` keeps them on the main thread.
- **Code:** `ios/HealthWatch/*.swift`.
- **Follow-up:** "Which iOS version?" → iOS 17 target.
- **Avoid:** Saying it's UIKit.

**Q19.2 · L2 · ★★★★ How does the app find and connect to the watch?**
- **Short:** It scans for peripherals advertising the HealthWatch service UUID, the user taps one, it connects, discovers the service and both characteristics, subscribes to notifications and reads each once.
- **Detailed:** Filtering the scan by the service UUID shows only HealthWatch devices; discovery of services and characteristics is also filtered to our UUIDs.
- **Code:** `BluetoothManager.swift` lines 69–97, 138–219.
- **Follow-up:** "What does `readValue` add?" → An immediate first value instead of waiting up to a second for a notification.
- **Avoid:** Saying pairing happens (it doesn't).

**Q19.3 · L3 · ★★★★ How does it decode the packet?**
- **Short:** `WatchSnapshot.decode` checks the length (20), version (1) and the enum values, reads little-endian integers with `read_uint16`/`read_uint32`, and sets heart rate and SpO₂ to `nil` unless their flag bits are set.
- **Detailed:** `read_uint32(i)` = b[i] | b[i+1]<<8 | b[i+2]<<16 | b[i+3]<<24; the flags byte gives booleans with `flags & bit != 0`.
- **Code:** `BLEProtocol.swift` lines 76–115.
- **Follow-up:** "What if the firmware changes the layout?" → Bump the version byte; the decoder rejects unknown versions.
- **Avoid:** Saying it parses text or JSON from the watch.

**Q19.4 · L2 · ★★★ How does the UI update?**
- **Short:** `snapshot` is `@Published` in an `ObservableObject`; SwiftUI views that read it re-render automatically when it changes.
- **Detailed:** `BluetoothManager` is injected as an `@EnvironmentObject`; when `snapshot` changes, SwiftUI recomputes the bodies that read it and diffs the result.
- **Code:** `BluetoothManager.swift` line 9; `ContentView.swift`.
- **Follow-up:** "Why `@MainActor`?" → UI state must change on the main thread.
- **Avoid:** Saying you refresh the screen with a timer.

**Q19.5 · L3 · ★★★ How are steps for "today" computed?**
- **Short:** The watch sends steps since boot; the app sums the increases between consecutive records of the same watch received today, plus the live packet, ignoring decreases (reboots).
- **Detailed:** Because the watch's count is cumulative since boot, differences between records are steps; a decrease means a reboot and is ignored; the live packet extends the total between stored records (one per minute).
- **Code:** `HistoryStore.swift` lines 271–291.
- **Follow-up:** "Steps while disconnected?" → Added on reconnection to the day of receipt.
- **Avoid:** Saying the watch sends daily totals.

**Q19.6 · L3 · ★★★ What is stored and for how long?**
- **Short:** One snapshot per minute (or every packet in detailed mode), up to 10,000 records (~7 days), in `snapshots.json`; saved at most every 5 s and when backgrounded.
- **Detailed:** JSON via `Codable`; `CodingKeys` keep the original key names so older files still load; writes are atomic (temporary file then swap).
- **Code:** `HistoryStore.swift`.
- **Follow-up:** "Why one per minute?" → 2 packets/s would fill 10,000 records in ~1.4 hours.
- **Avoid:** Saying it uses a database.

**Q19.7 · L3 · ★★★ What happens on disconnection?**
- **Short:** The live `snapshot` becomes `nil`, the last heart rate and SpO₂ stay on screen in grey with "Last at ...", and the app asks iOS to connect again; the request never times out, so it reconnects as soon as the watch is back. Only tapping Disconnect stops that.
- **Detailed:** Before, the app gave up after one 10 s attempt ("Reconnect timed out"). `manual_disconnect` distinguishes a user's disconnect from a dropped link. The history keeps the stored records; the watch keeps counting.
- **Code:** `BluetoothManager.swift` lines 100–119, 151–184.
- **Follow-up:** "Does it work in the background?" → Not configured: the app has no Bluetooth background mode, so it reconnects when it is in the foreground.
- **Avoid:** Saying data is buffered on the watch.

**Q19.8 · L4 · ★★ Why process on the watch and not the phone?**
- **Short:** 40 B/s instead of ~2 kB/s, it works without the phone, and the radio stays mostly idle; the cost is that changing the algorithm needs a firmware update.
- **Detailed:** Raw streaming would need ~2 kB/s and the phone running all the time; local processing makes the watch self-contained.
- **Code:** `Bluetooth::send` vs the raw stream of the debug copy.
- **Follow-up:** "When would raw streaming be better?" → For research data collection or algorithms too heavy for the MCU; that is how I recorded the test data, over USB.
- **Avoid:** Saying BLE can't carry the raw data (it could, with a larger MTU).

---

## 20. Testing and validation

**Q20.1 · L2 · ★★★★ How did you test the heart-rate algorithm?**
- **Short:** I recorded raw red/IR traces with a temporary debug firmware and replayed them through the exact `HeartRate.cpp` on my laptop. Sitting wrist: valid 81% of the time, 84.5–85.7 bpm; an object with no pulse at the current LED setting: 0%. I also watched the beats live against my own pulse, and counted my pulse by hand once while standing (108).
- **Detailed:** The replay tool compiles the firmware file for the Mac; the dump tool exposes internal states for the figures; the live viewer marks every beat the code finds. Each change (average length, minimum pulse, LED current) was tried on all recordings before flashing.
- **Code:** `replay/ppg_replay.cpp`, `replay/live_pulse.py`, `docs/tools/dump_heartrate.cpp`.
- **Follow-up:** "Is that accuracy?" → No, it's coverage and plausibility; there was no reference device.
- **Avoid:** calling coverage "accuracy".

**Q20.2 · L3 · ★★★★ How would you validate heart-rate accuracy?**
- **Short:** Record simultaneously with a chest strap (ECG-based) at rest, walking and after exercise; align in time; report MAE, RMSE and Bland–Altman bias and limits of agreement, plus coverage.
- **Detailed:** Bland–Altman plots the difference vs the mean of the two methods; the bias is the mean difference, the limits of agreement are bias ± 1.96 SD.
- **Math:** $MAE = \frac1n\sum|\hat y - y|$.
- **Code:** Not implemented (protocol only).
- **Follow-up:** "How many subjects?" → Several, with different skin tones and wrist sizes; at least tens of minutes each.
- **Avoid:** Validating against a second PPG device (use ECG-based references).

**Q20.3 · L3 · ★★★★ How would you validate the step counter?**
- **Short:** More hand-counted walks at several speeds and by several people (count error %), plus timed non-walking activities (false steps per minute); with video timestamps, precision and recall.
- **Detailed:** So far: one walk, 86 of 88 (−2.3%), taps 0, sitting 0. Separate walking accuracy (count error) from false positives (steps counted during non-walking); report per condition, not only overall.
- **Math:** precision = TP/(TP+FP), recall = TP/(TP+FN).
- **Code:** `docs/tools/dump_steps.cpp` runs the real code on recorded CSVs.
- **Follow-up:** "Why separate tuning and test data?" → The current limits were tuned on the same walk I report; a new walk would be the honest test.
- **Avoid:** Reporting only a single overall percentage.

**Q20.4 · L2 · ★★★ What is the difference between accuracy and precision?**
- **Short:** Accuracy is closeness to the true value (bias); precision is repeatability (spread). The 0.4% clock error is a bias; the one-sample gap resolution limits precision.
- **Detailed:** A biased but precise device can be calibrated (subtract the bias); an imprecise one can't be fixed by calibration.
- **Code:** Not applicable.
- **Follow-up:** "Is your step counter accurate or precise?" → On one walk it was 2.3% low; precision would need repeated walks.
- **Avoid:** Using the words interchangeably.

**Q20.5 · L3 · ★★★ How would you verify the sampling frequency?**
- **Short:** Toggle a GPIO at each IMU read and measure with an oscilloscope; for the PPG, count samples over a long interval against `micros()`: I did that from a recording and found 99.58 Hz.
- **Detailed:** A GPIO toggle measures the software read rate and jitter directly; the sensor's own rate can be inferred from its sample counts over minutes.
- **Code:** Sketch line 81 (raw stream timestamps).
- **Follow-up:** "What did you find?" → 99.58 Hz for the MAX30102 against the ESP32 clock.
- **Avoid:** Trusting the configured value without measuring.

**Q20.6 · L3 · ★★ How would you test the I2C bus?**
- **Short:** A logic analyser on SDA/SCL to see transactions, ACKs, timing and rise times; count `endTransmission` errors over hours; unplug each sensor to test the failure path.
- **Detailed:** Expect `endTransmission()` to return 2 (address NACK) when a sensor is unplugged; the loop should continue and the other sensor keep working.
- **Code:** `write_register` return values.
- **Follow-up:** "What does a stuck bus look like?" → SDA held low; all transactions fail; needs a bus-recovery sequence.
- **Avoid:** Testing only the happy path.

**Q20.7 · L3 · ★★ How would you test Bluetooth reliability?**
- **Short:** Log `sequence_number` on the phone for an hour and count gaps; test distance, obstacles, and disconnect/reconnect cycles. I did a first run: it showed advertising stopping, which I fixed, and then 6 minutes connected without a drop.
- **Detailed:** Packet loss rate = gaps / expected packets; also measure latency by timestamping on both ends. The diagnostics characteristic already carries the watch's uptime.
- **Code:** `sequence_number` in bytes 4–7; `Bluetooth::keep_advertising`.
- **Follow-up:** "What loss would you expect?" → Very low in a connection (link-layer retransmissions) until the link is about to drop.
- **Avoid:** Assuming zero loss.

**Q20.8 · L4 · ★★★ What evidence would prove the project meets its objectives?**
- **Short:** Reference-based error metrics for heart rate and steps on held-out recordings from several people, measured coverage, a BLE packet loss rate, and a measured current with a battery-life estimate.
- **Detailed:** Objectives with numbers: e.g. HR MAE ≤ 5 bpm at rest with ≥ 70% coverage; step count error ≤ 5% walking and ≤ 10 false steps per hour of desk work; packet loss < 1%.
- **Code:** Not applicable.
- **Follow-up:** "Why those numbers?" → They're targets I'd set with the supervisor; consumer devices are often evaluated around those levels.
- **Avoid:** Claiming objectives are met without them.

---

## 21. Engineering design decisions

**Q21.1 · L3 · ★★★★ What do you show when there is no current reading?**
- **Short:** The last valid value, in grey, with a hollow dot and "Last at 14:32 · Waiting for a clear pulse". I first showed nothing, but a value that disappears every few seconds was worse to read; the watch also holds the rate for 10 s without new beats.
- **Detailed:** Wrong values are kept out by the beat test, the median, the 10 bpm rule and the agreement of the first gaps; the hold only repeats a value that passed those. The packet's flag bits say whether the value is live.
- **Code:** `ContentView.swift` `ReadingStatus`; `BluetoothManager.held_heart_rate`.
- **Follow-up:** "Isn't a held value misleading?" → It is labelled with its time and colour; the graph only gets live values.
- **Avoid:** Saying "no value" means the sensor failed.

**Q21.2 · L3 · ★★★★ Why beat detection rather than autocorrelation for heart rate?**
- **Short:** I used autocorrelation first. It was robust to the waveform shape but needed several agreeing seconds, gave a value about 40% of the time, and lost it at every movement. Beats with a median recover within a second and follow the heart beat by beat.
- **Detailed:** The beat method is more sensitive to extra dips, which is why there are four defences (window test, depth, median, 10 bpm rule) and why the LED current had to go up so the pulse stands clearly above the noise.
- **Code:** `HeartRate::find_beat`, `median_gap`.
- **Follow-up:** "And for steps you went the other way?" → Yes: at the wrist each step makes several uneven bumps, so counting bumps failed (22 of 88) and the autocorrelation of the stride works (86 of 88). The right method depends on how clean the individual events are.
- **Avoid:** Saying one is universally better.

**Q21.3 · L3 · ★★★ Why first-order IIR filters and a moving average?**
- **Short:** One multiply-add and one float of state per IIR stage, always stable for 0 < α < 1, tunable by time constant. I needed drift removal, not sharp cutoffs. The moving average adds zeros that weaken a 4 Hz ripple, cheaply.
- **Detailed:** Each stage: `y = y + α(x − y)`; tuning by τ = 1/α samples; cascading gives higher-order band-passes without design tools.
- **Code:** `HeartRate.cpp` lines 200–223.
- **Follow-up:** "Downside?" → Gentle roll-offs; the heartbeat itself is attenuated (peak gain 0.66).
- **Avoid:** Saying they're optimal.

**Q21.4 · L3 · ★★★ Why a median of 5 gaps?**
- **Short:** Five gaps are about 4 seconds of beats: enough that two wrong gaps can't move the median, short enough to follow a real change within 2–3 beats.
- **Detailed:** With 3 the median tolerates only one bad gap; with 9 it would lag about 7 seconds behind a change.
- **Code:** `GAP_COUNT = 5`.
- **Follow-up:** "Why not an average?" → One missed beat (a double-length gap) would move an average of 5 by about 15 bpm; the median ignores it.
- **Avoid:** Saying the median smooths like an average.

**Q21.5 · L3 · ★★★ Why send once a second the most common value?**
- **Short:** The display doesn't need more, and within a second the rate can change at a beat; the value held for most of the second is steadier than the one that happens to be current at the moment of sending.
- **Detailed:** Every sample adds one count to its rounded value; `most_common_reading` picks the highest count and clears the counts. SpO₂ is estimated 4 times a second, and the most common of the 4 is sent.
- **Code:** sketch `most_common_reading`, `BLE_PERIOD_MS = 1000`.
- **Follow-up:** "Why not the average?" → It could produce a value that never occurred (84 and 86 give 85).
- **Avoid:** Saying the heart rate is computed once a second (it changes at each beat).

**Q21.6 · L3 · ★★★ Why a 20-byte packet with a version byte?**
- **Short:** It fits the default MTU, and the version byte lets the app reject incompatible packets.
- **Detailed:** Version 1 is checked by the decoder; flags make optional values explicit; fixed offsets make decoding trivial in Swift.
- **Code:** `Bluetooth::send`; `WatchSnapshot.decode`.
- **Follow-up:** "Why not JSON?" → Too big for one notification and slower to parse.
- **Avoid:** Saying the size is arbitrary.

**Q21.7 · L4 · ★★ Why not store data on the watch?**
- **Short:** Simplicity; the phone stores history. Steps are not lost (since-boot counter) but heart-rate history during disconnection is. Flash logging would fix it.
- **Detailed:** Flash has ~4 MB; minute summaries are ~20 B, so weeks would fit; it needs timestamps (no RTC, so uptime + sync) and a sync protocol.
- **Code:** Not implemented.
- **Follow-up:** "Wear-out?" → Batch writes to limit flash erase cycles.
- **Avoid:** Saying it's impossible.

**Q21.8 · L4 · ★★★ What trade-off did you make with the extra high-pass stages?**
- **Short:** Drift rejection vs low-heart-rate sensitivity: drift at 0.5 Hz drops from 0.82 to 0.25, but 40 bpm passes at only 0.38.
- **Detailed:** Documented with the earlier method: without the stages the strapped-wrist recording gave no valid readings at all (`archive/docs-full/PPG_TEST.md`). The beat method needs them too: drift swings would otherwise look like beats and dominate the RMS amplitude.
- **Code:** `HeartRate.cpp` lines 205–208.
- **Follow-up:** "Could you get both?" → An adaptive high-pass that follows the measured heart rate, or a narrower band once locked.
- **Avoid:** Hiding the low-HR cost.

---

## 22. Computational performance

**Q22.1 · L2 · ★★★ How much CPU does the firmware use?**
- **Short:** Not measured on the ESP32. Estimated: the stride search is about 250,000 multiply-adds once a second, roughly 20 ms, so about 2% of the CPU; the PPG work per sample is a few hundred operations. The I2C polling dominates the loop time.
- **Detailed:** Instrumentation plan: record `micros()` at the start and end of each `loop()` pass and of each `update()`, and keep max and average.
- **Code:** Not implemented.
- **Follow-up:** "Why didn't you measure it?" → It was never a bottleneck; but it's an easy addition.
- **Avoid:** Quoting an estimate as a measurement.

**Q22.2 · L3 · ★★★ What is the complexity of the algorithms?**
- **Short:** Filters O(1) per sample; the rolling average O(10) and the beat window minimum O(41) per sample; the median O(5²) per sample with a gap; the stride search O(3·W·L) = O(3 × 600 × 142) once a second.
- **Detailed:** Per sample the work is bounded by constants; once a second the stride search dominates; memory is O(HISTORY) per axis.
- **Code:** `Steps.cpp` lines 54–106, 146–164.
- **Follow-up:** "Could you make the stride search cheaper?" → Search only near the previous stride, or keep running sums per lag.
- **Avoid:** Saying everything is O(1).

**Q22.3 · L3 · ★★★ How much memory do the algorithms need?**
- **Short:** `Steps` about 6.3 KB (3 × 520 floats), `HeartRate` about 290 B, `SpO2` about 160 B, the sketch's count arrays 714 B. The stack use is small (`sorted_gaps[5]`, `packet[20]`).
- **Detailed:** The step history must hold the 3 s window plus the longest stride: 300 + 220 = 520 samples per axis.
- **Code:** `Steps.h` (`HISTORY = 520`), `HeartRate.h`.
- **Follow-up:** "Is RAM a concern?" → No: 13% of global RAM is used in total, mostly by libraries.
- **Avoid:** Forgetting that the step counter, not the heart rate, is the biggest object now.

**Q22.4 · L3 · ★★ What limits the loop rate?**
- **Short:** I2C: each `available()` call is 3 register reads (~0.29 ms), made on every pass.
- **Detailed:** Every pass calls `available()` (3 × ~0.1 ms register reads), so the loop runs at roughly 3,000 passes per second; the CPU mostly waits on I2C.
- **Code:** Sketch line 76.
- **Follow-up:** "Fix?" → Poll every 20–50 ms or use the INT pin.
- **Avoid:** Saying the algorithms limit the loop.

**Q22.5 · L4 · ★★ How could you make the stride search cheaper?**
- **Short:** Search only near the previous stride; keep running sums; decimate the acceleration to 50 Hz for the search; or use an FFT-based autocorrelation for many lags.
- **Detailed:** Searching ±20 lags around the last stride cuts the work about 3.5×; decimating to 50 Hz cuts it 4× (half the window, half the lags).
- **Code:** `Steps.cpp` line 148.
- **Follow-up:** "Risk?" → A local search can miss a real change; keep a periodic full search.
- **Avoid:** Optimising before measuring.

**Q22.6 · L3 · ★★ Would integer (fixed-point) arithmetic be better?**
- **Short:** On the ESP32 with an FPU, float is fast and clearer. On an MCU without an FPU, Q15/Q31 fixed point would be needed.
- **Detailed:** Fixed point needs careful scaling and overflow checks; with an FPU there's no speed benefit.
- **Code:** All `float` members.
- **Follow-up:** "Precision of float for IR counts?" → 24-bit mantissa: integers up to 16.7 million exactly; 262,143 fits with fractions.
- **Avoid:** Saying float is always slow on microcontrollers.

**Q22.7 · L3 · ★★ How long does an IMU read block the loop?**
- **Short:** About 0.4 ms at 400 kHz (17 bytes), plus driver overhead.
- **Detailed:** 17 bytes × 9 bits × 2.5 µs ≈ 0.38 ms plus START/Sr/STOP and driver overhead.
- **Code:** `IMU::read`.
- **Follow-up:** "At 100 kHz?" → About 1.6 ms.
- **Avoid:** Saying it's instantaneous.

**Q22.8 · L4 · ★★ What is the worst-case loop time?**
- **Short:** The pass where the stride search runs: roughly 20 ms (estimated), once a second. Not measured; I'd instrument it with `micros()` and keep a maximum.
- **Detailed:** Components: `available()` ~0.29 ms, `read()` ~0.21 ms per sample, IMU read ~0.39 ms, the stride search ~20 ms, the two BLE sends (fast; the radio work is in NimBLE's task).
- **Code:** Not measured.
- **Follow-up:** "Is the worst case dangerous?" → No: well under the 320 ms FIFO capacity; one or two IMU slots are late and resynced.
- **Avoid:** Inventing a measured worst case.

---

## 23. Power consumption

**Q23.1 · L2 · ★★★ How much current does the watch draw?**
- **Short:** Not measured. It's always running at full speed, polls I2C continuously, keeps BLE connected and pulses two 40 mA LEDs, so roughly 100 mA or more; I'd measure with a USB power meter or a shunt resistor.
- **Detailed:** Expected contributors: the CPU at 240 MHz, the radio, the USB-serial chip and regulator on the dev board, the sensors, the LEDs. A power bank with an auto-off restarted the watch, which suggests the draw is low enough for some power banks to think nothing is connected.
- **Code:** Not applicable.
- **Follow-up:** "Would the dev board affect it?" → Yes: its USB-UART chip, LED and regulator add quiescent current; a product would use a bare module.
- **Avoid:** Quoting a battery life.

**Q23.2 · L3 · ★★★ How would you reduce power?**
- **Short:** Use the FIFO almost-full interrupt and sleep in between (light sleep under 1 mA *(datasheet)*); lower the CPU frequency; reduce LED current or pulse width; lengthen the BLE connection interval; a duty-cycled IMU or its low-power accelerometer mode.
- **Detailed:** Order of impact (expected): sleep between FIFO batches, CPU frequency scaling, fewer I2C polls, BLE connection interval, LED settings.
- **Code:** Not implemented.
- **Follow-up:** "Would light sleep break BLE?" → The ESP32 supports BLE with modem sleep; it needs configuration and testing.
- **Avoid:** Suggesting deep sleep for continuous heart rate.

**Q23.3 · L3 · ★★ How much do the LEDs consume?**
- **Short:** About 1.6 mA each on average, 3.3 mA for both: more than before the change to 40 mA, but still small next to the ESP32.
- **Detailed:** LED average current ≈ peak current × pulse width × sample rate, for each LED.
- **Math:** 40 mA × 411 µs × 100 samples/s = 40 mA × 0.0411 ≈ 1.64 mA per LED (pulsed), so ≈ 3.3 mA for both (ignoring driver overhead).
- **Code:** `LED_CURRENT = 0xC8`, SPO2_CONFIG 0x67.
- **Follow-up:** "At the old 8.8 mA?" → 0.36 mA each; more light costs about 2.6 mA more in total.
- **Avoid:** Using the peak 40 mA as the average.

**Q23.4 · L3 · ★★ Does BLE dominate the power?**
- **Short:** Probably not: 40 B/s, the radio is active only during connection events. The always-on CPU and continuous I2C polling are likely larger. To be measured.
- **Detailed:** BLE connection events take a few hundred µs per interval; at a 30 ms interval that's ~1% radio duty.
- **Code:** Not applicable.
- **Follow-up:** "How to confirm?" → Measure the current with the phone connected vs disconnected.
- **Avoid:** Assuming the radio is the biggest consumer without measuring.

**Q23.5 · L3 · ★★ What is the battery-life formula?**
- **Short:** Battery life is usable capacity divided by average current; the average current is the time-weighted sum of the current in each state.
- **Detailed:** Include the derating η for usable capacity, and measure I_avg over a representative cycle.
- **Math:** $t = C\eta / I_{avg}$, with $I_{avg} = \sum I_k t_k/T$.
- **Code:** Not applicable.
- **Follow-up:** "Example?" → Hypothetically 500 mAh × 0.85 / 80 mA ≈ 5.3 h.
- **Avoid:** Presenting the example as a result.

**Q23.6 · L2 · ★ Is there battery monitoring?**
- **Short:** No battery and no measurement circuit; the board is USB powered.
- **Detailed:** A LiPo needs a charger, protection and a fuel gauge or a voltage divider into the ESP32's ADC.
- **Code:** Not implemented.
- **Follow-up:** "How would the app show it?" → A battery byte in the packet (would need a protocol version change).
- **Avoid:** Saying it runs on a battery.

**Q23.7 · L4 · ★★ Would deep sleep work with this design?**
- **Short:** Not with continuous heart-rate tracking (it loses RAM state and the BLE connection); light sleep between FIFO interrupts would.
- **Detailed:** Deep sleep powers down the CPU and RAM (except RTC memory) and drops BLE; waking requires a full boot.
- **Code:** Not implemented.
- **Follow-up:** "Where would deep sleep fit?" → A step-only mode using the IMU's own wake-on-motion.
- **Avoid:** Saying it can sleep between samples with deep sleep.

**Q23.8 · L3 · ★★ Which part would you measure first?**
- **Short:** Total board current in each state (advertising, connected, raw streaming), then the sensor modules separately.
- **Detailed:** State-by-state measurement identifies the dominant consumer and the gain from each optimisation.
- **Code:** Not applicable.
- **Follow-up:** "Tool?" → A USB power meter for averages; a shunt and oscilloscope (or a power profiler) for the time profile.
- **Avoid:** Measuring only once.

---

## 24. System limitations

**Q24.1 · L2 · ★★★★ What is the weakest part of the design?**
- **Short:** Validation: there's no ground truth for any output. Technically, wrist heart rate during motion and arm-motion false steps.
- **Detailed:** Without ground truth no output can be called accurate; technically, motion handling is the weakest: no accelerometer-based rejection for the PPG, no gyro for steps.
- **Code:** Not applicable.
- **Follow-up:** "What would you show to address it?" → The validation protocol and the replay tooling ready to evaluate it.
- **Avoid:** Naming a minor issue to avoid the real one.

**Q24.2 · L3 · ★★★★ How often is a heart rate available, and why not always?**
- **Short:** On the sitting recording, 81% of the time. It is missing before the first agreeing gaps (about 5 s), while the pulse is below 12 counts RMS for more than 10 s, and without contact.
- **Detailed:** The earlier correlation method gave about 40% on a similar recording. Standing, calm stretches give a value; long movement does not, but the held value covers up to 10 s, and the app shows the last value in grey.
- **Code:** `MIN_AMPLITUDE`, `MIN_GAPS`, `HOLD_SAMPLES`.
- **Follow-up:** "Would lowering MIN_AMPLITUDE help?" → More coverage, but the no-pulse noise reached 5.8, and dips in noise would start counting as beats.
- **Avoid:** Saying the sensor is broken.

**Q24.3 · L3 · ★★★ What happens above 150 bpm?**
- **Short:** Beats closer than 40 samples are not accepted, so at 180 bpm (33 samples) every other beat would be skipped and the gaps would be 66 samples: the watch would read about 90 bpm.
- **Detailed:** The beat test also requires the lowest point within ±20 samples, so two beats 33 samples apart can't both pass. While a rate is shown, a sudden change to 90 would first be ignored by the 10 bpm rule, but 3 agreeing gaps would then accept it.
- **Code:** `MIN_GAP = 40`, `BEAT_HALF_WIDTH = 20`.
- **Follow-up:** "Fix?" → A shorter window and minimum gap for high rates, with the step cadence used to decide.
- **Avoid:** Saying it simply reports 150.

**Q24.4 · L3 · ★★★ Can the SpO₂ value be trusted?**
- **Short:** No: it's the textbook line shifted so my resting wrist reads 97%. The shift was chosen to match an expected value, not a reference oximeter, and the ratio changes with how the sensor sits.
- **Detailed:** The unshifted line read 99–100% live once the ripple was averaged out. The ratio at rest was 0.37–0.43 (middle 0.396). A real calibration needs a reference oximeter and, for low values, controlled desaturation.
- **Code:** `SpO2.cpp` lines 178–192.
- **Follow-up:** "Why include it then?" → To demonstrate the ratio-of-ratios method end to end, clearly labelled as an estimate in the app.
- **Avoid:** Calling it a measurement.

**Q24.5 · L3 · ★★★ What happens during exercise?**
- **Short:** Steps count (walking; running is outside the stride range). The heart rate is held through movements, and calm moments give new beats; during continuous rhythmic motion it could pick up the motion's rhythm instead of the pulse. Untested.
- **Detailed:** Arm motion at 1–3 Hz overlaps the heart band; the RMS depth test and the 10 bpm rule reject most motion dips, but not a steady rhythm at a plausible rate. Walking around the house gave plausible values in use, but with no reference.
- **Code:** `PAUSE_WHEN_MOVING` (off), `find_beat`.
- **Follow-up:** "How would you detect that?" → Compare the heart rate with the step cadence; if they agree, distrust it.
- **Avoid:** Claiming it works during exercise.

**Q24.6 · L2 · ★★ Is the data private?**
- **Short:** The BLE link is unencrypted, so anyone nearby could read it; the phone stores it locally only.
- **Detailed:** Any BLE central in range can connect and subscribe; the phone stores data in the app's sandbox.
- **Code:** `Bluetooth::init`.
- **Follow-up:** "Is the phone data safe?" → Protected by iOS app sandboxing and device encryption.
- **Avoid:** Saying BLE is encrypted.

**Q24.7 · L3 · ★★ What happens if a sensor fails during operation?**
- **Short:** Reads fail (`read()` false): steps stop updating or no PPG samples arrive; but `imu_present`/`ppg_present` still report true. Only a pulse sensor missing at start is retried (every 2 s).
- **Detailed:** `imu.read()` returning false simply skips `steps.update`; the PPG loop finds no samples, so after 10 s the heart rate is no longer valid. No error is reported to the phone.
- **Code:** Sketch lines 111, 136–145.
- **Follow-up:** "Improvement?" → Count consecutive failures, clear the present flag, and retry `init()`, as is already done for a missing pulse sensor at start.
- **Avoid:** Saying the phone would show the failure.

**Q24.8 · L3 · ★★ What about different users?**
- **Short:** The limits were tuned on one person's recordings; skin tone, wrist size and gait could change performance.
- **Detailed:** PPG amplitude depends on skin pigmentation, perfusion and tissue (a smaller pulse would need more LED current); the stride and arm swing depend on gait and wear position.
- **Code:** Limits in `Steps.cpp`, `HeartRate.cpp`.
- **Follow-up:** "How to generalise?" → Data from several users, and adaptive LED current (automatic gain control).
- **Avoid:** Claiming it works for everyone.

---

## 25. Future improvements

**Q25.1 · L2 · ★★★★ What would you do with another semester?**
- **Short:** Validate against a chest strap and counted steps; use the gyroscope against arm-motion false steps; add accelerometer-based motion rejection for the PPG; interrupt-driven sampling with sleep; measure power; BLE security.
- **Detailed:** Prioritise by what blocks claims: validation first, then motion robustness (the gyro for steps, the accelerometer for PPG), then power.
- **Code:** Not applicable.
- **Follow-up:** "What would you not do?" → Add new features (fall detection) before validating the existing ones.
- **Avoid:** Listing features without priorities.

**Q25.2 · L3 · ★★★ How would you add motion artifact rejection?**
- **Short:** Part of it exists: the sketch computes a motion flag from the accelerometer and gyroscope and `HeartRate`/`SpO2` can hold their values while it is set (`PAUSE_WHEN_MOVING`), but I switched it off because measuring through movement recovered faster. Real cancellation would use an adaptive (LMS) filter with the acceleration as the noise reference.
- **Detailed:** LMS: estimate how the acceleration shows up in the PPG and subtract it; it needs the IMU and PPG samples aligned in time.
- **Code:** sketch lines 14–18, 120–134.
- **Follow-up:** "Synchronisation?" → IMU and PPG run on different clocks; align by time stamps or resample.
- **Avoid:** Assuming motion artifacts are random noise.

**Q25.3 · L3 · ★★★ How would you improve step detection?**
- **Short:** More recordings (people, speeds, other activities) to tune and test; a wider stride range for running; counting the first seconds of a walk retroactively; a small classifier on features (stride score, rotation, vertical acceleration) once there is labelled data.
- **Detailed:** The biggest risk is rhythmic non-walking motion that turns the wrist; the biggest loss is short walks (under about 5 s).
- **Code:** `Steps.cpp`.
- **Follow-up:** "Training data?" → Labelled recordings of walking and confounders from several people.
- **Avoid:** Jumping to deep learning without data.

**Q25.4 · L3 · ★★ How would you calibrate SpO₂?**
- **Short:** Simultaneous recordings with a reference oximeter across a range of saturations; fit a calibration curve $SpO_2 = a - bR$ (or quadratic) for this hardware. Below ~90% requires controlled clinical studies.
- **Detailed:** Hold the reference oximeter on a finger of the same hand, record R and the reference value at rest and during breath-holds (mild desaturation), and fit the curve; report residuals.
- **Code:** `SpO2.cpp` line 189.
- **Follow-up:** "Why not below 90%?" → Inducing hypoxia safely needs a clinical setting.
- **Avoid:** Calibrating on a single person and calling it general.

**Q25.5 · L3 · ★★ What hardware changes?**
- **Short:** A green-LED PPG sensor, a modern IMU with a hardware pedometer, a LiPo with a fuel gauge, an nRF52, and a proper enclosure with optical isolation.
- **Detailed:** Each change targets a measured weakness: green LED (wrist SNR), a modern IMU (hardware pedometer, lower power), nRF52 (power), enclosure (optical isolation and stable contact).
- **Code:** Not applicable.
- **Follow-up:** "Which first?" → The optical sensor and the enclosure: placement mattered more than LED current.
- **Avoid:** Changing everything at once.

**Q25.6 · L3 · ★★ How would you store data on the watch?**
- **Short:** Log minute summaries to flash (LittleFS) with timestamps, and sync them when the phone reconnects.
- **Detailed:** Use LittleFS in flash; write a record per minute; keep an index of unsent records; add a BLE characteristic for bulk transfer. The app's per-minute vitals format could take them directly.
- **Code:** Not implemented.
- **Follow-up:** "Timestamps without an RTC?" → Uptime plus the phone's time at sync.
- **Avoid:** Writing to flash every sample (wear).

**Q25.7 · L3 · ★★ How would you make reconnection work in the background?**
- **Short:** Reconnection already works while the app is open: after a drop it calls `connect` again, and the request stays pending until the watch is back. For the background it needs the bluetooth-central background mode, and state restoration so iOS can relaunch the app.
- **Detailed:** CoreBluetooth's `connect` never times out; with state restoration, iOS keeps the pending connection even if the app is suspended.
- **Code:** `BluetoothManager.swift` lines 111–119, 168–184.
- **Follow-up:** "Why didn't the first version reconnect?" → It tried once and gave up after 10 s; the watch had also stopped advertising, which `keep_advertising()` now fixes.
- **Avoid:** Polling with repeated scans.

**Q25.8 · L4 · ★★ Would you add HRV?**
- **Short:** The beat method gives beat-to-beat gaps, which is the starting point, but HRV needs ~1 ms precision; at 100 Hz that needs interpolating the dip position, a clean signal at rest, and validation against an ECG.
- **Detailed:** HRV metrics (RMSSD, SDNN) are computed from successive intervals; one sample (10 ms) of error is too much, and the 10 bpm rule and median, which remove odd gaps, would also remove real variability.
- **Code:** Not implemented (`find_beat` has the gaps).
- **Follow-up:** "Is the current output usable for HRV?" → No: the rate sent is the median, and gaps are whole samples.
- **Avoid:** Claiming HRV from the current output.
