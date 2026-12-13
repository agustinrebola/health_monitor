# 5. Source Code Explanation

Part of the HealthWatch study guide. This chapter gives a **card for every class and function** (purpose, inputs, outputs, state, frequency, side effects, failure modes) and walks through the significant lines. For a strictly line-by-line commentary of every file, with the code copied in, use `docs/CODE_GUIDE.md`; it is generated from the current source and refuses to build if any line is unexplained.

All identifiers are exactly as in the current code. Line numbers refer to the current files.

**Files covered**

| File | Lines | Role |
|---|---|---|
| `HealthWatch/HealthWatch.ino` | 194 | Sketch: settings, globals, `most_common_reading`, `setup()`, `loop()` |
| `HealthWatch/src/IMU.h/.cpp` | 28 + 76 | MPU6050 driver |
| `HealthWatch/src/MAX30102.h/.cpp` | 27 + 112 | Pulse sensor driver |
| `HealthWatch/src/Steps.h/.cpp` | 44 + 204 | Step counter (stride autocorrelation) |
| `HealthWatch/src/HeartRate.h/.cpp` | 68 + 294 | Heart rate (beats, median of gaps) |
| `HealthWatch/src/SpO2.h/.cpp` | 61 + 202 | Blood-oxygen estimate |
| `HealthWatch/src/Bluetooth.h/.cpp` | 52 + 192 | BLE service, two packets, advertising watchdog |
| `ios/HealthWatch/*.swift` | 6 files, 1,245 lines | iPhone app |
| `replay/` | | `ppg_replay.cpp`, `build.sh`, `capture_ppg.py`, `debug_firmware.py`, `live_pulse.py`, `filter_stages.py` |

---

## 5.1 C++ details that appear everywhere

| Concept | Where | What to say |
|---|---|---|
| `uint8_t`, `int16_t`, `int32_t`, `uint32_t` | everywhere | Fixed-width integer types from `<stdint.h>`. Used because register and packet sizes are exact. `int` is 32-bit on the ESP32 but its size is not guaranteed by the language. |
| Unsigned time arithmetic | `next_imu_time_us`, `last_motion_time_ms` | `micros()`/`millis()` return `uint32_t`. Unsigned subtraction is exact modulo $2^{32}$, so differences stay correct across a wrap. |
| `(int32_t)(a - b) >= 0` | sketch lines 102, 106, 137, 173 | Reinterprets the wrapped difference as signed: "is a at or after b". |
| `float` vs `double` | all filters use `float` and `f` suffixes (`0.02f`) | The ESP32 FPU is single-precision. Without the `f`, `0.02` is a `double` and the expression would be computed in slow software double precision. |
| C-style casts | `(uint8_t)(heart.bpm + 0.5f)`, `(int16_t)(...)`, `(uint32_t)sample_bytes[0]`, `(float)ir`, `(uint16_t)steps.cadence` | Truncate to a byte after rounding; reinterpret 16 bits as signed; widen before shifting; convert to float for the filters; truncate the cadence. |
| Bitwise ops | `<< 8`, `>> 8`, `\|`, `&`, `\|=`, `& 0x1F`, `& 0x3FFFF` | Assembling bytes, splitting numbers into bytes, setting flag bits, keeping the low N bits (mod $2^N$). |
| `%` (modulo) | ring buffers | `index = (index + 1) % SIZE` wraps to 0 at the end. |
| `static const` | settings in `.cpp` files and the sketch | A constant private to the file (internal linkage), no RAM. |
| `static const int` in a class | `HeartRate::BEAT_WINDOW = 41`, `Steps::HISTORY = 520` | A compile-time class constant that can size arrays (`beat_window[BEAT_WINDOW]`). |
| `#define` | `MPU6050_ADDR`, `MAX30102_ADDR`, `SERVICE_UUID` | Text substitution before compiling. |
| Include guards | every `.h` (`#ifndef IMU_H` …) | Stop a header from being compiled twice in one translation unit. |
| References `float&`, `uint8_t&` | `SpO2::filter`, `most_common_reading` | The function modifies the caller's variables, so one function serves both colours; the most common value is written into the caller's variable. |
| `const` reference | `send_diagnostics(const HeartRate& heart)` | Reads the object without copying it and without being able to change it. |
| Pointers | `NimBLECharacteristic* snapshot`, `uint8_t* destination`, `float* average_history`, `const float* axes[3]` | Objects owned by NimBLE; a position inside the packet (`packet + 4`); one colour's array; the three axis histories in one loop. |
| `memcpy` | `send_diagnostics` | Copies the four bytes of a `float` into the packet (IEEE 754, little-endian on the ESP32). |
| `*this` | `Bluetooth::Bluetooth() : callbacks(*this)` | Gives the nested callback object a reference to its owner. |
| `override` | `onConnect`, `onDisconnect` | The compiler checks that these really override the base-class virtual functions. |
| Memory | all objects are globals | Static allocation at link time. **No `new`, no `malloc`** (NimBLE allocates internally). Locals (`raw[7]`, `sample_bytes[6]`, `packet[20]`, `sorted_gaps[5]`) are on the stack. |
| Object sizes | | `Steps` about 6.3 KB (3 × 520 floats), `HeartRate` about 290 B (10 + 41 floats, 5 + 3 gaps), `SpO2` about 160 B; the count arrays in the sketch 714 B. |

---

## 5.2 `HealthWatch.ino`: the sketch

### Settings and globals (lines 1–47)

| Identifier | Type | Value | Purpose |
|---|---|---|---|
| `IMU_PERIOD_US` | `static const uint32_t` | 10000 | IMU slot length (100 Hz) |
| `BLE_PERIOD_MS` | `static const uint32_t` | 1000 | packets once a second |
| `PPG_RETRY_MS` | `static const uint32_t` | 2000 | pulse-sensor retry while it is missing |
| `MOTION_ACCELERATION_G`, `MOTION_ROTATION_DPS`, `MOTION_HOLD_MS` | `static const` | 0.15, 40, 1500 | when the wrist counts as moving |
| `PAUSE_WHEN_MOVING` | `static const bool` | **false** | whether the motion flag is passed on |
| `imu`, `ppg`, `steps`, `heart`, `oxygen`, `ble` | class objects | | One per module, global so they live for the whole run |
| `imu_present`, `ppg_present` | `bool` | false | Result of `init()` (`ppg_present` retried) |
| `next_imu_time_us`, `next_ble_time_ms`, `next_ppg_retry_ms` | `uint32_t` | 0 | deadlines |
| `last_motion_time_ms` | `uint32_t` | 0 | last time the wrist moved |
| `heart_rate_counts[256]`, `oxygen_counts[101]` | `uint16_t` arrays | 0 | how often each value appeared this second |
| `heart_rate_bpm`, `heart_rate_valid`, `oxygen_percent`, `oxygen_valid` | | | the values of the last second, sent to the phone |

**Why global?** In Arduino, `setup()` and `loop()` take no parameters, so state that must survive between `loop()` calls has to be global. Global objects are also constructed before `setup()` runs, which is why the constructors must not touch I2C.

### `most_common_reading(counts, size, reading)` (lines 47–72)

- **Purpose:** the **mode** of a second's readings. Loops over all `size` entries, keeps the index with the highest count (`>`, so on a tie the lower value wins), and clears every count for the next second.
- **Returns** false if nothing was counted; otherwise writes the index into `reading` (a reference).
- **Cost:** 256 + 101 iterations once a second, negligible.
- **Why not the average?** A second in which the rate changes from 84 to 86 halfway would average to 85, a value that never occurred; the mode is always a value the code really reported.

### `setup()` (lines 75–91)

- Line 81 `Wire.begin(21, 22)`: I2C controller on SDA 21 / SCL 22. Line 82 `Wire.setClock(400000)`: fast mode.
- Lines 85–86: `imu_present = imu.init(); ppg_present = ppg.init();`. Each returns true only if the chip acknowledged all writes (MAX30102 also its part ID).
- Line 89: `ble.init("HealthWatch")`: starts NimBLE and advertising (blocks for a noticeable time; the FIFO may overflow meanwhile, which `available()` handles).
- Line 90: `next_imu_time_us = micros();`.
- **No `Serial.begin`:** the normal firmware has no serial output. `replay/debug_firmware.py` flashes a temporary copy that adds it, then restores this one.
- **If line 82 is removed:** the bus runs at 100 kHz, four times slower per transaction; still workable.

### `loop()` (lines 94–194)

**Block 1: IMU and motion (lines 100–130)**

```cpp
const uint32_t current_time_us = micros();
if ((int32_t)(current_time_us - next_imu_time_us) >= 0) {
  next_imu_time_us = next_imu_time_us + IMU_PERIOD_US;      //fixed 10 ms grid
  if ((int32_t)(current_time_us - next_imu_time_us) >= 0) { //still late: resync
    next_imu_time_us = current_time_us + IMU_PERIOD_US;
  }
  if (imu.read()) {
    steps.update(imu.ax, imu.ay, imu.az, imu.gx, imu.gy, imu.gz);   //(one argument per line in the file)
    ...acceleration and rotation magnitudes...
    if (fabsf(acceleration_magnitude - 1.0f) > MOTION_ACCELERATION_G ||
        rotation_magnitude > MOTION_ROTATION_DPS) {
      last_motion_time_ms = millis();
    }
  }
}
```

- Adding the period keeps a drift-free grid (average exactly 100 Hz). Setting `now + period` every time would add the lateness of every read.
- **Remove the resync** and, after a 50 ms stall, the loop would fire 5 reads back to back; the MPU6050 would return the same latest sample several times, and the step counter's 3-second window would be distorted.
- The motion check uses 1.0 g as rest; this sensor reads about 1.08 g at rest, which is inside the 0.15 g margin.

**Block 2: the motion flag (line 134)**: `wrist_moving = PAUSE_WHEN_MOVING && imu_present && millis() - last_motion_time_ms < MOTION_HOLD_MS`. With the pause off it is always false; the `&&` short-circuits, so the rest is not even evaluated.

**Block 3: pulse-sensor retry (lines 136–142)**: if the MAX30102 did not answer, `ppg.init()` is tried every 2 s, and `heart` and `oxygen` are reset when it is. Added after the sensor once failed to start at power-up and the watch showed "Pulse sensor not detected" until it was restarted.

**Block 4: drain the PPG FIFO and count the values (lines 144–162)**

```cpp
const uint32_t overflows_before = ppg.overflows;
while (ppg.available() && ppg.read()) {
  heart.update(ppg.ir, wrist_moving);
  oxygen.update(ppg.red, ppg.ir, heart.valid, wrist_moving);
  if (heart.valid) { ...heart_rate_counts[rounded_bpm] + 1... }
  if (oxygen.valid) { ...oxygen_counts[rounded_percent] + 1, capped at 100... }
}
```

- `&&` short-circuits, so `read()` is called only if samples are waiting.
- **Order matters:** `heart.update` runs before `oxygen.update`, so `heart.valid` is current for this sample.
- **One count per sample:** a value held for 70 of the second's 100 samples gets 70 counts.
- **Cost:** `available()` makes 3 I2C register reads on **every** pass even when nothing is waiting (a design weakness, see 5.10).

**Block 5: overflow (lines 164–168)**: if `ppg.overflows` changed, samples were lost, so `heart.reset()` and `oxygen.reset()`: a waveform with a hole would give a wrong gap.

**Block 6: once a second (lines 170–189)**: `most_common_reading` for both values, `ble.send(...)` (one argument per line), `ble.send_diagnostics(heart)`, `ble.keep_advertising()`. `next_ble_time_ms = current_time_ms + BLE_PERIOD_MS` (now + period: may drift a few ms per second, irrelevant for a display).

**Line 193:** `delay(1)` gives background and idle tasks time to run (the idle task feeds the watchdog).

---

## 5.3 `IMU` (MPU6050)

### `IMU::IMU()` (lines 6–17)
Sets `sensor_present = false` and all six readings to 0. No I2C (the constructor runs before `Wire.begin`).

### `bool IMU::write_register(uint8_t reg, uint8_t value)` (lines 19–25)
- **Purpose:** one I2C register write. **Returns:** true if every byte was ACKed (`Wire.endTransmission() == 0`).
- `beginTransmission` only buffers; `endTransmission()` sends S, address+W, reg, value, P.
- **Errors:** NACK (missing device), bus error. The return codes 1–5 are collapsed to false.

### `bool IMU::init()` (lines 28–35)
- Five writes joined by `&&`: if one fails, the rest are skipped and the result is false. Register meanings are in `02`, §2.2.7.
- **If the `0x6B` write were removed:** the chip stays asleep and returns zeros forever.
- **If `0x19` were 0x04:** 1000/5 = 200 Hz output, but the sketch still reads at 100 Hz, so half the samples are never read (harmless, just wasted).

### `bool IMU::read()` (lines 42–76)
- **Returns** false if not present, on NACK, or if fewer than 14 bytes arrive.
- `endTransmission(false)`: repeated start. **If changed to `true` (STOP):** the MPU6050 keeps its register pointer, so it would usually still work on this chip, but the repeated start is the documented, atomic way to do a register read. Some devices reset the pointer on STOP.
- Loop of 7: `raw[i] = (int16_t)((high_byte << 8) | low_byte)`. `high_byte` is a `uint8_t`, promoted to `int` before the shift (so no overflow), then the cast reinterprets it as signed.
- Conversions: `raw / 8192.0f` (g), `raw / 65.5f` (°/s). The `.0f` forces float division; `raw / 8192` would be integer division (0 or ±1, ±2…).
- **Execution frequency:** 100 Hz. **Side effects:** updates the six public members.

---

## 5.4 `MAX30102`

### Constructor (lines 8–15)
Sets `sensor_present = false`, and `red`, `ir` and `overflows` to 0, one per line.

### `write_register` / `read_register` (lines 18–38)
`read_register` returns 0 on failure. **Ambiguity:** a real register value of 0 and a failure look the same. In `available()` this means a failed read of 0x05 looks like "no overflow", and failed pointer reads give 0, so the result is 0: safe failure.

### `bool MAX30102::init()` (lines 44–65)
- Part ID check (`!= 0x15`: return false): protects against the wrong device or a dead bus.
- Reset, then `delay(10)`: the only blocking delay apart from the `delay(1)` at the end of `loop()`.
- Eight writes joined by `&&` (see the register table in `02`).
- **If FIFO_CONFIG enabled rollover (0x10):** a full FIFO would overwrite old samples, never report overflow, and the sketch would get a sequence with a silent gap. The current design prefers a detectable loss.
- **If SPO2_CONFIG were 0x63 (pulse width 118 µs):** 16-bit data, and the low two bits would read 0 (less resolution, lower SNR).

### `uint8_t MAX30102::available()` (lines 68–88)
- **Returns** the number of unread samples (0–31).
- **Overflow branch** (76–82): clears write pointer, overflow counter and read pointer, `overflows = overflows + 1`, returns 0.
- Normal branch: `(write_pointer - read_pointer) & 0x1F`. Both operands are promoted to `int`, the result can be negative, and the mask gives the correct 0–31 value (see E5 in `04`).
- **Called:** every loop pass, plus once per sample drained.

### `bool MAX30102::read()` (lines 91–112)
- Reads 6 bytes from register 0x07 (FIFO_DATA). The chip auto-increments its read pointer after each complete sample.
- Assembly: `(((uint32_t)b0 << 16) | ((uint32_t)b1 << 8) | b2) & 0x3FFFF`. **If the `(uint32_t)` casts were removed:** `uint8_t` is promoted to `int` (32-bit on the ESP32), so `<< 16` would still fit. The cast is defensive and portable (on a 16-bit `int` platform it would overflow).
- **If `& 0x3FFFF` were removed:** the top 6 bits of the 24 are documented as unused (normally 0), so usually no change; the mask guarantees the 18-bit range.
- Does **not** check `sensor_present` (it relies on `available()` returning 0).

---

## 5.5 `Steps`

### State (`Steps.h`)

| Member | Type | Units | Role |
|---|---|---|---|
| `HISTORY` | static const int = 520 | samples | 3 s window + the longest stride |
| `ax_history`, `ay_history`, `az_history` | float[520] | g | the last 5.2 s of each axis |
| `history_write_index`, `history_sample_count` | int | | ring-buffer position; samples stored (max 520) |
| `samples_since_scan` | int | | counts to 100 (one second) |
| `rotation_sum` | float | °/s | sum of the rotation magnitudes this second |
| `last_lag` | int | samples | stride of the previous search, 0 = none |
| `step_credit` | float | steps | the part below one step, carried to the next second |
| `held_steps`, `held_seconds` | float, int | steps, s | steps of uncertain seconds, waiting for confirmation |
| `count` | uint32_t (public) | steps | total since boot |
| `walking` | bool (public) | | this second was walking |
| `cadence` | float (public) | steps/min | 0 when not walking |

### `void Steps::reset()` (lines 22–46)
Clears the three histories (520 iterations), the counters, `last_lag = 0`, and the results.

### `float Steps::correlation(int lag)` (lines 54–106)
- **Input:** `lag` in samples (80–220, or twice the found lag). **Output:** Pearson r over the three axes together, or 0 if a window does not move.
- For each axis: first pass, the averages of the newer and older windows; second pass, the three sums of products of the deviations. The axes' sums are added before dividing.
- Indices: `newer_index = history_write_index - 1 - i` and `older_index = newer_index - lag`, both wrapped by adding `HISTORY`.
- **Complexity:** O(3 × 2 × WINDOW) per lag.
- `const float* axes[3]` lets one loop serve the three arrays.

### `void Steps::update(ax, ay, az, gx, gy, gz)` (lines 114–204)
In order:

1. **Store** (122–128): each axis into its history, advance with `% HISTORY`, count up to 520.
2. **Rotation** (131–132): add $\sqrt{g_x^2+g_y^2+g_z^2}$; count the sample.
3. **Once a second** (135–143): if fewer than 100 samples, return. Compute `rotation_average`, clear the sum. If the history is not full yet (the first 5.2 s), return.
4. **Best stride** (146–154): `correlation` for 80…220, keep the highest.
5. **Double check** (158–164): if `lag * 2 <= 220` and `correlation(lag * 2) >= best - 0.1`, take twice the lag.
6. **Agreement** (167–170): `last_lag != 0` and within 15%; then `last_lag = lag`.
7. **Walking** (173–175): the three conditions.
8. **Not walking** (178–191): `cadence = 0`; if the wrist is swinging and fewer than 3 seconds are held, add `200 / lag` to `held_steps`; otherwise drop them.
9. **Walking** (194–202): `cadence = 12000 / lag`; add `200 / lag + held_steps` to `step_credit`; move whole steps into `count`.

**Real example (recorded walk):** at t = 10 s the score was 0.06 (an uneven second) but the wrist was swinging, so 1.75 steps were held; at 13 s the walk was confirmed again and the held steps were added with that second's, taking the count to 14. Final: 86 of 88.

**What if `DOUBLE_MARGIN` were 0?** Then twice the lag would only win when it scored *higher*. On the recorded walk the single-step lag sometimes scored slightly higher than the stride, so those seconds counted 2.5 steps instead of 1.25: 93 instead of 86.

---

## 5.6 `HeartRate`

### State (`HeartRate.h`)

| Member | Type | Role |
|---|---|---|
| `AVERAGE_SAMPLES`, `BEAT_HALF_WIDTH`, `BEAT_WINDOW`, `GAP_COUNT`, `CHANGE_GAPS` | static const int = 10, 20, 41, 5, 3 | sizes |
| `IR_baseline`, `drift_filter1`, `drift_filter2`, `pulse_signal`, `pulse_signal_energy` | float | filter states |
| `average_history[10]`, `average_write_index`, `averaged_pulse_signal` | | rolling average |
| `beat_window[41]`, `window_write_index` | | the last 0.41 s of the averaged signal |
| `sample_number`, `last_beat_sample`, `samples_since_gap` | int32_t | time in samples; −1 = no beat to measure from |
| `beat_gaps[5]`, `gap_write_index`, `gap_count` | int | the gaps for the median |
| `ignored_gaps[3]`, `ignored_count` | int | gaps ignored by the 10 bpm rule that agree with each other |
| `diagnostic_reason`, `diagnostic_beat_strength`, `diagnostic_gap` | public | sent to the phone |
| `bpm`, `valid`, `contact`, `amplitude` | public | results |

### `void HeartRate::reset()` (lines 24–54)
Zeros the filters, the rolling average, the beat window and `sample_number`, then `forget_beats()`. Called by the constructor, on a clipped or empty sample, and by the sketch on FIFO overflow and after the sensor retry.

### `void HeartRate::forget_beats()` (lines 57–69)
Clears the beats and gaps and sets `bpm = 0`, `valid = false`, but keeps the filters. Called without contact and when no new gap arrived for 10 s.

### `bool HeartRate::find_beat()` (lines 77–144)
- **Middle sample:** `window_write_index - 1 - BEAT_HALF_WIDTH`, wrapped; its sample number is `sample_number - 1 - BEAT_HALF_WIDTH`.
- **Three tests:** the lowest of the window (`middle_value != lowest_value` returns false); `-middle_value >= 0.8 * amplitude`; at least `MIN_GAP` after the last beat.
- **Strength** for the diagnostics: depth / amplitude.
- **Gap:** only if there was a last beat and the gap is ≤ 150. Then the **10 bpm rule**: while `valid`, a gap whose bpm is more than 10 away from `bpm` is ignored; ignored gaps that agree with the previous ignored one are collected, and at 3 they replace the stored gaps. Otherwise `store_gap(gap)` and the run of ignored gaps ends.
- `last_beat_sample = middle_sample` (also after a gap too long to keep: the next gap is measured from here).
- **What if a beat comes after more than 1.5 s?** The gap is not kept, but the beat becomes the new reference.

### `store_gap`, `median_gap` (lines 147–177)
`store_gap` writes into the ring of 5, counts up to 5 and resets `samples_since_gap`. `median_gap` copies the gaps, sorts them with a simple exchange sort (at most 10 comparisons) and returns the middle one (`gap_count / 2`). With 4 gaps it returns the upper middle one.

### `void HeartRate::update(uint32_t ir, bool wrist_moving)` (lines 185–294)
In order:

1. **Clip/empty** (188–192): `ir == 0 || ir >= 0x3FFF0`: `reset()`, reason 3.
2. **Seed** (195–197) and **filters** (200–211).
3. **Rolling average** (214–223) and **beat window** (226–229), sample counters.
4. **Amplitude** (232–233).
5. **Contact** (236): after 200 samples, `IR_baseline > 5000`. Without it: reason 1, `forget_beats()`, return.
6. **Hold limit** (246–248): more than 1000 samples without a new gap: `forget_beats()`.
7. **Moving** (252–256, only when the pause is on): reason 8, `last_beat_sample = -1`, return.
8. **Too small** (259–262): amplitude < 12: reason 2, return (the rate is held).
9. **`find_beat()`** (265).
10. **Agreement before the first value** (270–284).
11. **Rate** (287–293): with ≥ 3 gaps, `bpm = 6000 / median`, `valid = true`, reason 7; otherwise reason 6.

**Real timeline (sitting wrist, from the firmware dump):** contact at 2.0 s; first beat at sample 186; gaps 84, 64, 70 do not agree, so only 70 is kept; with 70, 70, 63 the first value, **85.7 bpm, at 5.6 s**; later gaps of 51, 40 and 57 samples (extra dips) are ignored by the 10 bpm rule; the rate stays at 84.5–85.7 for the whole minute, valid 81% of the time.

**What if the agreement check were removed?** A noisy first set of gaps (for example 84, 64, 70) would give a first value, and the 10 bpm rule would then ignore the true gaps until three of them agreed. That happened in testing: a wrong first value locked in.

---

## 5.7 `SpO2`

### `void SpO2::filter(signal, baseline&, drift_filter1&, drift_filter2&, pulse_signal&, pulse_energy&, float* average_history)` (lines 59–95)
The HeartRate chain and rolling average, parameterised by reference. Seeding uses `samples_seen == 0`; `average_write_index` is advanced once in `update` after **both** calls, so red and IR stay in step.

### `void SpO2::update(red, ir, pulse_valid, wrist_moving)` (lines 103–202)
1. Clip/empty in either colour: `reset()`.
2. Filter red, then IR; advance the average index.
3. Counters: `samples_seen` up to `WARMUP` (400), `samples_since_update`, `samples_since_estimate`, `samples_since_motion` (0 while moving, then up to 300).
4. Every `UPDATE_EVERY` (25) after warm-up.
5. `!pulse_valid`: `valid = false`.
6. Still settling after movement: hold, unless more than 1000 samples since the last estimate.
7. Division guards; `ratio = (sqrtf(red_pulse_energy) / red_baseline) / (sqrtf(IR_pulse_energy) / IR_baseline)`.
8. Outside 0.2–1.4: `valid = false`.
9. `new_percent = 107 - 25 * ratio`, capped at 100.
10. Smooth (0.9/0.1) or take as is; `valid = true`; `samples_since_estimate = 0`.

**Measured behaviour:** live at rest the ratio's middle value was 0.396 (0.37–0.43), so 97% after the shift. The 0.4 lower limit used before rejected 82% of those ratios (the reading blinked); 0.2 accepts them.

---

## 5.8 `Bluetooth`

### `static void create_32_bit_value(uint8_t* destination, uint32_t value)` (lines 10–15)
Little-endian store: `destination[k] = value >> 8k` (assignment to `uint8_t` keeps the low 8 bits).

### Constructor (lines 18–24)
`callbacks(*this)` in the initializer list: the member `callbacks` holds a reference to its owner, so its handlers can set `owner.phone_connected`.

### `onConnect` / `onDisconnect` (lines 27–35)
Called from NimBLE's task. They only set a `bool`. *(Strictly, a flag written from another task should be `volatile` or atomic; on the ESP32 a single `bool` cannot be torn, and the worst case is one late notify.)*

### `void Bluetooth::init(const char* name)` (lines 37–64)
`NimBLEDevice::init(name)`; create the server; register the callbacks; `advertiseOnDisconnect(true)`; create the service and **two** characteristics (snapshot and diagnostics) with `READ | NOTIFY` (NimBLE adds the 0x2902 CCCD automatically); `start()`; advertising with the service UUID, the name in the scan response (both would not fit in the 31-byte advertising packet); `start()`.

### `void Bluetooth::send(...)` (lines 71–136)
Ten parameters, one per line. Builds the 20-byte packet:

| Byte | Field | Code |
|---|---|---|
| 0 | version = 1 | `packet[0] = 1` |
| 1 | flags: bit0 IMU, bit1 PPG, bit2 HR valid, bit3 contact, bit4 SpO₂ valid | aligned `if (...) packet[1] \|= 1, 2, 4, 8, 16` |
| 2 | activity: 2 walking, 1 stationary | if/else |
| 3 | quality: 0 no contact, 3 HR valid, 2 otherwise | if/else if/else |
| 4–7 | sequence number (u32 LE), **then** `sequence_number = sequence_number + 1` | `create_32_bit_value` |
| 8–11 | `millis()` uptime (u32 LE) | |
| 12–15 | steps (u32 LE) | |
| 16–17 | cadence (u16 LE) | `cadence`, `cadence >> 8` |
| 18 | heart rate bpm or 0 | |
| 19 | SpO₂ % or 0 | |

Then `snapshot->setValue(packet, sizeof(packet))` (always, so a READ gets the latest) and `notify()` only if `phone_connected`.

### `bool Bluetooth::is_connected()` (lines 139–141)
Returns `phone_connected`. Not called by the sketch.

### `void Bluetooth::keep_advertising()` (lines 148–164)
Once a second: if a phone is connected or the watch is advertising, `silent_checks = 0`. Otherwise count; at two silent checks in a row, `advertising->start()`. **Why two:** while a connection is being set up there is briefly no advertising and no connection yet. **Why at all:** in a diagnostic run the board printed `conn_count=0 adv=0`: advertising had stopped with no phone connected, and nothing could find the watch until a restart.

### `void Bluetooth::send_diagnostics(const HeartRate& heart)` (lines 171–192)
A second 20-byte packet: version, reason, last gap, valid, uptime, and three floats copied with `memcpy` (IR baseline, amplitude, beat strength). The snapshot packet stays unchanged, so the app's decoder did not need a new version.

---

## 5.9 iPhone app (Swift)

| Type / function | File | Purpose | Notes |
|---|---|---|---|
| `HealthWatchApp` | `HealthWatchApp.swift` | `@main`; creates `HistoryStore` and `BluetoothManager` as `@StateObject`; injects them with `.environmentObject`; `save_now()` when going to the background | |
| `WatchProtocol` | `BLEProtocol.swift` | the three UUIDs | must match `Bluetooth.cpp` |
| `Activity`, `PPGQuality` | same | `UInt8` raw-value enums with display `title` | some cases are never sent by this firmware |
| `WatchSnapshot` | same | one decoded packet (`Codable`, `Identifiable`) | `CodingKeys` keep the original JSON names (`deviceID`, `heartRate`, ...) for saved history |
| `WatchSnapshot.decode(_:device_id:at:)` | same | rejects anything not 20 bytes / version 1 / valid enums; `read_uint16`, `read_uint32`; heart rate and SpO₂ become `nil` unless their flag bit is set | returns `Self?` |
| `BluetoothManager` | `BluetoothManager.swift` | `CBCentralManager` delegate; `scan()`, `connect(_:)`, `disconnect()`, `reconnect(_:)`; publishes `devices`, `snapshot`, `status`, `watch_connected`, `held_heart_rate`, `held_oxygen`, `diagnostic_rows` | `manual_disconnect` decides whether to reconnect |
| `record_diagnostics` | same | decodes the diagnostics packet (floats with `Float(bitPattern:)`), keeps 600 rows | CSV shared from the heart-rate box's menu |
| `didDisconnectPeripheral`, `didFailToConnect` | same | call `central.connect` again unless the user tapped Disconnect | a CoreBluetooth connect request never times out |
| `GraphPoint`, `VitalsSummary` | `HistoryStore.swift` | a point of a graph; one minute's sums, counts, lowest and highest | sums (not averages) so minutes join into hours exactly |
| `HistoryStore` | same | records (≤ 10,000, one per minute); vitals per minute for 30 days in `vitals.json`; saves at most every 5 s | |
| `last_hour_heart_rate`, `last_hour_oxygen`, `vitals_summaries` | same | data for the graphs | |
| `daily_steps(on:live:)` | same | sums positive step increments between consecutive records of the same watch on that day, plus the live packet | a reboot adds nothing |
| `ContentView` | `ContentView.swift` | connect bar, steps today, heart rate and SpO₂ with last-hour graphs, held values in grey with "Last at ..." | `LastHourChart`, `ReadingStatus`, `y_axis_range` |
| `HistoryView` | `HistoryView.swift` | Day / Week / Month graphs (5 min, 1 h, 6 h points), average/lowest/highest, CSV export | opened by tapping a box |

---

## 5.10 Potential bugs and weaknesses (know them before the professor finds them)

| # | Where | Issue | Effect | Suggested fix |
|---|---|---|---|---|
| 1 | sketch `setup()` | `imu_present` set once, never retried (only the PPG is) | An IMU missing at boot is never found | Retry like the PPG |
| 2 | sketch `loop()` | `available()` polled on **every** pass (3 register reads) | I2C bus busy most of the time; wasted CPU and power | Poll every 20–50 ms (FIFO holds 320 ms) or use the INT pin |
| 3 | `IMU::init` | `WHO_AM_I` not checked | Any device at 0x68 is accepted | Read 0x75 and expect 0x68 |
| 4 | `IMU::read` | not synchronised with the sensor's data-ready | Occasional duplicated or skipped samples | Read on DATA_RDY, or use the MPU's FIFO |
| 5 | `Steps` | needs 5.2 s of history and two agreeing seconds | Short walks are not counted; the first steps of a walk are only partly counted | Count held seconds retroactively for longer |
| 6 | `Steps` | any rhythmic wrist motion that rotates the wrist passes | Brushing teeth or waving could count | More recordings; a classifier |
| 7 | `HeartRate` | assumes exactly 100 Hz | +0.4% bpm bias (an older recording measured 99.58 Hz) | Measure the actual rate |
| 8 | `HeartRate` contact | `IR_baseline > 5000` only | A desk reads 7,600 and counts as "contact" (the amplitude check then rejects it) | A perfusion (AC/DC) check |
| 9 | `HeartRate` | the 4 Hz ripple is only weakened | At the old LED setting, false 120–130 bpm with no pulse on two recordings | A skin no-pulse recording at 40 mA; a notch if the ripple frequency is fixed |
| 10 | `HeartRate` filters | 40 bpm passes at only 0.38 | Very slow rates are weakened | Lower the extra high-pass cutoffs |
| 11 | `SpO2` | shifted, uncalibrated formula | Plausible-looking but unvalidated numbers | Calibrate against a reference oximeter |
| 12 | `Bluetooth` | no pairing or encryption; callback flag not `volatile` | Anyone nearby can read the data | Bonding/encryption |
| 13 | sketch | `PAUSE_WHEN_MOVING` off | The motion code runs but has no effect | Remove it, or keep it as a documented option |
| 14 | power | no sleep, no measurement | Unknown battery life; a power bank's auto-off restarted the watch | Measure; use light sleep and the FIFO interrupt |
