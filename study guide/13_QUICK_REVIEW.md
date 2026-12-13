# 13. Quick Review (read this right before the presentation)

## The 20-second story

ESP32 + MPU6050 + MAX30102 on one 400 kHz I2C bus. One non-blocking `loop()`: IMU every 10 ms → `Steps` (stride rhythm, once a second); MAX30102 FIFO drained → `HeartRate` (beats, median of gaps) + `SpO2`; once a second the most common heart rate and SpO₂ of that second go out in a 20-byte BLE notification (plus a diagnostics packet) → iPhone (decode, hold the last value, per-minute history, graphs). Everything is processed on the watch. **Works end to end; behaves as designed on recordings; 86 of 88 steps on a counted walk; no reference device for heart rate, so no accuracy claims.**

## Diagrams

![System](images/system_block.svg)

![Steps flowchart](images/steps_flow.svg)

![Heart-rate flowchart](images/hr_flow.svg)

![Timing](images/loop_timeline.svg)

## Hardware numbers

| | Value |
|---|---|
| ESP32 | NodeMCU-32S; 2× LX6 240 MHz, FPU, 520 KB SRAM *(datasheet)*; build 46% flash, 13% RAM |
| I2C | SDA 21, SCL 22, 400 kHz; MPU 0x68, MAX 0x57 (ID 0x15) |
| MPU6050 | ±4 g = 8192 LSB/g; ±500 °/s = 65.5 LSB/(°/s); DLPF 44 Hz; 1 kHz/(1+9) = 100 Hz; 14-byte burst at 0x3B |
| MAX30102 | SpO2 mode (0x09 = 0x03); 0x0A = 0x67: 16384 nA, 100 sps, 411 µs/18-bit; LED 0xC8 = 40 mA; FIFO 32, no rollover; retried every 2 s if missing |
| BLE | 1 service f0a1c001…; snapshot f0a1c002… and diagnostics f0a1c003…, READ\|NOTIFY; 20 B each once a second; advertising watchdog |
| USB serial | Not used by the firmware; only the temporary debug copy (115200 baud) |

## Essential equations

| | |
|---|---|
| Raw to units | $a = raw/8192$ g, $\omega = raw/65.5$ °/s |
| Period/frequency | $f = 1/T$; 10 ms → 100 Hz |
| Wrap-safe deadline | `(int32_t)(now - deadline) >= 0` |
| EMA | $y = y + \alpha(x - y)$, $H(z) = \dfrac{\alpha}{1-(1-\alpha)z^{-1}}$, pole $1-\alpha$, τ ≈ 1/α, $f_c ≈ \alpha f_s/2\pi$ |
| High-pass | $1 - H_{LP} = \dfrac{(1-\alpha)(1-z^{-1})}{1-(1-\alpha)z^{-1}}$ |
| Moving average | $\frac{1}{10}\sum_{k=0}^{9} z^{-k}$; zeros at 10, 20 … 50 Hz |
| Beat | lowest of ±20 samples, depth ≥ 0.8 × RMS, ≥ 40 samples after the last |
| Heart rate | $HR = 6000/\text{median of the last 5 gaps}$ |
| 10 bpm rule | ignore $G$ if $\lvert 6000/G - bpm\rvert > 10$; 3 agreeing ignored gaps = a real change |
| Stride | best Pearson $r(L)$, 3 axes, 300 samples, $L$ = 80–220; take $2L$ if $r(2L) \ge r(L) - 0.1$ |
| Steps | $200/L$ per walking second; cadence $12000/L$ |
| SpO₂ | $R = \dfrac{AC_r/DC_r}{AC_{ir}/DC_{ir}}$, $SpO_2 = \min(107 - 25R, 100)$ |
| BLE rate | 2 × 20 B × 1/s = 40 B/s |
| I2C time | ≈ (9 × bytes + 3) × 2.5 µs: IMU read ≈ 0.39 ms |

## Configuration parameters

| Steps | HeartRate | SpO2 / sketch |
|---|---|---|
| `HISTORY` 520, `WINDOW` 300, `SCAN_EVERY` 100 | α 0.02 (baseline), 0.045 ×2 (drift), 0.18 (smooth), 0.01 (energy) | `WARMUP` 400, `UPDATE_EVERY` 25 |
| `MIN_LAG` 80, `MAX_LAG` 220, `DOUBLE_MARGIN` 0.1 | `AVERAGE_SAMPLES` 10, `CONTACT_LEVEL` 5000, `MIN_AMPLITUDE` 12 | `MIN_RATIO` 0.2, `MAX_RATIO` 1.4, 107 − 25R, 0.9/0.1 |
| `MIN_CORRELATION` 0.15, `MIN_ROTATION_DPS` 25 | `BEAT_HALF_WIDTH` 20 (window 41), `BEAT_LEVEL` 0.8 | `SETTLE_AFTER_MOTION` 300, `HOLD_SAMPLES` 1000 |
| `LAG_TOLERANCE` 0.15, `MAX_HELD_SECONDS` 3 | `MIN_GAP` 40, `MAX_GAP` 150, `GAP_COUNT` 5, `MIN_GAPS` 3 | `IMU_PERIOD_US` 10000, `BLE_PERIOD_MS` 1000, `PPG_RETRY_MS` 2000 |
| | `MAX_JUMP_BPM` 10, `CHANGE_GAPS` 3, `HOLD_SAMPLES` 1000 | motion 0.15 g / 40 °/s / 1500 ms, `PAUSE_WHEN_MOVING` false |

## Filters implemented (and nothing else)

1. HR baseline α 0.02 (0.32 Hz high-pass by subtraction). 2–3. Two drift stages α 0.045 (0.73 Hz high-pass each). 4. Smoothing α 0.18 (3.17 Hz low-pass). 5. **10-sample moving average** (FIR, zeros at 10…50 Hz; 4 Hz × 0.76). Together: peak 0.66 at 1.74 Hz, −3 dB 0.81–3.71 Hz. 6. Energy α 0.01 (RMS). 7. SpO₂: the same chain per colour, plus 0.9/0.1 on the estimate. In-chip: MPU6050 DLPF 44 Hz; MAX30102 ambient light cancellation. **Steps: no filters, autocorrelation. No FFT, Butterworth, Kalman.**

## The 40 most likely questions, with short answers

1. **What is it?** A wrist prototype: steps, heart rate and an SpO₂ estimate on an ESP32, sent over BLE to an iPhone once a second.
2. **Why the ESP32?** BLE + FPU + RAM, cheap, Arduino support.
3. **Why the MPU6050?** A cheap 6-axis IMU with a DLPF and simple I2C.
4. **Why the MAX30102?** Red/IR PPG, 18-bit, ALC, FIFO, I2C.
5. **Why I2C?** Both sensors support it; two shared wires; the data rate is tiny.
6. **Why BLE?** Low power; native on iOS; 20 B fits the default MTU.
7. **Sampling rate?** 100 Hz both.
8. **Is 100 Hz enough?** Nyquist needs < 10 Hz; 100 Hz gives 10 ms resolution (~1.2 bpm at 85).
9. **How is time managed?** `micros()`/`millis()` deadlines, wrap-safe, a drift-free grid, resync.
10. **Why not `delay()`?** It blocks and causes drift.
11. **Real-time?** Soft real-time.
12. **I2C transaction?** START, address+W, register, repeated START, address+R, data with ACKs, NACK, STOP.
13. **Simultaneous sensors?** No; sequential.
14. **What filters?** Four first-order IIR stages and a 10-sample moving average, for the PPG only.
15. **Transfer function?** $\alpha/(1-(1-\alpha)z^{-1})$; the average $\frac1{10}\sum z^{-k}$.
16. **Stable?** Poles $1-\alpha$ inside the unit circle; the FIR has none.
17. **Cutoffs?** 0.32, 0.73, 0.73, 3.17 Hz; the average's zeros at 10 Hz multiples.
18. **FIR or IIR?** Both.
19. **Why the extra drift stages?** Drift 3–10× the pulse; cuts 0.5 Hz from 0.82 to 0.25.
20. **Why the rolling average?** A 4 Hz ripple made extra dips; 10 samples chosen live (5 too little, 25 slow, 50 cancelled the pulse).
21. **Step algorithm?** Once a second, autocorrelation of 3 s of acceleration on 3 axes for a stride of 0.8–2.2 s; walking if score ≥ 0.15, rotation ≥ 25 °/s, stride steady within 15%; 2 steps per stride.
22. **Why the stride?** Each wrist step makes 2–3 uneven bumps; peak counting got 22 of 88.
23. **Taps?** Rejected by the gyroscope: 10–17 °/s vs walking 35–110.
24. **Cadence?** 12000/stride.
25. **Step result?** 86 of 88 on a recorded walk; 0 for taps and sitting.
26. **Heart-rate algorithm?** Beats as dips (lowest ±0.2 s, ≥ 0.8 × RMS, ≥ 0.4 s apart); 6000 / median of 5 gaps.
27. **Wrong dips?** The beat test, the median, the 10 bpm rule, agreement of the first 3 gaps.
28. **Contact?** IR baseline > 5000 after 2 s.
29. **When is HR unavailable?** No contact; amplitude < 12 for more than 10 s; before 3 agreeing gaps.
30. **Coverage?** 81% on the sitting recording, 84.5–85.7 bpm (no reference).
31. **First reading?** About 4 beats after contact; 5.6 s in the recording.
32. **SpO₂?** Ratio of ratios + the textbook line shifted to 107 − 25R so a resting wrist reads 97%; uncalibrated.
33. **Packet layout?** Version, flags, activity, quality, sequence, uptime, steps, cadence, HR, SpO₂ (little-endian).
34. **Most common value?** One count per sample; the mode of the second is sent.
35. **Disconnection?** The watch keeps processing and advertising; the app holds the last values and reconnects by itself; steps recovered.
36. **Architecture?** Drivers / algorithms / communication / scheduler; algorithms hardware-free → replay and dump tools.
37. **Memory?** Steps ~6.3 KB; HeartRate ~290 B; SpO2 ~160 B; no heap.
38. **Validation done?** Replay on 9 PPG and 2 motion recordings; live viewer; hand counts (88 steps; 108 bpm standing).
39. **Validation needed?** A chest strap, more counted walks, a reference oximeter; MAE/RMSE/Bland–Altman, precision/recall; held-out data.
40. **Power?** Not measured; reduce with interrupts, sleep, less polling; a buck converter for the 9 V battery.

## The 20 hardest questions (short answers)

1. **How do you know it's a heartbeat?** Evidence, not proof: band, consistent gaps, skin DC, spectral line, matches my felt pulse live; needs ECG.
2. **Above 150 bpm?** Every other beat skipped: reads about half.
3. **Overfitting?** Yes: in-sample development results; need held-out data.
4. **Thresholds for other users?** Tuned on one person; unknown.
5. **Filter delay?** ~0.2 s plus 0.2 s for the beat test; it doesn't change the gaps.
6. **fs changes?** Cutoffs scale; every sample constant in both algorithms breaks.
7. **Gravity vs movement?** Not separated: the correlation removes each window's mean and compares shapes.
8. **Gyro drift?** Bias integrates linearly (4 °/s → 240° per minute); I only use the rotation speed.
9. **FIFO full?** Overflow counter → clear, reset HR and SpO₂.
10. **Sensor fails later?** Silent; the present flag stays true (only a PPG missing at start is retried).
11. **Timer overflow?** Wrap-safe comparisons; the algorithms count samples.
12. **Limiting factor?** Optical SNR at the wrist; lack of ground truth.
13. **Weakest aspect?** No validation; motion robustness; the unexplained ripple.
14. **Why are commercial watches better?** Green LEDs, mechanics, motion cancellation, trained/validated algorithms.
15. **Precision vs accuracy?** Spread vs bias; the clock error is a bias.
16. **Why not an FFT?** Tens of bpm per bin over a few seconds; harmonics.
17. **Why not ML?** No labelled data; explainability.
18. **Is the SpO₂ meaningful?** No: a demonstration, shifted to read 97% at rest.
19. **False readings?** At the old dim LED setting, 120–130 bpm without a pulse on recordings; at 40 mA an object gives nothing, but no skin no-pulse recording yet.
20. **Why did you change both algorithms?** Heart rate: autocorrelation was slow and blinked at every movement, and read 61 vs 108 standing. Steps: peak counting got 22 of 88.

## Major engineering decisions

On-device processing; beats + median for heart rate; stride autocorrelation for steps; the gyroscope against taps; 40 mA LEDs with a wider ADC range; a 10-sample moving average; the most common value each second; hold the last value (watch 10 s, app indefinitely, greyed); 100 Hz; a polling loop (no own tasks); 20-byte notifications; hardware-free algorithm classes (replay testing); no Serial in the firmware, a temporary debug copy instead.

## Known limitations

No reference validation · SpO₂ uncalibrated · steps on one walk · the 4 Hz ripple (false readings at the old LED setting) · rhythmic wrist motion could count as steps · walks under ~5 s not counted · HR > 150 bpm not supported · 100 Hz hard-coded (+0.4% bias) · desk = "contact" · IMU checked only at boot · I2C polling on every pass · no sleep/power data · open BLE · no background reconnection · no on-watch storage.

## Improvements

Validation protocol; a skin no-pulse recording at 40 mA; accelerometer-based PPG motion cancellation (LMS); more walks and activities for steps; interrupt-driven FIFO + light sleep; runtime sensor re-init; BLE bonding; background reconnection; flash logging; a green-LED sensor and enclosure; a single `SAMPLE_RATE_HZ` constant; interpolated dip positions.

## Terminology

**PPG** (photoplethysmography), **AC/DC** (pulsatile/steady parts), **EMA** (exponential moving average), **moving average** (FIR mean of N samples), **IIR/FIR**, **pole/zero**, **cutoff (−3 dB)**, **group delay**, **Nyquist**, **aliasing**, **autocorrelation/Pearson r**, **lag/stride**, **IBI** (inter-beat interval, the gap), **median**, **mode** (most common value), **ratio of ratios**, **FIFO**, **ACK/NACK**, **repeated start**, **GAP/GATT**, **service/characteristic**, **CCCD**, **notification**, **MTU**, **little-endian**, **soft real-time**, **coverage** (the fraction of time a valid value exists).
