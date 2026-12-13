# HealthWatch: Complete Technical Study Guide

**Purpose:** prepare you to explain, justify and defend every part of the HealthWatch project in a final presentation in front of a professor of computer and electrical engineering.

**Scope:** the current code in `HealthWatch/` (firmware), `ios/` (iPhone app) and `replay/` (desktop tools), as of the version in this repository. The archived full version in `archive/` is referred to only where it documents *why* something is the way it is.

**Companion documents** (see `README.md` for the reading order): `02` hardware and sensors, `03` DSP and filters, `04` mathematics, `05` source code, `06` question bank, `07` advanced defense, `08` code examination, `09` troubleshooting, `10` mock exams, `11`/`12` flashcards, `13` quick review, `14` study schedule.

## Contents

0. [How to read this guide, and what is actually proven](#0-how-to-read-this-guide-and-what-is-actually-proven)
1. [Project overview](#1-project-overview)
2. [Hardware summary](#2-hardware-summary)
3. [Communication protocols](#3-communication-protocols)
4. [Sampling frequency and timing](#4-sampling-frequency-and-timing)
5. [Digital signal processing summary](#5-digital-signal-processing-summary)
6. [Step detection algorithm](#6-step-detection-algorithm)
7. [Heart rate algorithm (and the SpO₂ estimate)](#7-heart-rate-algorithm-and-the-spo-estimate)
8. [Software architecture and C++](#8-software-architecture-and-c)
9. [Mobile application](#9-mobile-application)
10. [Configuration parameters and constants](#10-configuration-parameters-and-constants)
11. [Engineering design decisions](#11-engineering-design-decisions)
12. [Testing and validation](#12-testing-and-validation)
13. [What I must be able to explain without looking at the code](#13-what-i-must-be-able-to-explain-without-looking-at-the-code)
14. [Presentation defense strategy](#14-presentation-defense-strategy)
15. [References](#15-references)

---

## 0. How to read this guide, and what is actually proven

### 0.1 Status tags

| Tag | Meaning |
|---|---|
| **[Implemented, bench-tested]** | In the current code and exercised on the real board or on recordings made with it |
| **[Implemented, not validated]** | In the code, never checked against a reference, or never run on hardware in its current form |
| **[Partial]** | Part of the idea exists |
| **[Not implemented]** | The hardware could, the code does not |
| **[Theory]** | Background needed for the explanation |
| **[Future]** | Suggested improvement |
| *(datasheet)* | Manufacturer specification, quoted, not measured here |
| *(measured)* | From this project's own recordings, build output or replay |
| *(inferred)* | A technically reasonable justification; the repository does not document the original reason |

### 0.2 The evidence that exists (be honest about it)

| Claim | Evidence | Strength |
|---|---|---|
| Firmware compiles for the ESP32 | `arduino-cli compile`: 607,116 B flash (46%), 44,892 B RAM (13%) | Strong |
| Sensors respond and stream data | 9 recorded 100 Hz red/IR traces and 2 motion traces in `~/Documents/HealthWatch-traces` (not in the repository), captured with the debug firmware; daily use with the phone | Strong for acquisition |
| Heart-rate logic behaves as designed | Replay of the real `HeartRate.cpp`: sitting wrist **81% of the time valid, 84.5–85.7 bpm**; object on the sensor at the bright LED setting **0%**. One hand-counted pulse while standing: 108 bpm; the bright setting then gave 100–117 bpm on calm stretches (the earlier, dimmer setting had shown 61) | Medium: **no reference device**, one hand count |
| **Known risk** | On recordings made at the *old, dim* LED setting, the current code reports false rates of 120–130 bpm with no pulse (the 4 Hz ripple, which the 10-sample average only weakens). At the bright setting the no-pulse test gives nothing, but there is no bright recording of skin without a pulse | Open |
| SpO₂ logic behaves as designed | Formula shifted so that the live ratio at rest (median 0.396) reads 97% | Weak: no reference oximeter |
| Step logic behaves as designed | Real `Steps.cpp` on a **recorded walk: 86 of 88** hand-counted steps; tapping on a table: 0; sitting: 0 | Medium: one person, one walk |
| BLE works | Daily use with the iPhone app; a diagnostic run showed the advertising problem and the fix (6 min connected without a drop afterwards) | Medium |
| iOS app works | Builds in Xcode; runs on the phone; layout checked in the simulator | Medium |
| Current/power/battery life | **None** | Not measured |

**Sentence to remember:** *"The pipeline works end to end and behaves as designed on recordings and in use, but apart from hand counts I have no reference measurements, so I make no accuracy claims."*

---

## 1. Project overview

### 1.1 What HealthWatch is

A wrist-wearable prototype built from an **ESP32** microcontroller board (NodeMCU-32S), an **MPU6050** accelerometer/gyroscope and a **MAX30102** red/infrared optical pulse sensor, plus an **iPhone app**. The watch:

1. counts **steps** from the rhythm of the arm swing (accelerometer + gyroscope);
2. measures **heart rate** from the optical (PPG) signal, beat by beat;
3. estimates **blood oxygen (SpO₂)** from the red/infrared pulse ratio (not calibrated);
4. sends a 20-byte **Bluetooth Low Energy** packet to the phone once per second, carrying the heart rate and SpO₂ seen most often during that second;
5. the phone shows the values (holding the last one between readings), graphs the last hour, keeps 30 days of per-minute history and exports CSV.

### 1.2 Problem and objectives

- **Problem:** commercial fitness watches are closed boxes. The project builds the full chain (physical sensing, embedded acquisition, real-time signal processing, wireless transfer, mobile display) in a form that can be inspected, explained and tested line by line.
- **Objectives:** (1) acquire motion and PPG reliably at 100 Hz; (2) turn them into steps and heart rate on the device; (3) keep wrong values off the screen; (4) deliver them to a phone over BLE; (5) make every algorithm testable offline on recordings.
- **Non-objectives (say this explicitly):** medical accuracy, clinical SpO₂, fall detection (archived), battery optimisation.

### 1.3 How it operates (one paragraph you should be able to say)

`setup()` starts the I2C bus at 400 kHz and both sensors, then starts BLE advertising. `loop()` runs continuously: every 10 ms it reads the six IMU values and feeds them to `Steps::update`; on every pass it drains the MAX30102's FIFO, feeding each infrared sample to `HeartRate::update` and each red+infrared pair to `SpO2::update`, and counts how often each heart rate and SpO₂ value appears; once a second it picks the most common values, sends the 20-byte packet and the diagnostics packet, and checks that advertising is still running. If the pulse sensor did not answer at power-up, it is retried every 2 s.

### 1.4 System block diagram

![System block diagram](images/system_block.svg)

![Firmware data flow](images/architecture.svg)

### 1.5 Subsystems: inputs, outputs, responsibilities

| Subsystem | Input | Output | Responsibility |
|---|---|---|---|
| MPU6050 | wrist motion | 14 register bytes | 3-axis acceleration and rotation, 100 Hz, DLPF 44 Hz |
| `IMU` class | I2C bytes | `ax..gz` in g and °/s | configure, burst-read, convert |
| MAX30102 | light returned from skin | FIFO of 6-byte samples | red/IR PPG at 100 sps, 18-bit, 40 mA LEDs |
| `MAX30102` class | I2C bytes | `red`, `ir` counts, `overflows` | configure, count and read FIFO samples, recover from overflow |
| `Steps` | `ax..az`, `gx..gz` | `count`, `walking`, `cadence` | stride rhythm by autocorrelation, wrist-swing check |
| `HeartRate` | `ir`, `wrist_moving` | `bpm`, `valid`, `contact`, `amplitude` | filters, beat finder, median of gaps, 10 bpm rule, hold |
| `SpO2` | `red`, `ir`, `heart.valid`, `wrist_moving` | `percent`, `valid`, `ratio` | ratio of ratios, shifted textbook line, hold through movement (when the pause is on) |
| `Bluetooth` | values from `loop()` | two 20-byte GATT notifications | advertise (and keep advertising), two characteristics, pack the packets |
| Sketch `loop()` | clocks | calls everything | non-blocking scheduler, most-common value per second, sensor retry |
| iOS `BluetoothManager` | BLE notifications | `WatchSnapshot`, held values, diagnostics | scan, connect, keep reconnecting, decode |
| iOS `HistoryStore` | snapshots | records and per-minute vitals on disk | persistence, step totals, graphs' data |
| iOS `ContentView` / `HistoryView` | published values | screens | live values with last-hour graphs; day/week/month history |
| `replay/` tools | recorded CSV, or the USB stream | statistics, live views | offline tests of the same `HeartRate.cpp`/`SpO2.cpp`; live viewer and debug firmware |

### 1.6 Technologies

C++ (Arduino framework on ESP-IDF/FreeRTOS), I2C, BLE (GAP/GATT via NimBLE-Arduino 2.5.2), Swift + SwiftUI + CoreBluetooth + Charts, Python (capture, live viewer, figure tools), JSON, CSV. USB serial is used only by the debug copy of the firmware.

### 1.7 Main engineering challenges

1. **Wrist PPG is weak:** the pulse is about a tenth of a percent of the light level, drift from pressure and breathing is several times larger, and on a standing wrist the pulse shrinks to about the size of the sensor's noise (fixed by more light: 40 mA LEDs with a wider ADC range).
2. **Keeping wrong values off the screen** without losing the right ones: median of gaps, the 10 bpm rule, agreement before the first value, holding.
3. **Steps vs arm motion** with one wrist sensor: counting bumps failed (each step makes two or three); the stride rhythm plus the wrist's rotation works.
4. **Timing** without an RTOS task design: two sensors on different clocks, one polling loop.
5. **Bluetooth robustness:** advertising once stopped and the watch became invisible; the app gave up after one retry.
6. **Testability:** making firmware algorithms runnable on a PC (replay, live viewer).

### 1.8 Current limitations (memorise the top five)

1. No validation against reference devices (HR, SpO₂), only hand counts.
2. SpO₂ is not calibrated; the ratio depends strongly on how the sensor sits.
3. The 4 Hz ripple is only weakened by the 10-sample average; at the old dim LED setting it produced false 120–130 bpm readings.
4. Steps are tuned on one recorded walk of one person; walks shorter than about 5 s are not counted; running is outside the stride range.
5. No power management, no measurement of current; a power bank with auto-off restarted the watch.

Others: no BLE security; no data stored on the watch; the IMU is not calibrated (1.08 g at rest); the motion pause exists but is switched off.

### 1.9 How it relates to computer engineering

Hardware/software co-design (sensor configuration by registers), embedded C++ and memory, bus protocols (I2C, BLE), real-time scheduling, digital signal processing (IIR filters, moving averages, peak detection, autocorrelation, medians), statistics, mobile software and data serialisation, testing methodology (replaying recorded data through the production code).

### 1.10 Three verbal explanations

**30 seconds:**
> "HealthWatch is a wrist-worn prototype that counts steps and measures heart rate. An ESP32 reads an accelerometer-gyroscope and an optical pulse sensor a hundred times a second, processes the signals on the device, and sends the results to an iPhone app over Bluetooth once a second. I built every layer: sensor drivers, filters and detection algorithms, the Bluetooth protocol and the app, and I can replay recorded sensor data through the same code on my laptop to test it."

**One minute (technical):**
> "The hardware is an ESP32, an MPU6050 and a MAX30102 on one 400 kHz I2C bus. The firmware is a single non-blocking loop: every 10 ms it burst-reads the IMU, and continuously it drains the pulse sensor's 32-sample FIFO. Heart rate: the infrared signal goes through four first-order IIR stages and a 10-sample rolling average; a beat is a dip that is the lowest point within 0.2 seconds on each side and deeper than 0.8 times the pulse size; the rate is 6000 divided by the median of the last five gaps, and a gap more than 10 bpm away from the shown rate is ignored unless three such gaps agree. Steps: once a second I autocorrelate three seconds of acceleration on all three axes to find the stride, and count two steps per stride only while the wrist is really swinging, which is what rejects taps. Once a second the watch sends the most common heart rate and SpO₂ of that second in a 20-byte notification. On a recorded walk it counted 86 of 88 steps; for heart rate I only have hand counts, so I don't claim accuracy."

**Three minutes (comprehensive):** use this structure, about 30 seconds each:

1. *Goal and system:* the 30-second pitch, plus the block diagram.
2. *Acquisition and timing:* I2C at 400 kHz; MPU6050 configured for ±4 g, ±500 °/s, 44 Hz DLPF, 100 Hz; MAX30102 in SpO2 mode, 100 sps, 18-bit, 40 mA LEDs with a 16384 nA ADC range; a deadline-based loop with wrap-safe `micros()` comparisons; the FIFO buffers up to 320 ms, and overflow resets the heart-rate and SpO₂ calculations.
3. *Steps:* stride autocorrelation over 0.8–2.2 s, the twice-the-stride check against counting every step twice, the rotation check against taps, held steps for uneven seconds, two steps per stride. 86 of 88 on a recorded walk, 0 for taps.
4. *Heart rate:* PPG physics; why the wrist is hard; the filters and the rolling average; the beat test; median of gaps; the 10 bpm rule and agreement before the first value; holding. The standing problem: a hand count of 108 against a wrong 61 at the old LED setting, fixed with more light.
5. *SpO₂ and communication:* ratio of ratios, shifted textbook line, explicitly not calibrated. The packet fits one default-MTU notification; the most common value per second; automatic reconnection; the advertising watchdog.
6. *Validation and next steps:* replay, live viewer, hand counts; what is missing (reference devices, more people, power measurements).

---

## 2. Hardware summary

Full details, register tables and physics are in **`02_HARDWARE_AND_SENSOR_THEORY.md`**. The numbers to know by heart:

| | ESP32 (NodeMCU-32S) | MPU6050 | MAX30102 |
|---|---|---|---|
| Role | processing, BLE | steps (accel + gyro), motion flag | heart rate, SpO₂ estimate |
| Address / bus | I2C controller, SDA 21, SCL 22, 400 kHz | 0x68 | 0x57 (Part ID 0x15) |
| Key config | 240 MHz dual-core LX6, FPU, 520 KB SRAM *(datasheet)* | ±4 g = 8192 LSB/g; ±500 °/s = 65.5 LSB/(°/s); DLPF 44 Hz; 100 Hz | SpO2 mode; 100 sps; 411 µs, 18-bit; **16384 nA range; 0xC8 = 40 mA**; FIFO 32, no rollover |
| Used resources | 46% flash, 13% RAM | 14-byte burst at 0x3B | 6-byte sample at 0x07 |

---

## 3. Communication protocols

### 3.1 I2C

![I2C transactions](images/i2c_transactions.svg)

#### 3.1.1 The basics **[Theory]**

- **Two wires:** SDA (data) and SCL (clock), plus ground. Here SDA = GPIO 21, SCL = GPIO 22 (`Wire.begin(21, 22)`).
- **Controller/peripheral:** the ESP32 is the controller (formerly "master"); it generates every clock pulse and starts every transaction. The sensors are peripherals ("slaves"); they only answer.
- **Open-drain lines with pull-up resistors:** devices can only pull a line **low**; resistors pull it **high** when nobody pulls. This makes the bus safe (no short circuit if two devices disagree), allows ACK (the receiver pulls SDA low), and allows clock stretching (a slow peripheral holds SCL low).
- **Addressing:** 7-bit addresses followed by an R/W bit. MPU6050 = 0x68 (byte 0xD0 to write, 0xD1 to read); MAX30102 = 0x57 (0xAE/0xAF). Different addresses, so **no conflict**. (A DS3231 RTC also uses 0x68: adding one would conflict unless the MPU6050's AD0 pin is tied high to select 0x69.)
- **START:** SDA falls while SCL is high. **STOP:** SDA rises while SCL is high. Data may only change while SCL is low.
- **ACK/NACK:** after every 8 data bits, the receiver drives the 9th bit: low = ACK, high = NACK. A missing device never pulls low, so the controller sees NACK on the address byte, and `Wire.endTransmission()` returns non-zero (2 = address NACK). This is how `init()` detects a missing sensor.
- **Register write** (`write_register`): `S | addr+W | ACK | reg | ACK | value | ACK | P`.
- **Register read** (`read_register`, `IMU::read`, `MAX30102::read`): `S | addr+W | ACK | reg | ACK | Sr | addr+R | ACK | data... (controller ACKs each byte except the last, which it NACKs) | P`. The **repeated start (Sr)** is produced by `Wire.endTransmission(false)`: the controller keeps the bus, so no other controller can intervene, and the peripheral keeps the register pointer just written.
- **Speeds:** standard mode 100 kHz, fast mode **400 kHz (used)**, fast-mode plus 1 MHz. Both sensors support 400 kHz *(datasheet)*.
- **Bus capacitance and pull-ups:** the I2C specification limits the bus to 400 pF. The rise time is set by the pull-up and the capacitance ($t_r \approx 0.85\,R\,C$ for 30–70%); fast mode allows at most 300 ns, so for C = 100 pF, $R \lesssim 3.5$ kΩ. Several breakout boards each with their own 4.7–10 kΩ pull-ups in parallel lower the effective R. **The project has not documented or measured its pull-ups**; if communication is flaky, check them with a scope.

#### 3.1.2 One bus, two sensors: sequential, not simultaneous

I2C is a **shared, half-duplex bus with a single controller**. Only one transaction can happen at a time, and the firmware issues them one after another in `loop()`: IMU burst read (when due), then FIFO polling and sample reads. They never overlap. There is no DMA or interrupt-driven I2C in this project.

#### 3.1.3 How long it takes (calculated, at 400 kHz)

One bit takes 2.5 µs; each byte plus its ACK is 9 bits; START, repeated START and STOP add about 1 bit each.

| Operation | Bytes on the bus | Bit times | Time |
|---|---|---|---|
| `write_register(reg, v)` | 3 (addr, reg, value) | ≈ 29 | ≈ 73 µs |
| `read_register(reg)` | 4 (addr, reg, addr, data) | ≈ 39 | ≈ 98 µs |
| `IMU::read()` | 17 (addr, 0x3B, addr, 14 data) | ≈ 156 | **≈ 0.39 ms** |
| `MAX30102::available()` (3 reads) | 12 | ≈ 117 | **≈ 0.29 ms** |
| `MAX30102::read()` | 9 (addr, 0x07, addr, 6 data) | ≈ 84 | **≈ 0.21 ms** |

Per second (ideal): IMU 100 × 0.39 = 39 ms; PPG 100 × (0.29 + 0.21) = 50 ms; **plus polling `available()` on every other loop pass**, which is why the bus is busy most of the time even though the useful data is only about 2 kB/s (IMU 14 B × 100 + PPG 6 B × 100). Real ESP32 `Wire` transactions add driver overhead on top of these ideal values *(not measured)*. **Improvement:** poll every 20–50 ms (the FIFO holds 320 ms) or use the MAX30102 INT pin.

#### 3.1.4 Why I2C and not SPI or UART *(inferred)*

- **The sensors decide:** the MAX30102 has only an I2C interface; the MPU6050 is the I2C variant (the MPU6000 has SPI).
- **Two wires for both devices** (addresses instead of chip-select lines).
- **Bandwidth is not a problem:** about 2 kB/s of data on a 400 kbit/s bus.
- **SPI** would be faster (MHz, full duplex) but needs SCLK, MOSI, MISO and one CS per device. **UART** is point-to-point (one device per pair of pins) and not offered by these sensors.

### 3.2 Bluetooth Low Energy

![BLE sequence](images/ble_sequence.svg)

#### 3.2.1 Concepts **[Theory]** and how the project uses them

| Concept | Meaning | In HealthWatch |
|---|---|---|
| Classic (BR/EDR) vs LE | Classic: continuous, higher throughput streams (audio), more power. LE: short bursts, low duty cycle, built for sensors | LE only (Wi-Fi and Classic unused) |
| GAP roles | *Peripheral* advertises and accepts connections; *central* scans and connects | ESP32 = peripheral; iPhone = central |
| Advertising | Broadcasts on channels 37, 38, 39 at an advertising interval | Service UUID in the advertising packet, name in the scan response; NimBLE restarts advertising after a disconnect, and `keep_advertising()` restarts it if it ever stopped |
| Discovery | The central scans and may filter by service UUID | `scanForPeripherals(withServices: [service UUID])` |
| Connection | After connecting, both radios wake at every **connection interval** (7.5 ms–4 s, chosen by the central) | iOS chose 30 ms with a 720 ms supervision timeout *(measured)* |
| GATT | Data model: a server holds a table of attributes; a client reads/writes/subscribes | ESP32 = GATT server; iPhone = GATT client |
| Service | A group of characteristics identified by a UUID | `f0a1c001-0cb6-4f90-9c6c-4af42ca31f01` |
| Characteristics | Values with properties | snapshot `f0a1c002-…` and diagnostics `f0a1c003-…`, both `READ \| NOTIFY` |
| UUID | 16-bit (SIG-assigned) or 128-bit (custom) identifiers | Custom 128-bit, the same strings in `Bluetooth.cpp` and `BLEProtocol.swift` |
| Notification vs indication | Notification: server pushes, no ATT-level confirmation. Indication: confirmed by the client | Notification. The link layer still acknowledges and retransmits within a connection; `sequence_number` reveals gaps |
| CCCD (0x2902) | Descriptor the client writes to enable notifications | Added automatically by NimBLE; written by `setNotifyValue(true, ...)` |
| Read / write | Client-initiated access | READ used once at subscription (`readValue`); no WRITE characteristic: the phone cannot send commands |
| ATT MTU | Max ATT payload; default 23 bytes, so 20 bytes of notification data | **Both 20-byte packets fit exactly in the default MTU** |
| Endianness | Byte order of multi-byte numbers | Little-endian, both sides |
| Security | Pairing/bonding, encryption | **None**: open, unauthenticated |

#### 3.2.2 Every field of the packet

![BLE packet](images/ble_packet.svg)

| Byte | Field | Encoding | Built in `Bluetooth::send` | Decoded in `WatchSnapshot.decode` |
|---|---|---|---|---|
| 0 | version | 1 | `packet[0] = 1` | `bytes[0] == 1` or reject |
| 1 | flags | bit0 IMU, bit1 PPG, bit2 HR valid, bit3 contact, bit4 SpO₂ valid | `packet[1] \|= ...` | `flags & 1 != 0`, ... |
| 2 | activity | 1 stationary, 2 walking | if/else on `walking` | `Activity(rawValue:)` |
| 3 | quality | 0 no contact, 2 pulse seen, 3 HR valid | if/else chain | `PPGQuality(rawValue:)` |
| 4–7 | sequence | u32 LE | `create_32_bit_value(packet + 4, sequence_number)` | `read_uint32(4)` |
| 8–11 | uptime ms | u32 LE | `millis()` | `read_uint32(8)` |
| 12–15 | steps | u32 LE | `steps.count` | `read_uint32(12)` |
| 16–17 | cadence | u16 LE, steps/min | `(uint16_t)steps.cadence` | `read_uint16(16)` |
| 18 | heart rate | bpm, 0 if invalid | the most common heart rate of the last second | `nil` unless flag bit 2 |
| 19 | SpO₂ | %, 0 if invalid | the most common SpO₂ of the last second | `nil` unless flag bit 4 |

**Example:** all flags on, walking, quality 3, sequence 1234, uptime 61.5 s, 87 steps, 110 spm, 84 bpm, 97% gives `01 1F 02 03 D2 04 00 00 3C F0 00 00 57 00 00 00 6E 00 54 61`.

The **diagnostics packet** (same size, second characteristic) carries: version, a reason code (1 no contact, 2 pulse too small, 6 not enough gaps, 7 accepted, 8 moving...), the last gap in samples, the valid flag, the uptime, and three floats: IR baseline, pulse amplitude and the strength of the last beat. The app keeps ten minutes of them for troubleshooting.

#### 3.2.3 Size and rate

- Payload: **2 × 20 bytes per second = 40 B/s = 320 bit/s**.
- On air per notification: 3-byte ATT header + 20 = 23 (the default MTU); + 4-byte L2CAP header = 27 (exactly the maximum BLE 4.0/4.1 link-layer payload, so no fragmentation); + preamble 1, access address 4, LL header 2, CRC 3 = **37 bytes ≈ 296 µs at 1 Mbit/s**.
- This is a tiny fraction of BLE capacity. The packet rate is limited by **design** (1 Hz is enough for a display), not by bandwidth.
- **Latency:** up to 1 s (the send schedule; the value is the most common of that second) + up to one connection interval (30 ms) + app processing. The heart rate itself lags by a few beats (the median of 5 gaps).
- **Why the most common value of each second:** the heart rate can change within a second (a new beat, a smoothing step); sending the value that held for most of the second is steadier than whatever value happened to be current at the moment of sending.

#### 3.2.4 How the app decodes and displays

`peripheral(_:didUpdateValueFor:error:)` receives `characteristic.value` (20 bytes). Diagnostics packets go to `record_diagnostics`; snapshot packets to `WatchSnapshot.decode(data, device_id: ...)`. On success: `snapshot` is set (a `@Published` property, so every SwiftUI view that reads it redraws), `history?.add(value)` stores it, and a valid heart rate or SpO₂ updates `held_heart_rate` / `held_oxygen`, which the screen keeps showing (in grey) between readings. On failure it increments `invalid_packets`.

#### 3.2.5 When the connection drops

- **Firmware:** `onDisconnect` sets `phone_connected = false`; NimBLE restarts advertising (`advertiseOnDisconnect(true)`). In testing it once stopped advertising anyway (the board printed `conn_count=0 adv=0`), so `keep_advertising()` checks once a second and restarts it after two silent checks. **All sensing and processing continue**; nothing is stored on the watch.
- **App:** `didDisconnectPeripheral` sets `watch_connected = false` and `snapshot = nil` (held values stay), and unless the user tapped Disconnect calls `central.connect` again. A CoreBluetooth connect request **has no time limit**: iOS reconnects as soon as the watch advertises. (Before, the app tried once, gave up after 10 s and showed "Reconnect timed out".)
- **Steps while disconnected:** the watch's `count` keeps increasing (since boot). After reconnection, `daily_steps` adds the difference to *today*, so steps are not lost unless the watch rebooted.

---

## 4. Sampling frequency and timing

### 4.1 The numbers

| Quantity | Value | Set by |
|---|---|---|
| IMU read period / frequency | 10,000 µs / 100 Hz | `IMU_PERIOD_US` |
| MPU6050 output rate | 100 Hz (1 kHz internal) | registers 0x1A, 0x19 |
| MAX30102 sample rate | 100 sps nominal | register 0x0A |
| PPG read | every `loop()` pass, as samples appear | `while (ppg.available() && ppg.read())` |
| Heart rate | updated at each beat (about 1–2 per second) | `find_beat()` |
| SpO₂ estimate | every 25 samples (4 per second) | `UPDATE_EVERY` |
| Stride search | once per second | `SCAN_EVERY` in `Steps.cpp` |
| BLE (snapshot + diagnostics) | 1 Hz | `BLE_PERIOD_MS` |
| Pulse-sensor retry | every 2 s, only while it is missing | `PPG_RETRY_MS` |

Relationship: $f = 1/T$; $T_s = 10$ ms gives $f_s = 100$ Hz. A gap of $G$ samples between beats lasts $G \cdot T_s$ seconds.

![Timing diagram](images/loop_timeline.svg)

### 4.2 `micros()` and `millis()`

- Both return the time since boot as **32-bit unsigned** integers: `micros()` in µs (wraps every $2^{32}$ µs ≈ **71.6 minutes**), `millis()` in ms (wraps every ≈ **49.7 days**). On the ESP32 Arduino core they come from the 64-bit `esp_timer`, truncated to 32 bits.
- **Why not `delay()` for timing:** `delay(10)` would block the whole program for 10 ms; nothing else would run (no FIFO draining, no BLE scheduling), and the period would become 10 ms **plus** the processing time. Deadline polling lets one loop serve jobs with different periods without blocking. The only `delay(1)` at the end of `loop()` gives background tasks (Bluetooth) time to run.
- **Blocking work:** `ble.init` and `delay(10)` in `MAX30102::init` in `setup()`; the once-a-second stride search in `Steps::update` (about 145,000 multiply-adds, roughly 20 ms *(estimated)*), well inside the FIFO's 320 ms.

### 4.3 Polling vs interrupts vs timers

- **Polling (used):** `loop()` checks deadlines and the FIFO over and over. Simple, deterministic order, and no shared-data problems. It wastes CPU and bus time.
- **Interrupts (not used):** the MPU6050 can raise DATA_RDY and the MAX30102 FIFO_A_FULL on their INT pins. An ISR would set a flag and the loop would read the data. Lower latency and power, but you must deal with shared variables (`volatile`) and short ISRs (no I2C inside an ISR).
- **Hardware timer / FreeRTOS task (not used):** a timer or `vTaskDelayUntil` could trigger the IMU read exactly every 10 ms.

### 4.4 Drift, jitter, overflow, resynchronisation

- **Drift-free grid:** `next_imu_time_us = next_imu_time_us + IMU_PERIOD_US` advances the deadline by exactly 10 ms regardless of how late this read was, so the long-term average is exactly 100 Hz.
- **Jitter:** each read happens at the first loop pass at or after the deadline: a fraction of a millisecond late, or up to about 20 ms in the second where the stride search runs. Irrelevant for the stride rhythm (about 1.2 s).
- **Missed intervals and resync:** if the loop stalls for more than 10 ms, after the addition the deadline is still in the past, so it is reset to `now + 10 ms`. Missed samples are skipped rather than read in a burst.
- **Overflow / wrap-around:** handled by the signed-difference comparison `(int32_t)(now - deadline) >= 0`, valid while the deadline is within ±35.8 minutes. `millis() - last_motion_time_ms` is an unsigned difference, also wrap-safe.
- **Two clocks:** the MAX30102 samples with its own oscillator, the MPU6050 with its own. The PPG and step code count **samples**, not time, so they inherit the sensor clock error (a fraction of a percent).

### 4.5 What would happen if ...

| Change | Effect |
|---|---|
| **IMU sampling halved** (`IMU_PERIOD_US = 20000`) | The stride search counts samples assuming 100 Hz: every stride would look half as long, so cadence and steps would double, and the 0.8–2.2 s range would really be 1.6–4.4 s. The 44 Hz DLPF would be above the 25 Hz Nyquist frequency. |
| **MAX30102 rate changed in the register** | The heart-rate code assumes 100 Hz everywhere (`6000 / gap`, `MIN_GAP`, the 0.2 s window, `HOLD_SAMPLES`): at 50 sps every bpm would be wrong by a factor of 2. |
| **Sensor communication slower** (bus errors, 100 kHz) | The loop gets slower; IMU reads get later and occasionally resync. The PPG FIFO absorbs up to 320 ms of delay. |
| **Bluetooth blocks execution** | `ble.init` blocks once in `setup()` (the FIFO may overflow, which `available()` recovers from). `send()` is fast; the radio work happens in NimBLE's task. If anything blocked more than ~320 ms, the FIFO would overflow and the heart-rate and SpO₂ code would restart: a few seconds without a value, no wrong values. |
| **Several intervals missed** | IMU: skipped and resynced. PPG: if over 320 ms, overflow, so reset. |
| **Timer overflow** | `micros()` wraps every 71.6 minutes and `millis()` after 49.7 days; the comparisons are wrap-safe, so nothing visible happens. |

### 4.6 Is it real-time?

- **Hard real-time:** missing a deadline is a failure (airbag, motor control). **Soft real-time:** missing a deadline degrades quality but is tolerated.
- HealthWatch is **soft real-time**. There are no guaranteed deadlines; late IMU reads are resynced; the PPG FIFO tolerates 320 ms of delay; a heart rate that arrives a second late is fine.

---

## 5. Digital signal processing summary

Full derivations, cutoff tables, frequency responses and worked tables are in **`03_DIGITAL_SIGNAL_PROCESSING.md`**. What you must remember:

- **Most filters are first-order IIR exponential moving averages** `y = y + α(x − y)`, $H(z) = \alpha / (1 - (1-\alpha) z^{-1})$, pole at $1-\alpha$, stable. A high-pass is built as `x − lowpass(x)`, with a zero at z = 1.
- **Heart rate and SpO₂:** α = 0.02 (0.32 Hz high-pass), 2 × α = 0.045 (0.73 Hz high-pass each), α = 0.18 (3.2 Hz low-pass), then a **10-sample rolling average** (an FIR filter, zeros at multiples of 10 Hz; it weakens the 4 Hz ripple to about 0.75 and keeps about 0.97 of a 1.5 Hz heartbeat). The pulse energy uses α = 0.01 (1 s).
- **Beat finding (not a filter):** a 41-sample window test, lowest point and depth ≥ 0.8 × RMS.
- **Robust statistics:** the heart rate is the **median** of the last 5 gaps; the phone gets the **mode** (most common value) of each second.
- **Steps:** no filters at all; a normalised **autocorrelation** of 3 s of acceleration over lags of 80–220 samples finds the stride. The gyroscope's rotation speed is averaged over each second.

---

## 6. Step detection algorithm

### 6.1 Overview **[Implemented, bench-tested on one recorded walk]**

In `Steps::update(ax, ay, az, gx, gy, gz)`, called every 10 ms:

| Operation | Implemented? | How |
|---|---|---|
| Acceleration acquisition | Yes | `IMU::read`, ±4 g, 100 Hz |
| Sensor calibration | **No** (no offsets; at rest the magnitude reads 1.08 g) | |
| History | Yes | the last 520 samples of each axis (5.2 s) |
| Gravity | its constant part is removed by subtracting each window's average inside the correlation | |
| Stride search | Yes, once a second | best Pearson correlation of the last 3 s with itself shifted by 80–220 samples, three axes together |
| Half-stride guard | Yes | if twice the found lag scores within 0.1, use it |
| Wrist-swing check | Yes (gyroscope) | average rotation over the second ≥ 25 °/s |
| Rhythm check | Yes | the stride agrees with the previous second's within 15% |
| Walking decision | Yes | all three checks pass |
| Counting | Yes | 200 / stride steps per walking second, plus held steps |
| Uneven seconds | Yes | swinging but failing seconds are held up to 3 s |
| Cadence | Yes | 12000 / stride |

![Steps flowchart](images/steps_flow.svg)

![Steps state diagram](images/steps_state.svg)

### 6.2 Why the earlier method was replaced

The earlier counter looked for single peaks of the smoothed acceleration magnitude above an adaptive threshold, 320–1100 ms apart, three in a row to confirm. On a real recorded walk of **88 hand-counted steps** it counted **22**: at the wrist each step produces two or three uneven bumps tens to a couple of hundred milliseconds apart, so the measured gaps jumped around and the rhythm check kept restarting. Meanwhile taps on a table produce single, sharp, clean peaks, which it counted. Raising the threshold made walking worse, not taps. The fix was to stop looking at single bumps.

### 6.3 The equations

The correlation for a lag $L$ over a window of $W = 300$ samples, on all three axes together:

$$r(L) = \frac{\sum_{axes}\sum_{i} (x_i - \bar x)(y_i - \bar y)}{\sqrt{\sum_{axes}\sum_i (x_i - \bar x)^2 \cdot \sum_{axes}\sum_i (y_i - \bar y)^2}}$$

where $x$ is the newest window and $y$ the window $L$ samples earlier, each with its own average removed. Then:

$$L^* = \arg\max_{80 \le L \le 220} r(L), \quad L^* \leftarrow 2L^* \text{ if } r(2L^*) \ge r(L^*) - 0.1$$

$$\text{walking} \iff r(L^*) \ge 0.15 \ \wedge\ \overline{|\omega|} \ge 25\ °/s \ \wedge\ |L^* - L_{prev}| \le 0.15 L_{prev}$$

$$\text{steps per second} = \frac{2 \times 100}{L^*}, \qquad cadence = \frac{2 \times 6000}{L^*} = \frac{12000}{L^*}$$

**Why the stride and not the step?** At the wrist the arm swing repeats once per stride: left arm forward, back, forward again takes two steps. On the recorded walk each axis repeated most strongly at 120–130 samples (1.25 s), with scores up to 0.49, while a single step gave weaker, inconsistent peaks.

**Why autocorrelation and not peak counting?** It uses the whole 3-second waveform, so two or three bumps per step, or a missing bump, do not matter: only the period does.

**Why the gyroscope?** Taps on a table repeat too and passed the correlation test (score 0.35 in the figure), but the wrist barely turns: 10–17 °/s on average against 35–110 °/s while walking.

### 6.4 Numerical example (real `Steps.cpp`, the recorded walk)

| t (s) | avg rotation (°/s) | stride (samples) | score | walking | count |
|---|---|---|---|---|---|
| 6.0 | 14.6 | 80 | −0.06 | no (score, rotation) | 0 |
| 7.0 | 89.5 | 88 | 0.38 | yes | 2 |
| 10.0 | 89.2 | 114 | 0.06 | no (score), held | 7 |
| 13.0 | 60.5 | 134 | 0.25 | yes (+ held steps) | 14 |
| 16.0 | 57.7 | 123 | 0.33 | yes | 19 |
| 20.0 | 37.9 | 128 | 0.38 | yes | 25 |

At a stride of 128 samples each walking second adds 200/128 = 1.56 steps; cadence 12000/128 = 93.8 steps per minute. At the start the search briefly found 80–88 samples (the shortest allowed), counting about one step too many per second; then it settled at the stride. Final count: **86** for 88 counted by hand. Tapping on a table: **0**. Sitting: **0**.

![Stride search: a walking second and a tap second](images/steps_stride.svg)

![The recorded walk through the real code](images/steps_walk.svg)

### 6.5 Behaviour in different situations

| Situation | Expected behaviour | Why |
|---|---|---|
| Normal walking with arm swing | Counted (86/88 measured) | stride found, wrist swinging |
| Very short walk (a few steps) | **Not counted** | needs 5.2 s of history and two agreeing seconds |
| Walking with the arm still (carrying something, hands in pockets) | **Not counted** (measured: walking while holding the laptop with the watch arm gave nothing) | no rotation, weak repetition |
| Tapping on a table | Not counted (measured 0) | rotation 10–17 °/s < 25 |
| Rhythmic arm motion that also turns the wrist (brushing teeth, waving) | **Could be counted** | it passes all three checks; untested |
| Running (> 150 spm) | **Not counted correctly** | stride shorter than 0.8 s is outside the range |
| Very slow walking (< 55 spm) | Not counted | stride longer than 2.2 s |
| Turning around while walking | A few steps missed or held | the rhythm breaks for a second or two |

### 6.6 Improvements and alternatives

- **More recordings:** different people, speeds, wear positions, and non-walking activities, to tune the three limits and measure false positives per minute.
- **Running:** extend the stride range below 0.8 s, but then the half-stride ambiguity grows; use the cadence history to decide.
- **Short walks:** count the held seconds retroactively once walking is confirmed (partly done: 3 s).
- **Machine learning:** a small classifier on features (stride score, rotation energy, spectral peaks) could separate walking from other rhythmic activities, but needs labelled data.
- **A hardware pedometer:** modern IMUs (LSM6DSO, BMI270) have one built in.

---

## 7. Heart rate algorithm (and the SpO₂ estimate)

### 7.1 Overview **[Implemented, bench-tested on recordings and in use, not validated against a reference]**

| Operation | In this project |
|---|---|
| PPG acquisition | IR samples at 100 sps, 18-bit, 40 mA LEDs, 16384 nA range (red is also read, for SpO₂) |
| DC removal | α = 0.02 baseline (`IR_baseline`), subtracted |
| Drift removal | 2 high-pass stages (α = 0.045) |
| Smoothing | low-pass α = 0.18, then a 10-sample rolling average → `averaged_pulse_signal` |
| Pulse size | `amplitude` = RMS of the averaged signal (1 s) |
| Contact detection | 200 samples since reset and `IR_baseline > 5000` |
| Quality gate | `amplitude >= 12`; otherwise hold |
| Beat detection | the sample 0.2 s ago is a beat if it is the lowest within ±0.2 s, at least 0.8 × amplitude deep, and ≥ 0.4 s after the last beat |
| Inter-beat interval | the gap between consecutive beats, kept if 0.4–1.5 s (40–150 bpm) |
| Outlier rejection | while valid, a gap more than 10 bpm from the shown rate is ignored; 3 ignored gaps that agree mean a real change |
| First value | the first 3 gaps must agree within 10 bpm |
| Beats per minute | `6000 / median of the last 5 gaps` |
| Holding | through weak stretches and (if enabled) movement; forgotten after 10 s without a new gap |
| Motion | `PAUSE_WHEN_MOVING` exists (accelerometer and gyro) but is switched off; movement spikes raise the RMS, so ordinary dips stop counting by themselves |

![Heart rate flowchart](images/hr_flow.svg)

![Heart rate states](images/hr_state.svg)

### 7.2 Equations

**Gap to heart rate.** If consecutive beats are $G$ samples apart at $f_s = 100$ Hz:

$$IBI = \frac{G}{f_s}, \qquad HR = \frac{60}{IBI} = \frac{60 f_s}{G} = \frac{6000}{G}$$

Example: G = 70 samples = 0.70 s gives 85.71 bpm.

**Median.** Sort the last 5 gaps and take the middle one. Gaps 70, 72, 64, 70, 140 sort to 64, 70, **70**, 72, 140: the median is 70 (85.7 bpm), and the 140 (a missed beat) has no effect. Their average, 83.2, would have been pulled 14 samples by it.

**The 10 bpm rule.** While a rate $B$ is shown, a gap is ignored if $|6000/G - B| > 10$. If 3 ignored gaps in a row agree within 10 bpm of each other, the stored gaps are replaced by them (a real change, for example standing up).

**Why extra dips would be wrong, and how they are handled.** A PPG pulse has a systolic dip and often a smaller dicrotic one, and noise adds more. Counting them would make the rate too high. Defences: the dip must be the lowest point within ±0.2 s and deeper than 0.8 × RMS; beats closer than 0.4 s are not accepted; the median ignores single odd gaps; the 10 bpm rule ignores gaps far from the shown rate.

### 7.3 Numerical examples from the real code (sitting wrist recording)

| Beat at sample | Gap | 6000 / gap | Used? | Shown bpm afterwards |
|---|---|---|---|---|
| 186 | | | first beat | |
| 270 | 84 | 71.4 | stored | |
| 334 | 64 | 93.8 | stored | |
| 404 | 70 | 85.7 | stored | 3 gaps, but 71.4 and 93.8 are > 10 bpm from the median 85.7: keep only the newest |
| 474 | 70 | 85.7 | stored | |
| 537 | 63 | 95.2 | stored | **85.7** (gaps 70, 70, 63 agree; first value at 5.6 s) |
| 594 | 57 | 105.3 | **ignored** (19.6 bpm off) | 85.7 |
| 665 | 71 | 84.5 | stored | 85.7 |
| 716 | 51 | 117.6 | ignored | 85.7 |
| 983 | 75 | 80.0 | stored | 84.5 |
| 1023 | 40 | 150.0 | ignored | 84.5 |

The extra dips (gaps of 40–57 samples) are noise between real beats; the 10 bpm rule keeps them out, and the reported rate stays at 84.5–85.7 bpm for the whole recording (valid 81% of the time).

**Loss of contact:** if the sensor is lifted, IR drops toward ~1,000. `IR_baseline` falls below 5,000, so `contact = false`, the beats are forgotten, `valid = false`, and the BLE quality byte becomes 0.

![Finding beats and gaps](images/hr_beats.svg)

![A whole recording](images/hr_timeline.svg)

### 7.4 What happens when ...

| Situation | What the code does |
|---|---|
| The user moves the wrist (pause off, the current setting) | The movement spike raises the RMS amplitude, so ordinary dips are no longer 0.8 × RMS deep and no beats are found; the rate is held. Gaps that do get through are usually more than 10 bpm off and ignored. A steady rhythmic motion at a plausible rate *could* produce a wrong rate **[risk]** |
| The user moves the wrist (pause on) | No beats are looked for while moving and for 1.5 s after; the rate is held; the next gap is measured after the movement |
| The sensor loses contact | `contact = false`, beats forgotten, `valid = false`, quality 0 |
| Standing (weak pulse) | At the old LED setting the pulse was about noise size and the result wrong (61 against 108 counted); at 40 mA it is 15–21 and calm stretches gave 100–117 |
| The rate really changes by more than 10 bpm | Followed once 3 ignored gaps agree with each other |
| Saturated signal | Reading ≥ 0x3FFF0 or 0, so `reset()`: no reading |
| Ambient light | The chip's ambient light cancellation removes steady light; flicker adds noise. A steady 4 Hz ripple of unknown origin was seen; the rolling average weakens it |
| Signal amplitude too small | `amplitude < 12`: hold, no beats looked for; after 10 s without a new gap, `valid = false` |
| A beat is missed | One long gap; the median ignores it |

### 7.5 Limitations vs commercial wearables and ECG

- **Commercial watches:** green LEDs (stronger wrist signal), multiple LEDs/photodiodes, accelerometer-based motion cancellation, custom optics and pressure design, algorithms trained and validated on large datasets. HealthWatch has none of these.
- **ECG (clinical):** measures the heart's electrical activity directly; the R-peak gives exact beat-to-beat intervals. It is the reference standard; a PPG device should be validated *against* an ECG or chest strap.
- **This prototype is not a medical device** and must never be described as validated.

### 7.6 The SpO₂ estimate **[Implemented, not validated]**

![SpO2 flowchart](images/spo2_flow.svg)

- The same filter chain and rolling average per colour, then $R = (\sqrt{P_{red}}/DC_{red}) / (\sqrt{P_{IR}}/DC_{IR})$, accepted in 0.2–1.4, $SpO_2 = \min(107 - 25R, 100)$, smoothed 0.9/0.1, every 250 ms while `heart.valid`. With `PAUSE_WHEN_MOVING` on, it also waits 3 s after a movement and holds the last value through it for up to 10 s; with the pause off (the current setting) `wrist_moving` is always false, so that part never runs.
- **Calibration story:** the textbook line 110 − 25R read in the mid-80s on a recording made at the old dim LED setting and, at 40 mA with the ripple averaged out, 99–100% live. The ratio at rest was measured live: middle value 0.396 (0.37–0.43). The offset was set so that this reads 97%. The old 0.4 lower limit rejected 82% of the live ratios, which made the value blink, so it is 0.2 now.

![SpO2 formula and measured ratios](images/spo2_formula.svg)

- **Say:** "It is the textbook ratio-of-ratios method with the line shifted so my resting wrist reads 97%. It is not calibrated; the ratio changes with how the sensor sits, and I have no reference oximeter, so it demonstrates the method; it does not measure."

---

## 8. Software architecture and C++

### 8.1 Structure

![Class diagram](images/class_diagram.svg)

- **Six classes** (`IMU`, `MAX30102`, `Steps`, `HeartRate`, `SpO2`, `Bluetooth`), each in its own `.h`/`.cpp` pair, plus the sketch that owns one global object of each and passes values between them (**composition**; the one inheritance is `Bluetooth::ServerCallbacks : NimBLEServerCallbacks`, required by the library).
- **Layers:** drivers (`IMU`, `MAX30102`), algorithms (`Steps`, `HeartRate`, `SpO2`), communication (`Bluetooth`), scheduler (sketch). The algorithm classes include **no hardware headers** (`<stdint.h>` and `<math.h>` only), which is exactly why they compile and run on a PC in `replay/` and `docs/tools/`.

### 8.2 OOP concepts, applied

| Concept | Where you can point |
|---|---|
| Class / object | `class HeartRate{...}` / `HeartRate heart;` |
| Encapsulation | filter states, ring buffer and counters are `private`; only results (`bpm`, `valid`, ...) are `public` |
| Abstraction | the sketch calls `heart.update(ppg.ir, wrist_moving)` without knowing about beats, gaps or medians |
| Constructor | `HeartRate::HeartRate() { reset(); }`: valid state from creation; constructors do no I/O because globals are built before `setup()` |
| Public vs private members | `IMU::write_register` is private (register layout is an implementation detail); `ax..gz` public for direct reading |
| Header vs source | `.h` declares (what), `.cpp` defines (how); the sketch includes headers only |
| Declaration vs definition | `bool init();` in `IMU.h` vs `bool IMU::init() { ... }` in `IMU.cpp` |
| Include guards | `#ifndef IMU_H / #define IMU_H / #endif` |
| Scope | globals (sketch objects, deadlines, the once-a-second counts), class members (state that must persist between samples), locals (`acceleration_magnitude`, `gap_bpm`, `sorted_gaps[]`) |
| Static class constant | `static const int BEAT_WINDOW = 41;` sizes `beat_window[BEAT_WINDOW]`; `Steps::HISTORY = 520` sizes the three axis histories |
| References | `SpO2::filter(..., float& baseline, ..., float* average_history)` modifies the caller's per-colour state; `most_common_reading(..., uint8_t& reading)` writes its result into the caller's variable |

**Compilation and linking:** each `.cpp` (and the `.ino`, converted to `.cpp` by the Arduino tools) is compiled separately into an object file; the linker combines them with the Arduino core, ESP-IDF and NimBLE into one firmware image. Headers let each translation unit know the declarations. `static` functions and constants (`create_32_bit_value`, `LED_CURRENT`) are visible only in their own file.

**Memory:** all project objects are global (static storage, allocated at link time: they appear in the "44,892 bytes of global variables"). No `new`/`malloc` in project code (no heap fragmentation, no allocation failure at run time). Stack: small arrays inside functions (`raw[7]`, `sample_bytes[6]`, `packet[20]`, `sorted_gaps[5]`). The heap is used internally by NimBLE and FreeRTOS.

### 8.3 Modular vs everything in the `.ino`

| | Modular (current) | One big `.ino` |
|---|---|---|
| Testing | `HeartRate.cpp`, `SpO2.cpp` and `Steps.cpp` compile on a PC; the **replay tool** runs the production code on recordings | algorithms tangled with `Wire`/`millis()`; cannot run off-device |
| Debugging | the dump tools open private members (`#define private public`); the debug firmware streams raw samples to a live viewer | prints on the device only |
| Maintainability | the heart-rate and step methods were replaced completely without touching drivers or BLE | any change risks everything |
| Reuse | `SpO2` reuses the same filter structure | copy-paste |
| Cost | more files, a bit of boilerplate | fewer files |

The replay tool is the concrete proof: every tuning decision (the rolling-average length, the minimum pulse size, the SpO₂ limits, the step limits) was tried on the recordings through the same source file that runs on the ESP32 before it was flashed.

---

## 9. Mobile application

![iOS data flow](images/ios_flow.svg)

### 9.1 Architecture and technology

- **Swift + SwiftUI** (declarative UI), **CoreBluetooth** (BLE central), **Charts** (graphs), **Combine** (`@Published`), JSON (`Codable`) persistence. Target iOS 17.
- Two long-lived objects created in `HealthWatchApp` as `@StateObject` and shared with `.environmentObject`: `BluetoothManager` (connection, live and held values, diagnostics) and `HistoryStore` (records, per-minute vitals, step totals). `ContentView` is the main screen; `HistoryView` the history sheet.

### 9.2 Lifecycle of a connection

1. `centralManagerDidUpdateState`: Bluetooth on, so "Ready to scan".
2. `scan()`: `scanForPeripherals(withServices: [service UUID])`; `didDiscover` de-duplicates by `identifier`.
3. `connect(_:)`: stop scanning, `central.connect`.
4. `didConnect`: `discoverServices([service])`.
5. `didDiscoverServices`: `discoverCharacteristics([snapshot, diagnostics])`.
6. `didDiscoverCharacteristicsFor`: `setNotifyValue(true)` (writes the CCCD) and `readValue` for both.
7. `didUpdateValueFor`, once per second per characteristic: decode, `snapshot`, held values, history; or a diagnostics row.
8. **Errors:** callbacks show `error.localizedDescription` in `status`; undecodable packets increment `invalid_packets`.
9. **Disconnection or failed connection:** `connect` again unless the user tapped Disconnect; iOS waits without a time limit.

### 9.3 Storage

- **Records:** `HistoryStore.add` keeps at most one snapshot per minute per watch, drops duplicates, caps at 10,000 (~7 days), saves `snapshots.json` at most every 5 s and when the app goes to the background. `daily_steps` sums positive differences in the watch's since-boot counter between consecutive records of the same watch on that day, plus the live packet, and ignores reboots.
- **Vitals:** every packet's valid heart rate and SpO₂ are added to the summary of its minute (sum, count, lowest, highest), kept 30 days in `vitals.json`. Sums and counts (not averages) are stored so minutes can be joined into hours exactly. The main screen graphs the last hour (one point per minute); `HistoryView` shows a day (5-minute points), a week (hours) or a month (6-hour points), with gaps where there was no data, and exports CSV.

![Why the live packet matters for the step total](images/ios_steps_total.svg)

### 9.4 One packet, end to end

1. **Body:** the wrist moves; blood pulses.
2. **Sensors:** the MPU6050 updates its registers every 10 ms; the MAX30102 writes a 6-byte sample into its FIFO every ~10 ms.
3. **Firmware:** `IMU::read` + `Steps::update` (100 Hz, stride search once a second); FIFO drain + `HeartRate::update` + `SpO2::update` (100 Hz); each sample's rounded bpm and SpO₂ counted.
4. **Packing (once a second):** the most common bpm and SpO₂ of the second, `steps.count` = 87 so bytes 12–15 = `57 00 00 00`, etc.
5. **Radio:** `notify()`, then an ATT Handle Value Notification in the next connection event (30 ms interval).
6. **iOS:** CoreBluetooth calls `didUpdateValueFor`, then `WatchSnapshot.decode` checks the length (20) and version (1) and turns the bytes into numbers (heart rate `nil` unless flag bit 2).
7. **State:** `snapshot` and the held values change; `HistoryStore.add` stores the vitals and maybe a record.
8. **Screen:** SwiftUI redraws steps today, the heart rate ("84", green dot "Live", or grey with "Last at 14:32") and the SpO₂ estimate, and their last-hour graphs.

### 9.5 Where the processing happens, and why

| On the ESP32 | On the phone |
|---|---|
| All signal processing: filters, beats, strides, SpO₂, validity decisions, the most common value per second | Decoding, display, holding the last value, history, daily totals, graphs, CSV export |

**Processing locally (current) vs streaming raw data to the phone:**

| | Local (current) | Raw streaming |
|---|---|---|
| Data rate | 40 B/s | IMU 1.4 kB/s + PPG 0.6 kB/s ≈ 2 kB/s (feasible over BLE with a larger MTU) |
| Works without the phone | yes, keeps counting | no |
| Power | radio mostly idle | radio active much more |
| Algorithm updates | reflash firmware | update the app |
| Compute | limited MCU, but sufficient | much more power |
| Testability | replay tool, live viewer | Python/Swift on recorded data |

---

## 10. Configuration parameters and constants

*Justification column:* **(measured)** = chosen from this project's recordings or live tests; **(inferred)** = a technically reasonable interpretation, not a documented decision.

### 10.1 Timing and I/O

| Name | Value | Units | File | Purpose | Justification | Increase | Decrease |
|---|---|---|---|---|---|---|---|
| `IMU_PERIOD_US` | 10000 | µs | sketch | IMU read period | matches the sensor's 100 Hz | step timing wrong (assumes 100 Hz) | samples read twice |
| `BLE_PERIOD_MS` | 1000 | ms | sketch | packet rate, most common value per second | steady display | sluggish display | more radio use |
| `PPG_RETRY_MS` | 2000 | ms | sketch | pulse-sensor retry | the sensor once did not answer at power-up (measured) | slower recovery | more bus traffic while missing |
| `MOTION_ACCELERATION_G` / `MOTION_ROTATION_DPS` | 0.15 / 40 | g / °/s | sketch | motion flag | rest reads 1.08 g and a few °/s (measured) | movement missed | rest counted as movement |
| `MOTION_HOLD_MS` | 1500 | ms | sketch | settle time after movement | filters' time constants (inferred) | longer pauses | ringing measured as beats |
| `PAUSE_WHEN_MOVING` | false | | sketch | use the motion flag | measuring through movement looked better in use | | |
| I2C pins / clock | 21, 22 / 400000 | Hz | sketch | bus | ESP32 defaults; fast mode | beyond the sensor spec | slower transactions |

### 10.2 Sensor registers

| Name / register | Value | Purpose | Justification |
|---|---|---|---|
| MPU 0x6B | 0x01 | wake, PLL clock | standard init |
| MPU 0x1A | 0x03 | DLPF 44 Hz | anti-aliasing below 50 Hz |
| MPU 0x19 | 0x09 | 100 Hz | matches the read rate |
| MPU 0x1B | 0x08 | ±500 °/s | wrist rotation while walking reached ~220 °/s (measured) |
| MPU 0x1C | 0x08 | ±4 g | arm swing up to ~1.7 g (measured) |
| MAX 0x08 | 0x00 | no averaging, no rollover | overflow must be detectable; 4× averaging was tried and gave no consistent gain (measured) |
| MAX 0x0A | **0x67** | 16384 nA, 100 sps, 411 µs/18-bit | the wide range keeps the brighter LED out of saturation (skin 140k–190k of 262k) |
| `LED_CURRENT` (0x0C, 0x0D) | **0xC8 = 200** | 40 mA | no-pulse noise fell from 6–9.5 to 1.5–2; standing pulse doubled (measured) |
| MAX 0x09 | 0x03 | SpO2 mode (red + IR) | both colours needed |

### 10.3 Step counter (`Steps.cpp`)

| Name | Value | Units | Purpose | Justification | Increase | Decrease |
|---|---|---|---|---|---|---|
| `HISTORY` | 520 | samples | stored acceleration per axis | `WINDOW` + `MAX_LAG` | more RAM | must stay ≥ 520 |
| `WINDOW` | 300 | samples (3 s) | comparison length | two or more strides | slower response | noisier score |
| `MIN_LAG` | 80 | samples (0.8 s) | shortest stride, 150 spm | 60 found single steps and doubled counts (measured) | fast walking missed | half-strides |
| `MAX_LAG` | 220 | samples (2.2 s) | longest stride, 55 spm | (inferred) | needs more history | slow walking missed |
| `DOUBLE_MARGIN` | 0.1 | score | prefer twice the stride | double counting fixed: 93 → 86 of 88 (measured) | may double a true stride | doubles leak through |
| `MIN_CORRELATION` | 0.15 | | movement repeats | walking scored 0.2–0.55 (measured) | missed walking | random motion accepted |
| `MIN_ROTATION_DPS` | 25 | °/s | wrist swinging | walking 35–110, taps 10–17 (measured) | slow arm swing missed | taps counted |
| `LAG_TOLERANCE` | 0.15 | fraction | stride steady | (measured) | irregular motion accepted | real walking rejected |
| `MAX_HELD_SECONDS` | 3 | s | hold uneven seconds | 72 → 87 of 88 (measured) | more extra steps before a walk | uneven steps lost |

### 10.4 Heart rate (`HeartRate.cpp`)

| Name | Value | Units | Purpose | Justification | Increase | Decrease |
|---|---|---|---|---|---|---|
| `AVERAGE_SAMPLES` | 10 | samples (0.1 s) | rolling average | 25 removed the ripple fully but recovered slowly after movement; 50 cancelled the pulse itself (measured) | slower recovery, pulse weakened | ripple stronger |
| `CONTACT_LEVEL` | 5000 | counts | skin vs air | uncovered ~1,000, skin > 100,000 | weak-contact skin rejected | air accepted |
| `MIN_AMPLITUDE` | 12 | counts RMS | pulse present | no-pulse noise up to 5.8 at 40 mA (measured) | weak pulses rejected | noise analysed |
| `BEAT_HALF_WIDTH` / `BEAT_WINDOW` | 20 / 41 | samples | lowest point within ±0.2 s | (inferred from the live viewer) | merged beats at high rates | extra dips |
| `BEAT_LEVEL` | 0.8 | × RMS | beat depth | (inferred) | beats missed | noise dips counted |
| `MIN_GAP` / `MAX_GAP` | 40 / 150 | samples | 150 / 40 bpm | | | |
| `GAP_COUNT` | 5 | gaps | median of the last 5 | (inferred) | slower to follow | odd gaps matter more |
| `MIN_GAPS` | 3 | gaps | before a rate is shown | (inferred) | slower first value | earlier, noisier |
| `MAX_JUMP_BPM` | 10 | bpm | ignore far gaps; first gaps must agree | the user's proposal; a wrong first value used to lock in (measured) | more noise accepted | real changes slower |
| `CHANGE_GAPS` | 3 | gaps | a real change | | slower to follow | noise can switch the rate |
| `HOLD_SAMPLES` | 1000 | samples (10 s) | keep the rate without new gaps | | stale values longer | blinking |
| filter α | 0.02, 0.045, 0.045, 0.18, 0.01 | | chain | see `03` | | |

### 10.5 SpO₂ (`SpO2.cpp`)

| Name | Value | Purpose | Justification |
|---|---|---|---|
| `WARMUP` | 400 samples | filters settle (4 s) | |
| `UPDATE_EVERY` | 25 samples | 4 estimates per second | the phone gets the most common of the 4 |
| `MIN_RATIO` / `MAX_RATIO` | 0.2 / 1.4 | reject unreal ratios | live ratio at rest 0.31–0.43 (measured) |
| `SETTLE_AFTER_MOTION` / `HOLD_SAMPLES` | 300 / 1000 samples | wait 3 s after movement; hold up to 10 s (only with the pause on) | pulse energies average ~1 s |
| line | 107 − 25R | shifted textbook line | resting wrist → 97% (measured live, middle ratio 0.396) |
| smoothing | 0.9/0.1 | display | same smoothing per second as 0.7/0.3 once a second |

### 10.6 How the parameters interact

- In `HeartRate`, the 0.2 s window, `MIN_GAP`, `MAX_GAP`, `HOLD_SAMPLES` and `6000 / gap` all assume **100 sps**; in `Steps`, `WINDOW`, `MIN_LAG`, `MAX_LAG` and `12000 / lag` do too.
- `AVERAGE_SAMPLES` and `MIN_AMPLITUDE` go together: a shorter average lets more noise and ripple through, so the minimum had to rise from 8 to 12.
- `LED_CURRENT` and the ADC range go together: more light alone would saturate; the wider range keeps the reading in the middle.
- `MAX_JUMP_BPM`, `MIN_GAPS` and `CHANGE_GAPS` decide how fast a real change is followed: at least 3 beats.

---

## 11. Engineering design decisions

For each: **what / how / why / advantages / disadvantages / alternatives / improvement**.

| Decision | What and how | Why | + | − | Alternatives | Improvement |
|---|---|---|---|---|---|---|
| **ESP32** | NodeMCU-32S, Arduino core | BLE + FPU + RAM on one cheap board | quick development | high power, no sleep used | nRF52, STM32 + BLE module | nRF52 for a wearable |
| **MPU6050** | ±4 g, ±500 °/s, 100 Hz | cheap, common, 6 axes | easy I2C | bias, end-of-life part | BMI270, LSM6DSO | a modern IMU with a hardware pedometer |
| **MAX30102 at 40 mA** | red + IR, 16384 nA range | more light lifts the pulse above the noise | standing pulse doubled | more current | MAX30101 (green), MAX86141 | green LED, better optics |
| **I2C, one bus** | 400 kHz | both sensors support it | 2 wires | polling cost | SPI | interrupts |
| **BLE notifications, 1 Hz** | two 20-byte characteristics | fits the default MTU | simple decoder | no security | indications, write characteristic | bonding, commands |
| **Most common value per second** | counts per value, mode | steadier than the value at the moment of sending | simple, robust | up to 1 s delay | average, last value | |
| **Polling loop** | deadlines with `micros()`/`millis()` | simple, deterministic | no concurrency bugs | wastes CPU/bus | timers, FreeRTOS tasks | interrupts + sleep |
| **IIR filters + rolling average** | cascaded EMAs + 10-sample FIR | cheap, stable; the average weakens the 4 Hz ripple | transparent | soft roll-off | biquads | |
| **Beat-by-beat HR with a median** | dips, gaps, median of 5 | follows the heart quickly; one odd gap has no effect; holds through movement | steadier than the earlier correlation method in use | extra dips at low amplitude (handled by the 10 bpm rule) | autocorrelation (used before), FFT | motion cancellation |
| **10 bpm rule** | ignore far gaps, 3 agreeing = change | a heart at rest does not jump 10 bpm in one beat | removes most noise gaps | needs agreement first, or a wrong first value locks in | | adaptive limit |
| **Stride autocorrelation for steps** | 3 s, three axes, 0.8–2.2 s | wrist steps make several bumps; the stride period is robust | 86/88 on a real walk | ≥ 5 s before counting; running excluded | peak counting (used before), ML | more data |
| **Gyroscope for steps** | average rotation ≥ 25 °/s | taps repeat but don't turn the wrist | taps rejected | arm-still walking not counted | | |
| **On-device processing** | all algorithms on the ESP32 | works without the phone; 40 B/s | low radio use | MCU limits | raw streaming | on-device storage |
| **Classes per module** | 6 classes | separation, PC testability | replay possible | more files | single `.ino` | keep |
| **Hold values in the app** | last valid value in grey with its time | the user prefers a held value to a blank | readable | a held value can be stale | blank when invalid | |

### 11.1 Prepared answers to the "why" questions

- **Why the ESP32?** "BLE, a floating-point unit and 520 KB of RAM on one cheap board with good Arduino support. For a product I'd move to an nRF52 for power."
- **Why the MAX30102 and 40 mA?** "Red and IR with an 18-bit ADC, ambient light cancellation and a FIFO. On a standing wrist the pulse was as small as the sensor's noise; more light doubled the pulse and cut the noise from 6–9.5 to 1.5–2, and the wider ADC range kept the reading from saturating."
- **Why I2C?** "Both sensors offer it (the MAX30102 only I2C), two wires serve both, and 2 kB/s of data is nothing for 400 kbit/s."
- **Why BLE once a second?** "Enough for a display, and the value is the most common of the second, so it doesn't jump."
- **Why 100 Hz?** "The gaps are measured in samples, so 10 ms gives about 1 bpm resolution at normal rates and 1–2% resolution on the stride."
- **Why beats instead of the correlation method?** "The correlation needed several seconds of agreeing scans and gave a value only about 40% of the time on the wrist; it also dropped the value at every movement. Beat-by-beat with a median and the 10 bpm rule recovers within a second after movement and holds steady."
- **Why a 10-sample average and not longer?** "Twenty-five samples removed the 4 Hz ripple completely but slowed recovery after movement; fifty cancelled a pulse near 120 bpm. Ten is a compromise I chose by watching the live filter stages."
- **Why the median?** "One missed beat or one extra dip changes one gap; the median ignores it, an average would not."
- **Why steps by stride autocorrelation?** "Each wrist step makes two or three uneven bumps; the old peak counter got 22 of 88 steps. The arm swing repeats once per stride, and the correlation finds that period from the whole waveform."
- **Why the gyroscope for steps?** "Taps on a table repeat like steps but barely turn the wrist; walking turns it 35–110 degrees per second."
- **Why process on the ESP32?** "40 bytes per second instead of 2 kB/s, it works without the phone, and the radio stays mostly idle."
- **Why classes?** "Separation of drivers, algorithms and communication; the algorithm classes have no hardware dependencies, so I run the exact production code on recordings on my laptop."
- **Why floating point?** "The ESP32 has a single-precision FPU, so float is as fast as integers here and much easier to reason about."
- **Why not machine learning?** "No labelled data, and I wanted every decision to be explainable."
- **Why not an FFT for heart rate?** "Over a few seconds its resolution is tens of bpm; beat gaps give the period directly in samples."
- **Why not interrupts?** "Simplicity: polling avoids shared-variable races, and the FIFO already decouples PPG timing. The FIFO interrupt would save power and is a planned improvement."

---

## 12. Testing and validation

### 12.1 What has been done (evidence) vs what is needed

| Area | Done | Needed to claim it works |
|---|---|---|
| Hardware / I2C | sensors initialise; data streamed; pulse-sensor retry added after one failed start | logic-analyser capture; error counting over hours |
| Calibration | **none** for the IMU (1.08 g at rest) | 6-position accelerometer test, gyro bias at rest |
| Sampling frequency | 100 Hz by design | log sample times over minutes |
| Filters | frequency responses computed; live filter-stage viewer; replay | sine sweeps through the compiled code |
| Step accuracy | **86/88 on one recorded walk; 0 for taps and sitting** | several people, speeds and activities; false positives per minute |
| Heart-rate accuracy | replay coverage; one hand count while standing (108) | simultaneous **chest strap or ECG**, rest and motion, several people |
| False heart rates | no-pulse object at 40 mA: 0 | a no-pulse **skin** recording at 40 mA (the dim-setting recordings show the risk) |
| SpO₂ | offset set from a live ratio | a **reference pulse oximeter** |
| Bluetooth reliability | diagnostic run: advertising stopped, fixed; 6 min stable afterwards | count `sequence_number` gaps over hours; disconnect/reconnect tests |
| Mobile app | builds; runs on the phone; simulator screenshots | longer use, background behaviour |
| Power | **none**; a power bank's auto-off restarted the watch | current per mode; battery life |

### 12.2 Metrics, with worked examples

- **Accuracy** (closeness to truth) vs **precision** (repeatability). A watch that reads 85, 85, 85 when the truth is 80 is precise but inaccurate (bias +5).
- **Resolution:** 1 bpm in the packet; the gap resolution is $6000/G - 6000/(G+1) \approx 1.2$ bpm at 85 bpm.
- **Absolute and percentage error:** 61 vs 108 counted (old setting): 47 bpm, 44%.
- **MAE / RMSE:** errors (+1, −2, 0) give MAE = 1.0, RMSE = 1.29 bpm.
- **Step counting:** count error $= 100(\hat N - N)/N$: (86 − 88)/88 = **−2.3%** on the recorded walk.
- **Latency:** heart rate: first value after about 3–4 beats following contact (5.6 s in the recording, 2 s of which is the contact settling); steps: counting starts about 5–7 s into a walk.
- **Coverage:** the fraction of time a valid heart rate is available: 81% on the sitting wrist recording.

### 12.3 Proposed protocol (no results invented)

1. **Steps:** several people × 3 speeds × 100 steps, plus 2 minutes each of desk work, gesturing, brushing teeth; ground truth by hand count or video; report count error and false steps per minute.
2. **Heart rate:** chest strap as reference; 5 min seated, 5 min standing, 5 min walking; MAE, RMSE, Bland–Altman bias and limits, coverage.
3. **False readings:** a 40 mA recording with the sensor on skin but no pulse (for example over a tendon) to confirm no false rates.
4. **SpO₂:** a fingertip oximeter at rest; real calibration needs controlled desaturation (out of scope).
5. **Tuning vs testing:** tune on some recordings, report on others.

---

## 13. What I must be able to explain without looking at the code

1. **Architecture:** sensors on I2C, then the ESP32 loop (IMU every 10 ms, FIFO drain, algorithms, the most common values once a second), two BLE notifications, then iOS decode, hold, store, graph.
2. **Components:** ESP32 (BLE, FPU, RAM), MPU6050 (±4 g, ±500 °/s, 100 Hz, DLPF 44 Hz), MAX30102 (red/IR PPG, 18-bit, 100 sps, 40 mA, 16384 nA, FIFO 32).
3. **Sensor physics:** MEMS proof mass (accelerometer); Coriolis (gyro); Beer–Lambert, pulsatile volume, AC/DC (PPG); red vs IR absorption for SpO₂.
4. **I2C:** open-drain + pull-ups, START/STOP, address + R/W, ACK/NACK, repeated start, 400 kHz.
5. **BLE:** peripheral/central, advertising, GATT, notifications, 20 bytes = default MTU − 3, the packet byte by byte, reconnection and the advertising watchdog.
6. **Sampling:** both sensors at 100 Hz; heart rate per beat; SpO₂ 4 per second; stride search 1 per second; BLE 1 per second.
7. **Filters:** $y = y + \alpha(x-y)$, pole at $1-\alpha$; high-pass = x − LP; cutoffs 0.32/0.73/0.73/3.2 Hz; the 10-sample rolling average and its zeros at 10, 20... Hz.
8. **Heart rate:** contact, amplitude ≥ 12, the beat test (lowest ±0.2 s, ≥ 0.8 × RMS, ≥ 0.4 s), gaps 0.4–1.5 s, median of 5, 6000/gap, the 10 bpm rule, agreement before the first value, 10 s hold.
9. **Steps:** stride autocorrelation over 0.8–2.2 s, three axes, twice-the-stride check, score ≥ 0.15, rotation ≥ 25 °/s, agreement within 15%, 200/stride steps per second, held seconds.
10. **SpO₂:** ratio of ratios, 107 − 25R, 0.2–1.4, only while the heart rate is valid, why it is not calibrated.
11. **Timing:** wrap-safe `(int32_t)(now − deadline) >= 0`, the drift-free grid, resync.
12. **Software organisation:** 6 classes, no hardware dependency in the algorithms, replay tool, debug firmware and live viewer.
13. **App:** CoreBluetooth sequence, `decode`, held values, reconnection, per-minute vitals, day/week/month history.
14. **Limitations:** no reference validation; SpO₂ not calibrated; the 4 Hz ripple risk; steps tuned on one walk; no power management; open BLE.
15. **The story of the changes:** why the heart-rate and step methods were replaced, with the numbers (61 vs 108; 22 vs 86 of 88).

---

## 14. Presentation defense strategy

| Situation | What to do | Example |
|---|---|---|
| **You know the exact answer** | One sentence, the number, point to the code | "A beat must be the lowest point within 0.2 seconds on each side and at least 0.8 times the pulse size deep; that's `find_beat` in `HeartRate.cpp`." |
| **You know the concept, not the exact parameter** | Concept, order of magnitude, where to check | "The drift filters are first-order high-passes a bit under 1 Hz, about 0.7 Hz; the coefficient is in the drift-removal lines." |
| **Asked about a feature that isn't implemented** | Say clearly it isn't, why, and how you'd add it | "There's no motion cancellation; there's a motion pause, switched off because measuring through movement worked better. Real cancellation would subtract an accelerometer-based estimate of the motion from the PPG." |
| **The professor identifies a limitation** | Agree, cause, number, fix | "Yes, at the old LED setting the ripple produced false 120 bpm readings on my recordings. At 40 mA the no-pulse test is clean, but I still need a skin recording without a pulse to be sure." |
| **The professor proposes an alternative** | Compare honestly | "I did use autocorrelation for heart rate first; it was robust but slow and blinked out at every movement. For steps I use it now, because the bumps per step are messy." |
| **Asked about validation you haven't done** | What you have, what you don't, the protocol | "I hand-counted 88 steps and a standing pulse of 108; I don't have a chest strap yet, so I don't claim heart-rate accuracy." |

**Rules:** never invent a number; prefer "I measured X on this recording" over "it is accurate"; separate *implemented*, *tested*, *validated*; when unsure, reason out loud from first principles (for example, derive 6000/gap on the board).

---

## 15. References

1. Espressif, *ESP32 Series Datasheet*; *ESP32 Technical Reference Manual*. https://www.espressif.com/en/support/documents/technical-documents
2. InvenSense/TDK, *MPU-6000/MPU-6050 Product Specification* and *Register Map* (RM-MPU-6000A). https://invensense.tdk.com/wp-content/uploads/2015/02/MPU-6000-Register-Map.pdf
3. Analog Devices (Maxim), *MAX30102 datasheet*. https://www.analog.com/media/en/technical-documentation/data-sheets/MAX30102.pdf
4. NXP, *UM10204 I2C-bus specification and user manual*. https://www.nxp.com/docs/en/user-guide/UM10204.pdf
5. Bluetooth SIG, *Bluetooth Core Specification* (v4.2/5.x): GAP, ATT, GATT, Link Layer.
6. NimBLE-Arduino library. https://github.com/h2zero/NimBLE-Arduino
7. Apple, *Core Bluetooth* documentation. https://developer.apple.com/documentation/corebluetooth
8. A. V. Oppenheim, R. W. Schafer, *Discrete-Time Signal Processing* (Z-transform, IIR filters).
9. J. Allen, "Photoplethysmography and its application in clinical physiological measurement," *Physiol. Meas.* 28 (2007).
10. Project documents: `README.md`, `AGENTS.md`, `docs/CODE_GUIDE.md`, `archive/docs-full/ENGINEERING.md`, `archive/docs-full/PPG_TEST.md`.

*Hardware specifications were written from these manufacturer documents but not re-downloaded and re-checked while writing this guide; see the note at the top of `02`.*
