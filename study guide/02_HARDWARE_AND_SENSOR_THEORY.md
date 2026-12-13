# 2. Hardware and Sensor Theory

Part of the HealthWatch study guide. See `README.md` for the reading order.

**Status tags used in every document**

| Tag | Meaning |
|---|---|
| **[Implemented, bench-tested]** | In the current code, and exercised on the real board or on recordings from it. |
| **[Implemented, not validated]** | In the code, but never compared with a reference or measured on hardware in its current form. |
| **[Partial]** | Part of the idea exists in the code. |
| **[Not implemented]** | The hardware could do it, the code does not. |
| **[Theory]** | Background you need to explain the implementation. |
| **[Future]** | A suggested improvement. |

**Where the hardware numbers come from.** Chip specifications in this chapter are taken from the manufacturers' documents listed in section 2.6. They were written from those documents and checked against the register values the code uses (which the board accepts and which produce the expected data), but they were **not re-downloaded and re-verified online while this guide was written**. Values marked *(datasheet)* should be quoted as "according to the datasheet". Values marked *(measured)* come from this project's own recordings or build output.

---

## 2.1 ESP32 microcontroller

### 2.1.1 Which ESP32 is used

- The README names the board: **ESP32 NodeMCU-32S**. That board carries an Ai-Thinker **ESP-32S** module, which contains an **ESP32-D0WDQ6** chip (dual-core) and, typically, **4 MB of SPI flash** *(datasheet / board documentation; the exact chip revision on your board was not read out)*.
- The build target is the Arduino board **"ESP32 Dev Module"** (`esp32:esp32:esp32`), Arduino-ESP32 core **3.3.12**, with the **NimBLE-Arduino 2.5.2** library *(measured: `arduino-cli core list`, `lib list`)*.
- Build output *(measured)*: **607,116 bytes of program flash (46% of the 1,310,720-byte app partition)** and **44,892 bytes of global RAM (13% of 327,680)**. The 1.25 MB app partition is the default "4 MB with SPIFFS" partition table, consistent with 4 MB of flash.

**How to verify on your board:** `esptool.py chip_id` or the boot log prints the chip type, revision and flash size.

### 2.1.2 Architecture and resources *(datasheet)*

| Resource | ESP32 (D0WD) | Used by HealthWatch? |
|---|---|---|
| CPU | 2 × Tensilica Xtensa LX6, 32-bit, up to 240 MHz | Yes. Arduino `loop()` runs as a FreeRTOS task (by default on core 1); NimBLE's host task runs alongside it. |
| FPU | Single-precision hardware floating point on each core | Yes. All filters use `float`. `double` would be done in software (slow). |
| RAM | 520 KB SRAM (plus RTC memory) | ~45 KB globals; the largest project object is `Steps` (three histories of 520 floats, about 6.2 KB). |
| Flash | External SPI flash, 4 MB on this module | ~607 KB program. Nothing is stored in flash at run time. |
| GPIO | 34 pins (some input-only, some strapping pins) | GPIO 21 (SDA), GPIO 22 (SCL). |
| I2C | 2 controllers, up to 400 kHz fast mode in the Arduino API (more possible) | One controller at 400 kHz, two devices. |
| UART | 3 | Not used by the firmware (only for uploading, and by the temporary debug copy at 115200 baud). |
| SPI | 4 (2 general purpose) | Not used (flash uses its own). |
| ADC/DAC | 2 × 12-bit SAR ADC (18 channels), 2 × 8-bit DAC | Not used. |
| Timers | 4 × 64-bit general-purpose timers, RTC timer, watchdogs | Not used directly. `micros()`/`millis()` are built on the system timer. |
| Interrupts | Per-GPIO, per-peripheral, two cores | Not used by the project. The sensors' INT pins are not connected in software. |
| Radio | Wi-Fi 802.11 b/g/n; Bluetooth v4.2 BR/EDR and BLE | BLE only (peripheral role, one service, two characteristics). Wi-Fi off. |
| Low power | Modem-sleep, light-sleep, deep-sleep, ULP co-processor | Not used: the CPU runs at full speed all the time. |
| Supply | 3.0–3.6 V (3.3 V nominal); the dev board regulates 5 V USB to 3.3 V | Powered from USB or a power bank. No battery circuit. |

**Power consumption** *(datasheet orders of magnitude, not measured here)*: tens of mA with the CPU busy and radios off; around 100 mA receiving and up to ~240 mA peaks transmitting on Wi-Fi; light sleep around 0.8 mA; deep sleep in the 10–150 µA range. BLE advertising and connection current depend on intervals and TX power. **The project has never measured its own current draw.** (Planned battery: a 9 V Li-ion, 1100 mAh, through a buck converter to 5 V on VIN, rather than the board's linear regulator, which would waste most of the energy as heat.)

### 2.1.3 FreeRTOS and the Arduino framework **[Theory + Implemented]**

- The ESP32 Arduino core is built on ESP-IDF, which includes **FreeRTOS**. `setup()` and `loop()` run inside one FreeRTOS task. The Bluetooth controller and the NimBLE host run in their own tasks, so radio work continues while `loop()` is busy (this is why notifications still go out even though the sketch never yields explicitly).
- The project does **not** create its own tasks, queues or timers. All the work is done in one cooperative, polling `loop()` (see section 4 of `01_COMPLETE_STUDY_GUIDE.md`).
- `delay()` is used twice: `delay(10)` after the MAX30102 reset in `MAX30102::init`, and `delay(1)` at the end of `loop()` to give background tasks time. Everything periodic uses `micros()`/`millis()` deadlines.

### 2.1.4 Real-time capability

The ESP32 is fast enough that this workload is a small fraction of its capacity. Estimates (not measured on the target):

- I2C traffic dominates the loop time (each `available()` poll reads three registers, a few hundred µs at 400 kHz).
- The heaviest job is the once-a-second stride search in `Steps`: 141 lags × 300 samples × 3 axes, about 127,000 multiply-add loops plus the averages, roughly 20 ms on the ESP32 *(estimated, not measured)*. The PPG FIFO holds 320 ms, so it is absorbed.
- The beat finder and SpO₂ work per sample is a few dozen operations plus a 41-sample window check, negligible.

The system is **soft real-time**: a late sample is handled by the resync logic and the FIFO buffer, nothing catastrophic happens, and there is no formal deadline guarantee.

### 2.1.5 Why the ESP32, compared with alternatives **[Inferred engineering justification]**

The repository does not record why the ESP32 was chosen. The reasoning below is the technical case you can make.

| Board / MCU | Strengths for this project | Weaknesses for this project |
|---|---|---|
| **ESP32 (chosen)** | Built-in BLE (no extra radio module), FPU for float filters, 520 KB RAM (the 1.6 KB history buffer is trivial), cheap dev boards, Arduino support, NimBLE library | High power for a wearable unless sleep modes are used; large module; BLE stack uses a lot of flash |
| Arduino Uno (ATmega328P) | Simple, well known | 2 KB RAM (the 400-float history alone needs 1.6 KB), 16 MHz 8-bit with no FPU (software float), **no radio** |
| STM32 (e.g. F4) | Excellent timers/DMA/interrupts, FPU, low power options | Needs a separate BLE chip or a WB-series part; more setup |
| Raspberry Pi Pico (RP2040) | Dual core, cheap, PIO | No FPU on RP2040, no radio on the base Pico (the Pico W adds Wi-Fi/BLE) |
| Nordic nRF52 (e.g. nRF52832/840) | Designed for BLE wearables: very low power, FPU (Cortex-M4F) | Smaller ecosystem in Arduino, fewer cheap dev boards with these sensors, less RAM than ESP32 |

**Defensible answer:** "The ESP32 gave me BLE, a floating-point unit and plenty of RAM on one cheap board with Arduino support, so I could focus on the signal processing. For a real product I would move to something like an nRF52, which is built for low-power BLE wearables, because my current design never sleeps and has not been power-measured."

---

## 2.2 MPU6050 inertial measurement unit

### 2.2.1 What an IMU is **[Theory]**

An inertial measurement unit measures motion with respect to inertial space. The MPU6050 contains a **3-axis accelerometer** and a **3-axis gyroscope** (6 degrees of freedom, "6-DoF"): three linear accelerations and three angular velocities. It has no magnetometer, so it cannot measure absolute heading (yaw relative to north).

### 2.2.2 MEMS accelerometer physics **[Theory]**

- A MEMS (micro-electro-mechanical system) accelerometer is a tiny proof mass on silicon springs. Under acceleration the mass deflects (Hooke's law: $F = m a = k x$, so $x = m a / k$) and the deflection changes the capacitance between interleaved comb fingers. The chip measures the capacitance change, amplifies it and digitises it.
- **It measures specific force, not "acceleration minus gravity".** At rest on a table the springs hold the mass up against gravity, so the sensor reads **+1 g upward** on the vertical axis. In free fall it reads 0. So every accelerometer reading is gravity plus linear acceleration: $\vec a_{meas} = \vec a_{linear} - \vec g$ (sign conventions vary; the magnitude at rest is 1 g).
- **Gravity vs linear acceleration:** gravity is constant (DC) in the world frame but its direction in the sensor frame changes when the wrist rotates. The step counter does not separate them: it subtracts each 3-second window's average from each axis inside the correlation, and looks only for a repeating pattern (section 6 of `01`).

### 2.2.3 MEMS gyroscope physics and the Coriolis effect **[Theory]**

- A MEMS gyroscope keeps a proof mass vibrating along one axis (drive mode). When the chip rotates with angular velocity $\vec\Omega$, the moving mass feels the **Coriolis force** $\vec F_c = -2 m\, \vec\Omega \times \vec v$, perpendicular to both the vibration and the rotation axis. This pushes the mass sideways (sense mode) by an amount proportional to $\Omega$. Capacitive sensing again turns that into a voltage, and then into counts.
- A gyroscope measures **angular velocity** (degrees per second), not angle. Angle requires integrating ($\theta = \int \omega\, dt$), and any constant bias integrates into a growing error (drift): a bias of 1 °/s gives 60° of error per minute.
- **The project does not integrate the gyroscope.** It uses its **magnitude** $\sqrt{g_x^2+g_y^2+g_z^2}$ in two places: the step counter averages it over each second and needs at least 25 °/s (a swinging wrist; taps on a table give 10–17), and the sketch's motion flag uses 40 °/s **[Implemented, bench-tested]**.

### 2.2.4 Orientation: pitch, roll, yaw **[Theory, Not implemented]**

From a static accelerometer you can estimate tilt, because gravity is the only force:

$$\text{roll} = \operatorname{atan2}(a_y, a_z), \qquad \text{pitch} = \operatorname{atan2}\!\left(-a_x, \sqrt{a_y^2 + a_z^2}\right)$$

Yaw cannot be found from gravity (rotating around the vertical axis does not change it), and the gyroscope only gives yaw *rate*. A complementary or Kalman filter fuses gyro (good short-term) and accelerometer tilt (good long-term). **None of this is in the current code.** The archived full version estimated a gravity vector; the current step counter uses all three axes without knowing the orientation.

### 2.2.5 Ranges, sensitivity, resolution *(datasheet)*

| Setting | Accelerometer | Gyroscope |
|---|---|---|
| Ranges | ±2, ±4, ±8, ±16 g | ±250, ±500, ±1000, ±2000 °/s |
| **Used** (register value) | **±4 g** (`ACCEL_CONFIG` 0x1C = 0x08, AFS_SEL = 1) | **±500 °/s** (`GYRO_CONFIG` 0x1B = 0x08, FS_SEL = 1) |
| Sensitivity at the used range | **8192 LSB/g** | **65.5 LSB/(°/s)** |
| Resolution at the used range | 1/8192 g ≈ **0.122 mg** per count | 1/65.5 ≈ **0.0153 °/s** per count |
| ADC | 16-bit, two's complement | 16-bit, two's complement |

Where the sensitivities come from: 16 bits signed spans −32768 to +32767. Full scale ±4 g means 4 g ↔ 32768 counts, so $32768/4 = 8192$ counts per g. Likewise $32768/500 = 65.536 \approx 65.5$.

**Noise and bias** *(datasheet typical values, approximate)*: gyro noise about 0.005 °/s/√Hz and an initial zero-rate output tolerance of about ±20 °/s; accelerometer noise about 400 µg/√Hz and zero-g offset tolerance of tens of mg. **[Measured]:** the board lying still reads gyro values roughly between −4 and +3 °/s (the bias, uncorrected), and an acceleration magnitude of about 1.08 g instead of 1.00 (the offset, uncorrected).

**Saturation:** at ±4 g, a hard impact or a fast arm swing above 4 g clips at ±32767 counts. On the recorded walk the acceleration reached about 1.7 g and the rotation about 220 °/s *(measured)*, so both ranges leave margin.

### 2.2.6 Analog-to-digital conversion, sampling and internal filtering *(datasheet)*

- Each axis has its own 16-bit ADC, so all six axes are sampled simultaneously.
- With the digital low-pass filter (DLPF) enabled, the internal gyro output rate is 1 kHz. The output data rate is $f_{out} = \dfrac{1\,\text{kHz}}{1 + \text{SMPLRT\_DIV}}$.
- **DLPF_CFG = 3** (register 0x1A = 0x03): accelerometer bandwidth **44 Hz** (delay about 4.9 ms), gyroscope bandwidth **42 Hz** (delay about 4.8 ms).
- **SMPLRT_DIV = 9** (register 0x19 = 0x09): $1000/(1+9) = 100$ Hz.
- The DLPF is the sensor's **anti-aliasing filter**: with a 100 Hz output rate the Nyquist frequency is 50 Hz, and a 44 Hz bandwidth keeps most energy below it. It is a gentle filter, not a brick wall, so some energy above 50 Hz (for example vibration) can still alias. It does not matter for walking (strides near 0.8 Hz, steps near 1.6 Hz).

### 2.2.7 The driver: `IMU.h` / `IMU.cpp` **[Implemented, bench-tested]**

**Registers written by `IMU::init()`** (each via `write_register(reg, value)`; all five must ACK or `sensor_present` becomes false):

| Line | Register | Value | Meaning *(datasheet)* |
|---|---|---|---|
| 29 | `PWR_MGMT_1` 0x6B | 0x01 | Clear SLEEP (bit 6). CLKSEL = 1: PLL with X-axis gyro reference, more stable than the internal 8 MHz oscillator |
| 30 | `CONFIG` 0x1A | 0x03 | DLPF_CFG = 3: 44 Hz accel / 42 Hz gyro bandwidth, 1 kHz internal rate |
| 31 | `SMPLRT_DIV` 0x19 | 0x09 | 1 kHz / (1 + 9) = 100 Hz output |
| 32 | `GYRO_CONFIG` 0x1B | 0x08 | FS_SEL = 1 (bits 4:3 = 01): ±500 °/s |
| 33 | `ACCEL_CONFIG` 0x1C | 0x08 | AFS_SEL = 1 (bits 4:3 = 01): ±4 g |

Not done: `WHO_AM_I` (0x75, should read 0x68) is not checked, so any device at 0x68 that ACKs writes is accepted; no calibration offsets are written; no interrupt is configured.

**The burst read in `IMU::read()`:** one transaction writes the register pointer 0x3B and reads **14 bytes** starting there:

| Bytes | Registers | Content |
|---|---|---|
| 0–1 | 0x3B–0x3C | ACCEL_XOUT_H/L |
| 2–3 | 0x3D–0x3E | ACCEL_YOUT |
| 4–5 | 0x3F–0x40 | ACCEL_ZOUT |
| 6–7 | 0x41–0x42 | TEMP_OUT (read but skipped) |
| 8–9 | 0x43–0x44 | GYRO_XOUT |
| 10–11 | 0x45–0x46 | GYRO_YOUT |
| 12–13 | 0x47–0x48 | GYRO_ZOUT |

A single burst matters: the chip updates all registers together, and reading them in one transaction guarantees that the six values belong to the same sample.

![The 14-byte IMU burst](images/imu_burst.svg)

**Conversion code and worked examples:**

```cpp
raw[i] = (int16_t)((high_byte << 8) | low_byte);   //IMU.cpp line 65
ax = raw[0] / 8192.0f;                             //line 69
gx = raw[4] / 65.5f;                               //line 72
```

| Bytes received | Raw (hex) | Raw (decimal, signed) | Physical value |
|---|---|---|---|
| high 0x20, low 0x00 (AZ, board flat) | 0x2000 | 8192 | 8192 / 8192 = **1.000 g** |
| high 0xE0, low 0x00 (AZ, board upside down) | 0xE000 | −8192 | **−1.000 g** |
| high 0x10, low 0x00 | 0x1000 | 4096 | **0.500 g** |
| high 0x02, low 0x8F (GX) | 0x028F | 655 | 655 / 65.5 = **10.0 °/s** |
| high 0xFF, low 0x9C (GX) | 0xFF9C | −100 | **−1.53 °/s** (a typical bias) |

Why `(int16_t)`: the chip sends two's complement. 0xE000 is 57344 as unsigned but −8192 as a signed 16-bit integer. Without the cast, a downward acceleration would appear as a huge positive one.

**Measured from the sensor vs computed by software:**

| Quantity | Source |
|---|---|
| `ax, ay, az` (g), `gx, gy, gz` (°/s) | Sensor (scaled by software) |
| Correlation scores, stride length, average rotation, steps, cadence, walking | Computed in `Steps::update` |
| Acceleration and rotation magnitudes for the motion flag | Computed in the sketch |
| Pitch, roll, yaw, gravity direction, gyro integration | Not computed |
| Temperature | Read in the burst, discarded |

---

## 2.3 MAX30102 optical sensor

### 2.3.1 Photoplethysmography (PPG) **[Theory]**

- **Light absorption:** light passing through tissue is attenuated. The Beer–Lambert law describes it: $I = I_0\, e^{-\varepsilon c d}$ (intensity falls exponentially with absorber concentration $c$ and path length $d$).
- **Why the signal pulses:** with each heartbeat, arteries expand and the volume of blood in the light path increases for a moment, so more light is absorbed and **less comes back** to the photodiode. Between beats the blood volume falls and more light returns. The returned light therefore has a large steady part (**DC**: skin, bone, tissue, venous blood, steady arterial blood) and a small periodic part (**AC**: the pulsatile arterial blood).
- **Size of the effect *(measured)*:** at the old 8.8 mA setting the wrist IR pulse was about **0.056%** of the IR baseline (RMS of the filtered AC / DC), the red about **0.031%**, against about 0.32% on the fingertip. At the current 40 mA setting a sitting wrist reads about 170,000 counts with a pulse of 20–40 counts RMS after the rolling average, and a standing wrist 15–21. This is why an 18-bit ADC, more light and careful filtering are needed.
- **Reflective vs transmissive:** the MAX30102 sits on one side of the tissue, with LEDs and photodiode side by side (reflectance PPG). A fingertip clip oximeter shines through the finger (transmission PPG), which gives a much larger AC signal.

### 2.3.2 Red vs infrared and blood oxygen **[Theory]**

- Oxygenated haemoglobin (HbO₂) and deoxygenated haemoglobin (Hb) absorb differently. At **red (~660 nm)**, Hb absorbs much more than HbO₂. At **infrared (~880 nm)**, HbO₂ absorbs slightly more than Hb.
- So with more oxygen the **red pulse gets smaller** relative to the IR pulse. The *ratio of ratios* $R = \dfrac{AC_{red}/DC_{red}}{AC_{IR}/DC_{IR}}$ falls as SpO₂ rises. Dividing by DC normalises away LED brightness and skin colour.
- **Heart rate vs SpO₂:** heart rate needs only the *timing* of the pulse, from one wavelength. SpO₂ needs the *amplitude ratio* of two wavelengths plus a calibration curve. Timing is robust to scale errors; amplitude ratios are not.

**Does the project calculate SpO₂?** Yes, `SpO2.cpp` computes $R$ and converts it with $107 - 25R$: the textbook line $110 - 25R$ shifted down by 3 so that the live ratio of a resting wrist (middle value 0.396) reads 97%. It is an **[Implemented, not validated]** uncalibrated estimate: the shift was chosen to match an expected value, not a reference oximeter. Never present it as a medical measurement.

### 2.3.3 Why commercial watches use green LEDs **[Theory]**

- The MAX30102 has **only red and infrared LEDs; it has no green LED** (the MAX30101 does).
- Green light (~530 nm) is absorbed much more strongly by blood and penetrates only about a millimetre, so it samples the superficial capillary bed. That gives a larger relative pulsatile signal at the wrist and is less sensitive to deep tissue and tendon movement, so it is more robust to motion.
- Red and IR penetrate deeper. That is good for transmissive fingertip measurement and for SpO₂, but at the wrist they pick up more venous blood, tendon and bone movement, and pressure changes. The measured result: on the strapped wrist, slow 0.5–0.7 Hz pressure and breathing drift was **3–10 times bigger** than the pulse (documented in `archive/docs-full/PPG_TEST.md`). That is why `HeartRate` has two extra high-pass stages.

### 2.3.4 Why the wrist is harder than the fingertip **[Theory + measured]**

1. Less perfused tissue and thicker skin: a smaller AC/DC (0.056% vs 0.32% here).
2. Tendons and bone move under the sensor when the hand moves.
3. Contact pressure changes with wrist flexion. The baseline moved 3–10% per two seconds hand-held, against 0.3% in a good trace (archive `PPG_TEST.md`).
4. Ambient light leaks in at the edges of a loosely strapped sensor.
5. Arm swing during walking adds motion artifacts at the step frequency (1–2 Hz), right inside the heart-rate band.

Measured findings:

- **Placement:** strapping the sensor to the back (outside) of the wrist was the most repeatable placement; a hand-held sensor with a moving baseline gave nothing.
- **Standing with the arm horizontal:** at 8.8 mA the pulse shrank to about 5 counts RMS, the size of the sensor noise, and the old code reported 61 bpm while the pulse counted by hand was 108. More light fixed it: at 40 mA the standing pulse was 15–21 and the no-pulse noise fell from 6–9.5 to 1.5–2 counts, and calm stretches read 100–117 bpm.
- **Sitting:** a 60 s recording at the current settings gives a valid rate 81% of the time, 84.5–85.7 bpm (replay of the real code).

### 2.3.5 Inside the MAX30102 *(datasheet)*

- Two LEDs (red, IR) with programmable current drivers, one photodiode, a low-noise transimpedance front end, an **18-bit sigma-delta ADC**, **ambient light cancellation (ALC)**, a 32-sample FIFO, a die temperature sensor, and an I2C interface (7-bit address **0x57**). The Part ID register 0xFF reads **0x15**.
- **Ambient light cancellation:** the chip measures the photodiode with the LED off and subtracts it from the LED-on measurement. It cancels slowly varying ambient light, but not strong or flickering light, and not light that saturates the front end. **[Implemented by the chip, not checked by the code.]**
- **Pulse width and resolution:** the LED is pulsed briefly for each sample. A longer pulse integrates more light (better SNR) and gives more ADC bits: 69 µs gives 15 bits, 118 µs 16 bits, 215 µs 17 bits, **411 µs 18 bits**.
- **ADC full scale (ADC_RGE):** 2048, 4096, 8192 or **16384 nA**. At 16384 nA and 18 bits, 1 LSB ≈ 16384 nA / 262,144 ≈ **62.5 pA** of photodiode current.
- **LED current:** registers 0x0C (LED1, red) and 0x0D (LED2, IR); **0.2 mA per step**, 0x00–0xFF gives 0–51 mA.
- **Modes:** heart-rate mode (red only), **SpO2 mode (red + IR, used)**, multi-LED mode.
- **FIFO:** 32 samples deep. Each sample in SpO2 mode is 6 bytes (3 for red, then 3 for IR), each holding an 18-bit value in the low bits. A write pointer, a read pointer and an overflow counter track it.

### 2.3.6 The driver: `MAX30102.h` / `MAX30102.cpp` **[Implemented, bench-tested]**

**Registers used by `MAX30102::init()`:**

| Line | Register | Value | Meaning *(datasheet)* |
|---|---|---|---|
| 46 | `PART_ID` 0xFF (read) | must be 0x15 | Identity check, otherwise `return false` |
| 51 | `MODE_CONFIG` 0x09 | 0x40 | RESET bit: all registers to power-on defaults; then `delay(10)` |
| 56 | `FIFO_WR_PTR` 0x04 | 0 | Empty FIFO |
| 57 | `OVF_COUNTER` 0x05 | 0 | No lost samples |
| 58 | `FIFO_RD_PTR` 0x06 | 0 | Empty FIFO |
| 59 | `FIFO_CONFIG` 0x08 | 0x00 | SMP_AVE = 0 (no averaging), FIFO_ROLLOVER_EN = 0 (a full FIFO stops and counts overflows) |
| 60 | `SPO2_CONFIG` 0x0A | 0x67 = 0b0110_0111 | ADC_RGE = 11 (16384 nA), SR = 001 (100 samples/s), LED_PW = 11 (411 µs, 18-bit) |
| 61 | `LED1_PA` 0x0C (red) | `LED_CURRENT` = 0xC8 = 200 | 200 × 0.2 mA = **40 mA** |
| 62 | `LED2_PA` 0x0D (IR) | 0xC8 | 40 mA |
| 63 | `MODE_CONFIG` 0x09 | 0x03 | SpO2 mode: start red + IR sampling |

**Why 40 mA with the 16384 nA range (measured history):** an earlier sweep (`archive/docs-full/PPG_TEST.md`) found that 20 mA saturated every sample at the 4096 nA range, so 8.8 mA was used. On a standing wrist that left the pulse at noise level. Raising the current to 40 mA *and* the ADC range fourfold keeps the reading in the middle of the scale (skin 140,000–190,000 of 262,143) while the pulse grows relative to the noise: the standing pulse roughly doubled and the no-pulse noise fell from 6–9.5 to 1.5–2 counts. An object with no pulse gave no heart rate at all.

**FIFO logic (`available()` and `read()`):**

```cpp
if (read_register(0x05) != 0) { ...clear pointers...; overflows++; return 0; }   //lines 76-82
const uint8_t write_pointer = read_register(0x04);                                //line 85
const uint8_t read_pointer = read_register(0x06);                                 //line 86
return (write_pointer - read_pointer) & 0x1F;                                     //line 87
```

- Pointers are 5-bit (0–31). Example: write 3, read 30 gives $3 - 30 = -27$; in 8-bit arithmetic that is 229 = 0b1110_0101, and `& 0x1F` keeps the low five bits, 0b00101 = **5** samples (cells 30, 31, 0, 1, 2).
![The MAX30102 FIFO and its pointers](images/fifo.svg)

- **Full FIFO problem:** when all 32 cells are unread, write pointer = read pointer, which is indistinguishable from empty. Because rollover is disabled, the chip stops writing and increments `OVF_COUNTER`. The driver checks that counter first, clears the FIFO and reports the loss through `overflows`; the sketch then resets `heart` and `oxygen`. The sketch resets the heart-rate and SpO₂ calculations whenever the counter changed, because the lost samples leave a hole in the waveform.

**Sample assembly (`read()`, lines 109–110):**

$$\text{red} = \left( b_0 \ll 16 \;|\; b_1 \ll 8 \;|\; b_2 \right) \;\&\; \text{0x3FFFF}$$

![Three bytes to one 18-bit sample](images/adc_bytes.svg)

Example: bytes 0x01, 0xED, 0x99 give 0x01ED99 = **126,361** counts. The mask keeps the 18 valid bits (maximum 262,143). The `(uint32_t)` casts make the shift happen in 32 bits.

**Saturation:** `HeartRate::update` and `SpO2::update` treat a reading ≥ 0x3FFF0 (within 16 counts of full scale) or exactly 0 as clipped or failed and `reset()` everything.

**Skin contact:** there is no contact sensor. `HeartRate` infers contact from the IR baseline: `IR_baseline > CONTACT_LEVEL` (5000 counts) after 200 settled samples. *(Measured at 8.8 mA: uncovered 800–2,700 counts; skin 130,000–170,000; board face-down on a desk about 7,600, a false "contact" that the amplitude check then rejects. At 40 mA skin reads 140,000–190,000.)*

**Motion artifacts:** a movement makes a large spike, which raises the RMS amplitude, so ordinary dips stop counting as beats until it passes; gaps far from the shown rate are ignored by the 10 bpm rule. The sketch also has an accelerometer/gyroscope motion flag that can pause the pulse calculations (`PAUSE_WHEN_MOVING`), but it is **switched off**: measuring through movement recovered faster in use. There is no motion *cancellation* **[Not implemented]**.

---

## 2.4 How the pieces are wired

| Signal | ESP32 pin | Notes |
|---|---|---|
| SDA (both sensors) | GPIO 21 | `Wire.begin(21, 22)` in `setup()` |
| SCL (both sensors) | GPIO 22 | 400 kHz (`Wire.setClock(400000)`) |
| Power | 3.3 V / GND | Check each breakout's regulator; many MAX30102 boards have 1.8 V and 3.3 V regulators on board |
| INT pins | not connected in software | Possible future improvement (FIFO almost-full, MPU data-ready) |

Pull-up resistors: the I2C lines need pull-ups (typically 4.7 kΩ to 3.3 V). Most breakout boards include them. The ESP32's internal pull-ups (about 45 kΩ) are too weak for 400 kHz on their own. *Not documented in the repository which pull-ups are fitted; check your boards.*

## 2.5 Hardware summary table for the presentation

| Component | Role | Key numbers used in code |
|---|---|---|
| ESP32 NodeMCU-32S | Processing, BLE, timing | 240 MHz dual core, FPU, 520 KB RAM; 46% flash, 13% RAM used |
| MPU6050 @ 0x68 | Steps (acceleration + rotation), motion flag | ±4 g (8192 LSB/g), ±500 °/s (65.5), DLPF 44 Hz, 100 Hz |
| MAX30102 @ 0x57 | Red + IR PPG for heart rate and SpO₂ estimate | 100 sps, 18-bit, 411 µs, 16384 nA, 40 mA, FIFO 32 |
| I2C bus | Both sensors | 400 kHz, GPIO 21/22 |
| BLE | To iPhone | 1 service, 2 notify characteristics (snapshot, diagnostics), 20 bytes each once a second |
| USB serial | Only the temporary debug copy (`replay/debug_firmware.py`) | 115200 baud; the normal firmware has no Serial code |

## 2.6 References

1. Espressif Systems, *ESP32 Series Datasheet* and *ESP32 Technical Reference Manual*. https://www.espressif.com/en/support/documents/technical-documents
2. InvenSense (TDK), *MPU-6000 and MPU-6050 Product Specification* (PS-MPU-6000A) and *Register Map and Descriptions* (RM-MPU-6000A). Register map: https://invensense.tdk.com/wp-content/uploads/2015/02/MPU-6000-Register-Map.pdf
3. Maxim Integrated / Analog Devices, *MAX30102 High-Sensitivity Pulse Oximeter and Heart-Rate Sensor for Wearable Health*, datasheet. https://www.analog.com/media/en/technical-documentation/data-sheets/MAX30102.pdf
4. Maxim Integrated, application notes on SpO₂ calculation (the source of the common linear approximation $110 - 25R$), e.g. AN6409 / the MAXREFDES117 reference design.
5. J. Allen, "Photoplethysmography and its application in clinical physiological measurement," *Physiological Measurement* 28 (2007) R1–R39.
6. Arduino-ESP32 core documentation: https://docs.espressif.com/projects/arduino-esp32/
7. Project documents: `README.md`, `archive/docs-full/ENGINEERING.md`, `archive/docs-full/PPG_TEST.md`, `docs/CODE_GUIDE.md`.

*Not independently re-verified while writing: the exact ESP32 chip revision and flash size on your board, typical current-consumption values, MPU6050 noise/bias figures, and the MAX30102 LED wavelengths. They are standard datasheet values; quote them as such.*
