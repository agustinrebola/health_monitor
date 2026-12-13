# 8. Code-Specific Examination

50 questions built on real snippets from the current source. Cover the answer, read the snippet, explain it out loud, then check. Line numbers refer to the current files.

---

### C1. Sketch line 10
```cpp
static const uint32_t IMU_PERIOD_US = 10000;      //100 Hz IMU readout
```
**Q:** Why `static const`, why `uint32_t`, why microseconds?
**A:** `const`: it never changes; `static`: private to this file; no RAM used. `uint32_t` matches `micros()`, so arithmetic with deadlines stays unsigned 32-bit and wraps correctly. Microseconds give finer granularity than ms for a 10 ms grid (a late read is measured to the µs).

### C2. Sketch line 102
```cpp
if ((int32_t)(current_time_us - next_imu_time_us) >= 0) {
```
**Q:** Evaluate it for `current_time_us = 5` and `next_imu_time_us = 4294967290`.
**A:** Unsigned: 5 − 4,294,967,290 = 11 (mod 2³²). Cast to signed: +11 ≥ 0, so true: the deadline passed 11 µs ago, across the wrap. A plain `>=` comparison would say false for 71 minutes.

### C3. Sketch line 103
```cpp
next_imu_time_us = next_imu_time_us + IMU_PERIOD_US;   //the next reading is exactly one period later
```
**Q:** What happens if this line is replaced by `next_imu_time_us = current_time_us + IMU_PERIOD_US;`?
**A:** Each period would become 10 ms plus that read's lateness (~0.1–0.5 ms), so the rate drifts to ~95–99 Hz. Adding the period to the old deadline keeps the average at exactly 100 Hz.

### C4. Sketch lines 105–108
```cpp
//if the loop fell behind by more than one period, resync the time for the next reading
if ((int32_t)(current_time_us - next_imu_time_us) >= 0) {
  next_imu_time_us = current_time_us + IMU_PERIOD_US;
}
```
**Q:** When is this condition true, and what if it's removed?
**A:** Only if the loop was late by more than one period (e.g. a 25 ms stall: after adding the period the deadline is still 15 ms in the past). Without it, the next passes would read the IMU back-to-back until the deadline caught up, giving the step counter repeated samples, which would distort its 3-second window.

### C5. Sketch lines 111–118
```cpp
if (imu.read()) {
  steps.update(
    imu.ax,
    imu.ay,
    imu.az,
    imu.gx,
    imu.gy,
    imu.gz);
```
**Q:** Why is `read()` returning a `bool`, why does `Steps` get the gyroscope too, and why one argument per line?
**A:** `read()` reports whether all 14 bytes arrived; on false (NACK, short read, sensor absent) the step counter skips this slot. The gyroscope tells `Steps` whether the wrist is swinging (taps don't turn it). One argument per line is the project's style for long calls: each value can be read and commented on its own.

### C6. Sketch line 145
```cpp
const uint32_t overflows_before = ppg.overflows;     //stores the overflow count to check later if one happened
```
**Q:** Why store this before the loop?
**A:** To detect whether an overflow happened *during* the draining loop (line 165 compares). If one did, samples were lost, so `heart.reset()` and `oxygen.reset()`.

### C7. Sketch line 146
```cpp
while (ppg.available() && ppg.read()) {
```
**Q:** What determines when the loop terminates? Is `read()` ever called when nothing is waiting?
**A:** It stops when `available()` returns 0 (empty, not present, or overflow just cleared) or `read()` fails. `&&` short-circuits: if `available()` is 0, `read()` is not called.

### C8. Sketch lines 147–148
```cpp
heart.update(ppg.ir, wrist_moving);                 //heart rate uses the IR signal, held while the wrist moves
oxygen.update(ppg.red, ppg.ir, heart.valid, wrist_moving);  //oxygen only while the pulse is clear, held while the wrist moves
```
**Q:** Why this order? Why does `heart` get only `ir`? What is `wrist_moving` right now?
**A:** `oxygen` uses `heart.valid` for this very sample, so heart goes first. Heart rate uses IR because its pulse is larger here (0.056% vs 0.031% of the baseline at the old setting). `wrist_moving` is always false, because `PAUSE_WHEN_MOVING` is false and `&&` makes the whole expression false.

### C9. Sketch lines 151–154
```cpp
if (heart.valid) {
  const uint8_t rounded_bpm = (uint8_t)(heart.bpm + 0.5f);
  heart_rate_counts[rounded_bpm] = heart_rate_counts[rounded_bpm] + 1;
}
```
**Q:** What does `(uint8_t)(heart.bpm + 0.5f)` give for 85.71 and 84.51? How often does this run?
**A:** Adding 0.5 then truncating rounds to nearest: 86.21 → 86; 85.01 → 85. It runs once per PPG sample, so a value shown for 70 of the second's 100 samples gets 70 counts. `heart.bpm` is at most 150, so the index always fits the 256-entry array.

### C10. Sketch lines 59–65 (inside `most_common_reading`)
```cpp
for (int i = 0; i < size; i++) {
  if (counts[i] > best_count) {
    best_count = counts[i];
    best_index = i;
  }
  counts[i] = 0;                       //clears the count for the next second
}
```
**Q:** Counts are 84: 30, 85: 30, 86: 40. Which value is sent? And with 84: 40, 85: 40?
**A:** 86 (the highest count). On a tie, 84: the comparison is a strict `>`, so a later equal count doesn't replace the first. The same loop clears every count, so the next second starts from zero.

### C11. `IMU.cpp` lines 29–33
```cpp
sensor_present = write_register(0x6B, 0x01) &&     //wake up, clock from gyro PLL
                 write_register(0x1A, 0x03) &&     //low-pass filter ~44 Hz
                 write_register(0x19, 0x09) &&     //1 kHz / (9 + 1) = 100 Hz
                 write_register(0x1B, 0x08) &&     //gyro +/-500 dps
                 write_register(0x1C, 0x08);       //accel +/-4 g
```
**Q:** If the second write fails, are the others executed? What is `sensor_present`?
**A:** No: `&&` short-circuits at the first false; `sensor_present` = false. That's correct: a partially configured sensor shouldn't be used.

### C12. `IMU.cpp` line 23
```cpp
return Wire.endTransmission() == 0;
```
**Q:** What does `endTransmission()` return?
**A:** 0 on success; non-zero codes for errors (e.g. 2 = address NACK, 3 = data NACK). The comparison turns it into a `bool`.

### C13. `IMU.cpp` line 51
```cpp
if (Wire.endTransmission(false) != 0) {    //false keeps the bus for the read that follows
```
**Q:** What does `false` do?
**A:** Ends the write phase with a repeated START instead of a STOP, so the following `requestFrom` is part of the same transaction and the register pointer 0x3B is kept.

### C14. `IMU.cpp` line 61
```cpp
int16_t raw[7];                            //ax ay az temp gx gy gz
```
**Q:** Why 7 elements and why `int16_t`?
**A:** Seven 16-bit registers (accelerometer 3, temperature 1, gyro 3); signed because the sensor outputs two's complement. It's local (stack) because it's only needed during the conversion.

### C15. `IMU.cpp` line 65
```cpp
raw[i] = (int16_t)((high_byte << 8) | low_byte);   //join both bytes, the cast makes it a signed value
```
**Q:** Evaluate it for `high_byte = 0xFF`, `low_byte = 0x9C`.
**A:** 0xFF << 8 = 0xFF00; | 0x9C = 0xFF9C = 65436 (as `int`); cast to `int16_t`: −100. As gyro: −100/65.5 = −1.53 °/s.

### C16. `IMU.cpp` line 69
```cpp
ax = raw[0] / 8192.0f;                     //8192 LSB per g at +/-4 g
```
**Q:** What if it were `raw[0] / 8192`?
**A:** Integer division: 8192/8192 = 1 but 6000/8192 = 0. All sub-g information would be lost. `.0f` makes it a float division.

### C17. `IMU.cpp` line 72
```cpp
gx = raw[4] / 65.5f;                       //65.5 LSB per dps at +/-500 dps
```
**Q:** Why index 4, not 3?
**A:** Index 3 holds the temperature registers (0x41–0x42), which sit between the accelerometer and gyro data.

### C18. `MAX30102.cpp` line 5
```cpp
static const uint8_t LED_CURRENT = 0xC8;          //200 = 40 mA per LED: more light makes the pulse stand out from the sensor noise
```
**Q:** What current is that, why so much, and what if it's raised further?
**A:** 200 × 0.2 mA = 40 mA. At the old 0x2C (8.8 mA) a standing wrist's pulse was the size of the noise; at 40 mA it doubled and the noise fell to 1.5–2 counts. Raising it further (up to 0xFF = 51 mA) brings skin closer to the 262,143 limit; a clipped reading (≥ 0x3FFF0) makes `HeartRate` reset every sample. It only works together with the 16384 nA range (C21).

### C19. `MAX30102.cpp` lines 46–48
```cpp
if (read_register(0xFF) != 0x15) {
  return false;
}
```
**Q:** What does this protect against? What if the bus is dead?
**A:** A missing or different device. On a dead bus `read_register` returns 0 ≠ 0x15, so false, and `ppg_present` = false.

### C20. `MAX30102.cpp` line 59
```cpp
write_register(0x08, 0x00) &&            //no averaging, no rollover
```
**Q:** What if it were 0x10 (rollover enabled)?
**A:** A full FIFO would overwrite old samples and never increment the overflow counter; `available()` would see wr == rd (looks empty) or wrong counts, and lost samples would go undetected, creating silent gaps in the waveform.

### C21. `MAX30102.cpp` line 60
```cpp
write_register(0x0A, 0x67) &&            //16384 nA range so the brighter LED does not saturate, 100 samples/s, 411 us pulse, 18-bit
```
**Q:** Decode 0x67. What did it used to be?
**A:** 0b0_11_001_11: ADC_RGE = 11 (16384 nA), SR = 001 (100 sps), LED_PW = 11 (411 µs, 18-bit). It was 0x27 (4096 nA); the range was widened four times when the LED current went up, so skin reads 140,000–190,000 instead of saturating.

### C22. `MAX30102.cpp` lines 76–82
```cpp
if (read_register(0x05) != 0) {
  write_register(0x04, 0);                 //FIFO write pointer
  write_register(0x05, 0);                 //FIFO overflow counter
  write_register(0x06, 0);                 //FIFO read pointer
  overflows = overflows + 1;              //counts overflow events so the sketch can restart the pulse calculations
  return 0;
}
```
**Q:** Why is this check needed before computing the pointer difference?
**A:** A full FIFO has write pointer = read pointer, which the subtraction reports as 0 (empty); the chip would then never be read again. The overflow counter distinguishes full from empty.

### C23. `MAX30102.cpp` line 87
```cpp
return (write_pointer - read_pointer) & 0x1F;   //& 0x1F keeps the low 5 bits, so a negative difference wraps to the right count
```
**Q:** Evaluate it for write = 3, read = 30. Why the mask?
**A:** 3 − 30 = −27 (as `int`); & 0x1F gives 5. The pointers are 5-bit circular counters, so the mask computes the difference modulo 32.

### C24. `MAX30102.cpp` line 109
```cpp
red = (((uint32_t)sample_bytes[0] << 16) | ((uint32_t)sample_bytes[1] << 8) | sample_bytes[2]) & 0x3FFFF;
```
**Q:** Evaluate it for 0x01, 0xED, 0x99. What is the mask for?
**A:** 0x010000 | 0xED00 | 0x99 = 0x01ED99 = 126,361; & 0x3FFFF keeps 18 bits (the ADC width); the top 6 bits of the 24 are not data.

### C25. `Steps.cpp` lines 122–125
```cpp
ax_history[history_write_index] = ax;
ay_history[history_write_index] = ay;
az_history[history_write_index] = az;
history_write_index = (history_write_index + 1) % HISTORY;
```
**Q:** What is this data structure, and what does the index hold after 520 samples?
**A:** A ring buffer (circular buffer) per axis. The index goes 0…519 and back to 0, so after 520 samples it is 0 again and the oldest sample is overwritten next. It always holds the last 5.2 s.

### C26. `Steps.cpp` line 131
```cpp
rotation_sum = rotation_sum + sqrtf(gx * gx + gy * gy + gz * gz);
```
**Q:** What is this, and why the magnitude?
**A:** The speed of rotation of the wrist in °/s, regardless of the axis it turns about, added up over the second. The average is compared with 25 °/s: walking gave 35–110, taps 10–17.

### C27. `Steps.cpp` lines 135–137
```cpp
if (samples_since_scan < SCAN_EVERY) {
  return;
}
```
**Q:** How often does the code below run, and why not every sample?
**A:** Once every 100 samples, once a second. The stride search costs about 250,000 multiply-adds; every sample would be 100 times that, and a stride doesn't change faster than once a second.

### C28. `Steps.cpp` lines 141–143
```cpp
if (history_sample_count < HISTORY) {
  return;
}
```
**Q:** What does this mean for a user who starts walking right after power-up?
**A:** No stride is searched until 520 samples (5.2 s) are stored, because the longest lag (220) plus the window (300) must be in memory. After that, a walk also needs two agreeing seconds before it counts.

### C29. `Steps.cpp` lines 69–76 (inside `correlation`)
```cpp
int newer_index = history_write_index - 1 - i;
if (newer_index < 0) {
  newer_index = newer_index + HISTORY;
}
int older_index = newer_index - lag;
if (older_index < 0) {
  older_index = older_index + HISTORY;
}
```
**Q:** With `history_write_index = 10`, `i = 0`, `lag = 128`: which indices?
**A:** newer = 9 (the newest sample); older = 9 − 128 = −119, + 520 = 401. Adding `HISTORY` once is enough because both differences are smaller than 520.

### C30. `Steps.cpp` lines 93–95 (inside `correlation`)
```cpp
const float newer = history[newer_index] - newer_mean;
const float older = history[older_index] - older_mean;
sum_xy = sum_xy + newer * older;
```
**Q:** Why subtract the means?
**A:** It removes gravity's projection and the sensor offset, so only the movement is compared; this is what makes it a Pearson correlation rather than a raw product.

### C31. `Steps.cpp` line 105
```cpp
return sum_xy / sqrtf(sum_xx * sum_yy);
```
**Q:** What range can it return, and what does a bigger swing do to it?
**A:** −1 to 1 (Cauchy–Schwarz). Swinging twice as hard doubles both windows' deviations, so the numerator and denominator both grow 4 times: no change. Only the shape matters.

### C32. `Steps.cpp` lines 158–164
```cpp
if (lag * 2 <= MAX_LAG) {
  const float double_correlation = correlation(lag * 2);
  if (double_correlation >= best_correlation - DOUBLE_MARGIN) {
    lag = lag * 2;
    best_correlation = double_correlation;
  }
}
```
**Q:** The best lag is 64 (0.38) and lag 128 scores 0.33. What happens? And for best lag 128?
**A:** 64 is below `MIN_LAG` (80) so it can't be found at all; suppose 80 scored 0.38 and 160 scored 0.33: 0.33 ≥ 0.28, so the stride is 160. For 128, twice is 256 > 220, so the check is skipped.

### C33. `Steps.cpp` lines 167–169
```cpp
const bool stride_agrees =
    last_lag != 0 &&
    fabsf((float)(lag - last_lag)) <= LAG_TOLERANCE * last_lag;
```
**Q:** Why the `(float)` cast, and what if `last_lag` is 0?
**A:** `lag - last_lag` is an `int`; casting makes `fabsf` work on a float without converting through `double`. If `last_lag` is 0 (the first search), `&&` stops before the division-like comparison, and the stride does not agree: one search alone never counts.

### C34. `Steps.cpp` lines 173–175
```cpp
walking = best_correlation >= MIN_CORRELATION &&
          rotation_average >= MIN_ROTATION_DPS &&
          stride_agrees;
```
**Q:** Which condition rejects taps, which rejects random motion, which rejects one-off gestures?
**A:** Taps: the rotation (10–17 °/s). Random motion: the correlation. One-off gestures: the agreement with the previous second (and the 5.2 s history).

### C35. `Steps.cpp` lines 183–186
```cpp
if (rotation_average >= MIN_ROTATION_DPS && held_seconds < MAX_HELD_SECONDS) {
  held_steps = held_steps + 200.0f / lag;
  held_seconds = held_seconds + 1;
}
```
**Q:** Why hold steps instead of dropping them?
**A:** An uneven step or a turn makes one second fail the rhythm test while the person is still walking. Dropping that second lost about 1 step in 10 (72 of 88); holding it until walking is confirmed again gave 86–87.

### C36. `Steps.cpp` lines 197–203
```cpp
step_credit = step_credit + 200.0f / lag + held_steps;
held_steps = 0;
held_seconds = 0;
while (step_credit >= 1.0f) {
  count = count + 1;
  step_credit = step_credit - 1.0f;
}
```
**Q:** Lag 128 for four walking seconds: what are `count` and `step_credit`?
**A:** 1.5625 per second: after 1 s credit 1.5625, count 1, credit 0.5625; after 2 s, 2.125 → count 3, 0.125; after 3 s, 1.6875 → count 4, 0.6875; after 4 s, 2.25 → count 6, 0.25. The fraction is never lost.

### C37. `HeartRate.h` line 9
```cpp
static const int AVERAGE_SAMPLES = 10;   //samples in the rolling average, 0.1 s: recovers quickly after movement, the 4 Hz ripple is only weakened
```
**Q:** Why is it in the header and not the `.cpp`?
**A:** It sizes the array member `average_history[AVERAGE_SAMPLES]`, so the compiler needs it where the class is declared. A class `static const int` can size an array.

### C38. `HeartRate.cpp` lines 196–198
```cpp
if (sample_number == 0) {
  IR_baseline = ir;
}
```
**Q:** What happens without this?
**A:** The baseline would start at 0 and take about 2 s to climb to ~170,000; meanwhile `ir − IR_baseline` would be a huge fake signal, the amplitude would be enormous, and no beats could pass the depth test for many seconds.

### C39. `HeartRate.cpp` lines 214–223
```cpp
average_history[average_write_index] = pulse_signal;
average_write_index = (average_write_index + 1) % AVERAGE_SAMPLES;
float average_sum = 0;
for (int i = 0; i < AVERAGE_SAMPLES; i++) {
  average_sum = average_sum + average_history[i];
}
averaged_pulse_signal = average_sum / AVERAGE_SAMPLES;
```
**Q:** What filter is this, and what frequencies does it remove completely?
**A:** A 10-tap moving average (FIR). Zeros at multiples of 100/10 = 10 Hz: 10, 20, 30, 40, 50 Hz. It weakens 4 Hz to 0.76 and keeps 0.97 of 1.33 Hz. Summing all 10 again each sample is simpler to read than a running sum, at 10 additions per sample.

### C40. `HeartRate.cpp` line 236
```cpp
contact = sample_number >= 200 && IR_baseline > CONTACT_LEVEL;
```
**Q:** Why wait 200 samples, and why 5000?
**A:** The baseline needs about 2 s to settle (1% after 228 samples). Air reads about 1,000 counts, skin 140,000–190,000, so 5,000 sits far between them. A desk read 7,600 (a false contact the amplitude check then rejects).

### C41. `HeartRate.cpp` lines 246–248
```cpp
if (samples_since_gap > HOLD_SAMPLES) {
  forget_beats();
}
```
**Q:** What does the user see during the 10 s, and after?
**A:** During: the last rate, still `valid`, so the packet carries it. After: `valid = false`; the app keeps showing the last value in grey with its time.

### C42. `HeartRate.cpp` lines 79–82 (inside `find_beat`)
```cpp
int middle_index = window_write_index - 1 - BEAT_HALF_WIDTH;
if (middle_index < 0) {
  middle_index = middle_index + BEAT_WINDOW;
}
```
**Q:** Why the middle sample and not the newest?
**A:** A dip can only be called the lowest point once the samples after it have been seen. The middle of a 41-sample window has 20 samples on each side: 0.2 s before and after.

### C43. `HeartRate.cpp` lines 97–102 (inside `find_beat`)
```cpp
if (middle_value != lowest_value) {
  return false;
}
if (-middle_value < BEAT_LEVEL * amplitude) {
  return false;
}
```
**Q:** Why `-middle_value`? With amplitude 38.2, is a dip to −25 a beat?
**A:** Beats are dips (negative values), so their depth is the negative of the value. 0.8 × 38.2 = 30.6; 25 < 30.6, so no. Comparing floats with `!=` is safe here because `lowest_value` is a copy of one of the window's values.

### C44. `HeartRate.cpp` lines 117–118 (inside `find_beat`)
```cpp
if (valid && fabsf(gap_bpm - bpm) > MAX_JUMP_BPM) {
```
**Q:** Shown rate 85.71; a gap of 57 samples. Stored or ignored?
**A:** 6000/57 = 105.3; |105.3 − 85.71| = 19.6 > 10: ignored. Before a rate is shown (`valid` false) every gap is stored, and the agreement rule handles the first value.

### C45. `HeartRate.cpp` lines 129–136 (inside `find_beat`)
```cpp
if (ignored_count >= CHANGE_GAPS) {
  gap_write_index = 0;
  gap_count = 0;
  for (int i = 0; i < CHANGE_GAPS; i++) {
    store_gap(ignored_gaps[i]);
  }
  ignored_count = 0;
}
```
**Q:** Why is this needed?
**A:** Without it, the 10 bpm rule would ignore a real change (standing up, exercise) forever. Three ignored gaps that agree with each other mean the heart really changed, so the old gaps are replaced by them.

### C46. `HeartRate.cpp` lines 167–175
```cpp
for (int i = 0; i < gap_count; i++) {
  for (int j = i + 1; j < gap_count; j++) {
    if (sorted_gaps[j] < sorted_gaps[i]) {
      const int swap = sorted_gaps[i];
      sorted_gaps[i] = sorted_gaps[j];
      sorted_gaps[j] = swap;
    }
  }
}
```
**Q:** What sort is it, what's its cost, and why not `std::sort`?
**A:** A simple exchange sort, O(n²), at most 10 comparisons for 5 gaps: negligible. It's short and can be explained line by line; for 5 values nothing faster is needed.

### C47. `HeartRate.cpp` lines 270–283
```cpp
if (!valid && gap_count >= MIN_GAPS) {
  const float median_bpm = 6000.0f / median_gap();
  bool gaps_agree = true;
  for (int i = 0; i < gap_count; i++) {
    if (fabsf(6000.0f / beat_gaps[i] - median_bpm) > MAX_JUMP_BPM) {
      gaps_agree = false;
    }
  }
  ...keep only the newest gap if they do not agree...
```
**Q:** Gaps 84, 64, 70: what happens? Why does it exist?
**A:** Median 70 (85.7 bpm); 71.4 and 93.8 are more than 10 away, so only the newest (70) is kept. Without it, a noisy first value could be shown, and the 10 bpm rule would then ignore the correct gaps: a wrong value that locks in, which happened in testing.

### C48. `HeartRate.cpp` line 288
```cpp
bpm = 6000.0f / median_gap();
```
**Q:** Derive 6000. What's the result for a median of 70?
**A:** 100 samples/s × 60 s/min; 6000/70 = 85.71 bpm. `median_gap` returns a `float` (the middle `int`), so this is a float division.

### C49. `SpO2.cpp` lines 178 and 189
```cpp
ratio = (sqrtf(red_pulse_energy) / red_baseline) / (sqrtf(IR_pulse_energy) / IR_baseline);
...
float new_percent = 107.0f - 25.0f * ratio;
```
**Q:** Why divide each AC by its own DC? Example values? Why 107?
**A:** It removes LED brightness and tissue thickness, leaving the relative pulsatile absorption. Live at rest the ratio was 0.37–0.43 (middle 0.396), so 107 − 9.9 = 97.1%. The textbook line is 110 − 25R; it read 99–100%, so I shifted it by 3 so a resting wrist reads 97%. It is not a calibration.

### C50. `Bluetooth.cpp` lines 109–110
```cpp
create_32_bit_value(packet + 4, sequence_number);
sequence_number = sequence_number + 1;
```
**Q:** What is `packet + 4`? What does the phone see for sequence 1234? What happens after 2³² packets? Why two lines?
**A:** A pointer to byte 4 of the array (pointer arithmetic). Bytes 4–7 = D2 04 00 00. After 4,294,967,295 the counter wraps to 0; at 1 packet/s that's 136 years. Two lines so the current number goes into the packet first and only then is increased, which is clearer than hiding `++` inside the call.

---

### Extra: snippets that could produce unexpected behaviour

| Snippet | Unexpected behaviour |
|---|---|
| `imu_present = imu.init();` (only in `setup()`) | The flag stays true if the sensor dies later |
| `while (ppg.available() && ppg.read())` | `available()` is polled on every pass, keeping the I2C bus busy |
| `contact = sample_number >= 200 && IR_baseline > CONTACT_LEVEL;` | A desk counts as "contact" |
| `bpm = 6000.0f / median_gap();` | Assumes exactly 100 samples/s (an older recording measured 99.58: +0.4%) |
| `MIN_GAP = 40`, `BEAT_HALF_WIDTH = 20` | Above 150 bpm every other beat is skipped: about half the true rate |
| `PAUSE_WHEN_MOVING = false` | The motion code runs but never affects anything |
| `onConnect`/`onDisconnect` write `phone_connected` from another task | Not `volatile`; harmless on the ESP32 for a `bool`, but formally a data race |
