# 3. Digital Signal Processing and Filters

Part of the HealthWatch study guide. Status tags are explained in `02_HARDWARE_AND_SENSOR_THEORY.md`.

This is the chapter the professor is most likely to probe. Every coefficient below is the number in the code; every cutoff was computed from it with $f_s = 100$ Hz; every numerical table comes from the firmware's own source running on a real recording (`docs/tools/dump_heartrate.cpp`, `dump_steps.cpp`), in 32-bit `float` as on the ESP32.

---

## 3.1 Inventory: every signal-processing operation in the project

**Important:** there is **no Butterworth biquad, no FFT and no Kalman filter** in the code. The filters are first-order recursive stages (exponential moving averages) plus one short **moving average** (an FIR filter). The step counter uses **no filters at all**: it uses autocorrelation.

| # | Where | Operation | Input → output | Coefficient | Type |
|---|---|---|---|---|---|
| F1 | `HeartRate::update` | baseline | `ir` → `IR_baseline`, subtracted | α = 0.02 | 1st-order IIR low-pass; subtracting it is a **high-pass** (0.32 Hz) |
| F2 | `HeartRate::update` | drift removal 1 | → `signal - drift_filter1` | α = 0.045 | 1st-order IIR high-pass (0.73 Hz) |
| F3 | `HeartRate::update` | drift removal 2 | → `signal - drift_filter2` | α = 0.045 | 1st-order IIR high-pass (0.73 Hz) |
| F4 | `HeartRate::update` | smoothing | → `pulse_signal` | α = 0.18 | 1st-order IIR low-pass (3.2 Hz) |
| F5 | `HeartRate::update` | rolling average | last 10 `pulse_signal` → `averaged_pulse_signal` | N = 10 | **FIR moving average** |
| E1 | `HeartRate::update` | pulse size | averaged² → `pulse_signal_energy`, √ → `amplitude` | α = 0.01 | running mean square (RMS), nonlinear |
| B1 | `HeartRate::find_beat` | beat test | 41-sample window → beat yes/no | ±20 samples, 0.8 × RMS | nonlinear (local minimum + threshold) |
| M1 | `HeartRate::median_gap` | median of the last 5 gaps | gaps → `bpm` | 5 | nonlinear (order statistic) |
| J1 | `HeartRate::find_beat` | 10 bpm rule | gap → stored / ignored | 10 bpm, 3 gaps | nonlinear (gate) |
| S1–S5, E2 | `SpO2::filter` | F1–F5 and E1, once per colour | red, IR → `red_pulse_energy`, `IR_pulse_energy` | same | same |
| S6 | `SpO2::update` | display smoothing | `new_percent` → `percent`, per estimate (4 per second) | 0.9 / 0.1 | EMA per estimate |
| C1 | `Steps::correlation` | normalised autocorrelation, 3 axes | 300 samples vs the same shifted by 80–220 | | nonlinear (normalised) |
| R1 | `Steps::update` | average rotation of the second | $\sqrt{g_x^2+g_y^2+g_z^2}$ averaged over 100 samples | | mean of a magnitude |
| M2 | sketch `most_common_reading` | mode of a second's readings | per-sample bpm / SpO₂ → one value per second | | nonlinear (mode) |

---

## 3.2 Supporting theory (what you must be able to say)

### 3.2.1 Continuous vs discrete time, sampling **[Theory]**

A physical signal $x(t)$ exists at every instant. The sensors sample it every $T_s$ seconds: $x[n] = x(nT_s)$. Here $T_s = 10$ ms, so $f_s = 1/T_s = 100$ Hz for both sensors. **Do not confuse:**

| Rate | Value | Where it is set |
|---|---|---|
| MPU6050 internal sampling (gyro, DLPF on) | 1 kHz | chip, DLPF_CFG = 3 |
| MPU6050 output data rate | 100 Hz | SMPLRT_DIV = 9 |
| Software IMU read rate | 100 Hz | `IMU_PERIOD_US = 10000` in the sketch |
| MAX30102 sample rate | 100 samples/s per colour (an older 60 s recording measured 99.58) | SPO2_CONFIG SR = 001 |
| Software PPG read rate | as fast as samples appear (FIFO drain every loop pass) | `while (ppg.available() && ppg.read())` |
| Heart-rate update | at every beat whose gap is accepted | `find_beat` |
| SpO₂ estimate rate | 4 Hz | `UPDATE_EVERY = 25` |
| Stride search | 1 Hz | `SCAN_EVERY = 100` in `Steps.cpp` |
| BLE notification | 1 Hz (most common values of the second) | `BLE_PERIOD_MS = 1000` |

### 3.2.2 Quantization **[Theory + code]**

An ADC maps a continuous value to an integer. Step size $\Delta$ = full scale / $2^{bits}$. The rounding error is spread uniformly over ±Δ/2, with RMS $\Delta/\sqrt{12}$.

- MPU6050 accelerometer at ±4 g: $\Delta = 8/65536$ g ≈ 0.122 mg, quantization RMS ≈ 0.035 mg. Far below the sensor's own noise.
- MAX30102 at 16384 nA, 18 bits: $\Delta \approx 62.5$ pA, quantization RMS ≈ 0.29 counts. Negligible compared with the measured no-pulse noise after the filters (1.5–2 counts RMS at 40 mA).

**Conclusion:** quantization is not the limiting noise source; motion and optical noise are.

### 3.2.3 Nyquist and aliasing **[Theory]**

The Nyquist–Shannon theorem: a signal can be reconstructed from samples only if it contains no energy at or above $f_s/2$ (the Nyquist frequency, here **50 Hz**). Energy above Nyquist *aliases*: a component at $f$ appears at $|f - k f_s|$.

- **What the project needs:** heart rate 40–150 bpm = **0.67–2.5 Hz**, plus harmonics (the measured spectrum shows the fundamental near 1.4 Hz (85 bpm) and a 2nd harmonic near 2.8 Hz, figure `ppg_spectrum`). Walking at the wrist repeats once per stride (about 0.8 Hz), with step bumps near 1.6 Hz and sharper parts up to roughly 10 Hz. 100 Hz sampling is **20 times** the highest heartbeat frequency, so it is comfortably sufficient; even 25 Hz would satisfy Nyquist for the heart rate.
- **Why 100 Hz anyway:** time resolution. Beat gaps are measured in whole samples, so the resolution is 10 ms. At 85 bpm (70 samples) one sample is 1.2 bpm. At 25 Hz it would be about 5 bpm.
- **Anti-aliasing:** the MPU6050's DLPF (44 Hz) is the anti-alias filter for the IMU. The MAX30102 integrates light over 411 µs per sample, which does little anti-aliasing. Mains flicker (100/120 Hz from lighting) could alias, which ambient light cancellation reduces. *(not measured)*

![Spectrum of a real strapped-wrist PPG recording before and after the HeartRate filters](images/ppg_spectrum.svg)

### 3.2.4 DC, AC, noise and SNR **[Theory + measured]**

- **DC component:** the slowly varying mean (the IR level ~170,000 counts on the strapped wrist at 40 mA).
- **AC component:** the fast part (the heartbeat, about 20–40 counts RMS after the filters).
- **Noise:** anything not wanted. Here mostly motion and contact-pressure drift (0.3–0.7 Hz), not electronic noise.
- **SNR** $= 10 \log_{10}(P_{signal}/P_{noise})$ dB, or $20\log_{10}$ of an amplitude ratio. Example with measured numbers (after the filters and the rolling average, 40 mA): a sitting-wrist pulse of about 38 counts RMS against a no-pulse noise of about 2 gives $20\log_{10}(38/2) \approx 26$ dB; a standing wrist (15–21) about 18–20 dB. At the old 8.8 mA setting the standing pulse (~5) was the same size as the noise (6–9.5): 0 dB or less, which is why the old code reported 61 bpm when the true rate was 108. Before filtering, the drift on the wrist is 3–10 times **larger** than the pulse (−10 to −20 dB). That is why the filters target drift first.

### 3.2.5 Filter vocabulary **[Theory]**

| Term | Meaning | In this project |
|---|---|---|
| Low-pass | keeps slow changes, removes fast ones | F1 (as a baseline), F4, F5 |
| High-pass | removes slow changes (DC, drift) | F1, F2, F3 (built as "input minus its low-pass") |
| Band-pass | high-pass then low-pass | the heart-rate chain F1–F5 |
| Moving average (MA) | mean of the last N samples, an FIR filter | **F5, N = 10** |
| Exponential moving average (EMA) | $y[n] = y[n-1] + \alpha(x[n] - y[n-1])$ | F1–F4, E1, S6 |
| FIR | output depends only on inputs; always stable, can have linear phase | F5 |
| IIR / recursive | output depends on previous outputs too | F1–F4 |
| Frequency response | gain and phase shift vs frequency, $H(e^{j\omega})$ | figures `filters_bode`, `hr_filter_response` |
| Group delay | delay of a narrow band of frequencies, $\tau_g = -d\phi/d\omega$ | computed in 3.4 |
| Stability | bounded input gives bounded output; for IIR, all poles inside the unit circle | all poles at $1-\alpha \in (0,1)$: stable; the FIR is always stable |
| Transient response | how the filter settles after a start or a step | first-sample seeding, contact after 200 samples, SpO₂ `WARMUP`, figure `ema_step_response` |
| Autocorrelation | similarity of a signal with a delayed copy of itself | the step counter (C1) |
| Median, mode | robust statistics: the middle value, the most common value | M1, M2 |

---

## 3.3 The building block: the exponential moving average

Every recursive filter in the code is this line (with different names):

```cpp
y = y + alpha * (x - y);          //e.g. IR_baseline = IR_baseline + 0.02f * ((float)ir - IR_baseline);
```

### 3.3.1 Difference equation

$$y[n] = y[n-1] + \alpha\,(x[n] - y[n-1]) = \alpha\, x[n] + (1-\alpha)\, y[n-1]$$

- $\alpha$ (alpha): the smoothing coefficient, $0 < \alpha < 1$. Small α = slow and smooth.
- State: one `float` (the previous output). Memory: 4 bytes. Cost: 1 subtraction, 1 multiplication, 1 addition per sample (**O(1)**).
- It is called "exponential" because unrolling it gives $y[n] = \alpha \sum_{k=0}^{\infty} (1-\alpha)^k x[n-k]$: past samples are weighted by a geometric (exponential) decay.

### 3.3.2 Transfer function (Z-transform)

Take the Z-transform ($x[n-1] \leftrightarrow z^{-1}X(z)$):

$$Y(z) = \alpha X(z) + (1-\alpha) z^{-1} Y(z) \;\;\Rightarrow\;\; H_{LP}(z) = \frac{Y}{X} = \frac{\alpha}{1 - (1-\alpha) z^{-1}} = \frac{\alpha z}{z - (1-\alpha)}$$

- **Pole** at $z = 1 - \alpha$ (on the positive real axis). **Zero** at $z = 0$.
- **Stability:** $|1-\alpha| < 1 \iff 0 < \alpha < 2$. All coefficients here are between 0.01 and 0.18, so the filters are stable, and because the pole is positive and real the step response is monotonic (no overshoot or ringing).
- **DC gain:** $H(1) = \alpha/\alpha = 1$, so the baseline converges to the true average.

### 3.3.3 The high-pass version: "input minus its low-pass"

$$H_{HP}(z) = 1 - H_{LP}(z) = \frac{(1-\alpha)(1 - z^{-1})}{1 - (1-\alpha) z^{-1}}$$

Same pole, but now a **zero at $z = 1$** (DC). The DC gain is exactly zero: a constant input is removed completely. In the code the subtraction uses the **updated** baseline (`IR_baseline` is updated before `signal = ir - IR_baseline`), and this is exactly the expression above, including the factor $(1-\alpha)$.

![Poles and zeros](images/pole_zero.svg)

### 3.3.4 Time constant, cutoff frequency, group delay

- **Step response:** after a unit step, $y[n] = 1 - (1-\alpha)^{n+1}$. The time constant (63% of the way) is $\tau \approx 1/\alpha$ samples (exactly $-1/\ln(1-\alpha)$).
- **−3 dB cutoff (exact):** $\cos\omega_c = 1 - \dfrac{\alpha^2}{2(1-\alpha)}$, $f_c = \dfrac{\omega_c}{2\pi} f_s$. For small α, $f_c \approx \dfrac{\alpha f_s}{2\pi}$.
- **Group delay at DC (low-pass):** $\tau_g(0) = \dfrac{1-\alpha}{\alpha}$ samples.

**Every coefficient in the project, computed with $f_s = 100$ Hz:**

| α | Used by | Pole $1-\alpha$ | τ (samples / seconds) | Low-pass −3 dB | High-pass −3 dB | Low-pass group delay at DC |
|---|---|---|---|---|---|---|
| 0.01 | `pulse_signal_energy`, SpO₂ `pulse_energy` | 0.990 | 100 / 1 s | 0.160 Hz | (n/a) | 99 |
| 0.02 | `IR_baseline`, SpO₂ `red_baseline`, `IR_baseline` | 0.980 | 50 / 0.5 s | 0.322 Hz | **0.322 Hz** | 49 |
| 0.045 | `drift_filter1`, `drift_filter2` (and the SpO₂ copies) | 0.955 | 22.2 / 0.22 s | 0.733 Hz | **0.733 Hz** | 21.2 |
| 0.18 | `pulse_signal`, `red_pulse_signal`, `IR_pulse_signal` | 0.820 | 5.6 / 0.056 s | **3.17 Hz** | (n/a) | 4.56 (46 ms) |

Note how the approximation $\alpha f_s/2\pi$ gets worse as α grows (0.18: 2.86 Hz approximate vs 3.17 Hz exact).

![Step responses](images/ema_step_response.svg)

![Bode plots of the building block](images/filters_bode.svg)

### 3.3.5 The rolling average (moving average, FIR)

$$y[n] = \frac{1}{N}\sum_{k=0}^{N-1} x[n-k], \qquad H(z) = \frac{1}{N}\sum_{k=0}^{N-1} z^{-k} = \frac{1}{N}\,\frac{1-z^{-N}}{1-z^{-1}}$$

- **N = 10** (`AVERAGE_SAMPLES`), so it averages the last 0.1 s.
- **Zeros** at $z = e^{j2\pi k/N}$, $k = 1..9$: frequencies $k f_s/N$ = **10, 20, 30, 40, 50 Hz** are removed completely. No poles except at the origin: always stable.
- **Gain:** $|H(f)| = \left|\dfrac{\sin(\pi f N/f_s)}{N \sin(\pi f / f_s)}\right|$. Computed: 0.984 at 1 Hz, 0.971 at 1.33 Hz (80 bpm), 0.936 at 2 Hz, **0.759 at 4 Hz**, 0.639 at 5 Hz.
- **Linear phase:** a constant delay of $(N-1)/2 = 4.5$ samples (45 ms) at every frequency.
- **Cost:** a 10-float buffer and a 10-term sum per sample (the code adds all 10 again each time; a running sum would be faster but is less obvious).
- **Why it was added:** a steady ~4 Hz ripple (unknown origin, possibly the LED driver or ambient light) was seen in the live viewer on top of the pulse. Its dips looked like extra beats. N was chosen by trying it live: 25 removed the ripple fully but slowed recovery after movement; 50 cancelled the pulse itself (a zero at 2 Hz = 120 bpm); 5 let the ripple back; 10 was the compromise. At 4 Hz it only weakens the ripple to 0.76, which is why the 10 bpm rule and `MIN_AMPLITUDE = 12` still matter.
- **Edge case to know:** the first 10 samples after a reset are averaged with zeros, a small ramp that is over long before contact is declared (200 samples).

---

## 3.4 The heart-rate chain (`HeartRate::update`)

### 3.4.1 The chain and its transfer function

```cpp
IR_baseline = IR_baseline + 0.02f * ((float)ir - IR_baseline);      //F1 baseline
float signal = (float)ir - IR_baseline;                              //   ... removed (high-pass)
drift_filter1 = drift_filter1 + 0.045f * (signal - drift_filter1);
signal = signal - drift_filter1;                                     //F2 high-pass
drift_filter2 = drift_filter2 + 0.045f * (signal - drift_filter2);
signal = signal - drift_filter2;                                     //F3 high-pass
pulse_signal = pulse_signal + 0.18f * (signal - pulse_signal);       //F4 low-pass
...average of the last 10 pulse_signal values...                     //F5 rolling average
```

$$H_{HR}(z) = \frac{0.98(1-z^{-1})}{1-0.98z^{-1}} \cdot \left[\frac{0.955(1-z^{-1})}{1-0.955z^{-1}}\right]^2 \cdot \frac{0.18}{1-0.82z^{-1}} \cdot \frac{1}{10}\sum_{k=0}^{9} z^{-k}$$

- **The IIR part is order 4:** poles at 0.98, 0.955 (double) and 0.82; a **triple zero at z = 1** (strong DC and drift rejection: the low-frequency slope is 60 dB/decade). The FIR part adds zeros at 10, 20, ... 50 Hz.
- **Computed response of the whole chain:** peak gain **0.66 at 1.74 Hz** (104 bpm); −3 dB band (relative to the peak) **0.81–3.71 Hz** (49–223 bpm).

| f (Hz) | 0.1 | 0.3 | 0.5 | 0.7 | 1.0 | 1.33 | 1.5 | 2.0 | 2.5 | 3.0 | 4.0 | 5 | 10 | 25 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| without F5 | 0.005 | 0.092 | 0.25 | 0.40 | 0.56 | 0.65 | 0.67 | 0.70 | 0.68 | 0.64 | 0.57 | 0.50 | 0.29 | 0.13 |
| **with F5 (current)** | 0.005 | 0.092 | 0.25 | 0.40 | 0.55 | 0.63 | 0.65 | 0.65 | 0.61 | 0.55 | **0.43** | 0.32 | **0.00** | 0.02 |

- **What it achieves:** drift (0.3–0.7 Hz) is attenuated to 0.09–0.40 while an 80 bpm pulse passes at 0.63. The rolling average costs the heartbeat only a few percent but takes the 4 Hz ripple from 0.57 to 0.43 relative gain, i.e. compared with the pulse the ripple is weakened by about 25%.
- **Known weakness:** 40 bpm (0.67 Hz) passes at only about 0.38. Slow heart rates are weakened along with the drift.
- **Group delay:** about 24 samples at 1 Hz and 17 at 1.33 Hz from the IIR part, plus 4.5 from the average. This **does not bias the heart rate**, because every beat is delayed by the same amount and the rate is computed from the *gap* between two beats. It only delays when a beat is detected, by about 0.2 s (plus the 0.2 s the beat test waits to see both sides of the dip).
- **Why these coefficients:** the 0.5 s baseline (α = 0.02) was the first stage. On the strapped wrist, 0.5–0.7 Hz drift was 3–10 times stronger than the pulse, so two further ~0.7 Hz high-pass stages were added (documented in `archive/docs-full/PPG_TEST.md`). α = 0.18 (~3.2 Hz) rounds off noise above the heartbeat band. The rolling average was added later against the ripple (3.3.5).

![HeartRate chain frequency response](images/hr_filter_response.svg)

![The filter stages on a real wrist recording](images/hr_stages.svg)

### 3.4.2 Ten consecutive samples after a reset (real strapped-wrist recording at 40 mA)

The first sample seeds the baseline (`if (sample_number == 0) { IR_baseline = ir; }`), so the chain starts at the right level instead of ramping up from 0, which would look like a 170,000-count fake pulse. Columns: `x0` after F1, `x1` after F2, `x2` after F3, `smooth` after F4, `averaged` after F5.

| n | ir | IR_baseline | x0 | x1 | x2 | smooth | averaged | amplitude |
|---|---|---|---|---|---|---|---|---|
| 0 | 170182 | 170182.000 | 0.000 | 0.000 | 0.000 | 0.000 | 0.000 | 0.000 |
| 1 | 170158 | 170181.516 | −23.516 | −22.457 | −21.447 | −3.860 | −0.386 | 0.039 |
| 2 | 170143 | 170180.750 | −37.750 | −35.041 | −32.499 | −9.015 | −1.288 | 0.134 |
| 3 | 170137 | 170179.875 | −42.875 | −38.358 | −34.205 | −13.549 | −2.643 | 0.296 |
| 4 | 170094 | 170178.156 | −84.156 | −76.056 | −68.666 | −23.471 | −4.990 | 0.579 |
| 5 | 170134 | 170177.266 | −43.266 | −33.583 | −25.015 | −23.748 | −7.364 | 0.935 |
| 6 | 170106 | 170175.844 | −69.844 | −57.454 | −46.686 | −27.877 | −10.152 | 1.377 |
| 7 | 170092 | 170174.172 | −82.172 | −66.641 | −53.359 | −32.464 | −13.399 | 1.916 |
| 8 | 170055 | 170171.781 | −116.781 | −96.695 | −79.659 | −40.959 | −17.494 | 2.588 |
| 9 | 170041 | 170169.172 | −128.172 | −103.221 | −82.307 | −48.402 | −22.335 | 3.409 |

**Row 1 by hand:**

- $IR\_baseline = 170182 + 0.02(170158 - 170182) = 170182 - 0.48 = 170181.52$
- $x0 = 170158 - 170181.52 = -23.52$
- $drift\_filter1 = 0 + 0.045(-23.52) = -1.058$, so $x1 = -23.52 + 1.058 = -22.46$
- $drift\_filter2 = 0.045 \times -22.46 = -1.011$, so $x2 = -21.45$
- $smooth = 0 + 0.18(-21.45 - 0) = -3.86$
- $averaged = (-3.86 + 9 \times 0)/10 = -0.386$ (the other nine slots are still zero)
- $energy = 0 + 0.01(0.386^2) = 0.00149$, $amplitude = \sqrt{0.00149} = 0.039$

**Transient:** `amplitude` starts at 0 and needs about 1 s (α = 0.01) to reach its true value. That is one reason contact is only declared after 200 samples.

### 3.4.3 Ten consecutive samples in steady state (same recording, samples 1500–1509, t = 15 s)

| n | ir | IR_baseline | x0 | x1 | x2 | smooth | averaged | amplitude | bpm |
|---|---|---|---|---|---|---|---|---|---|
| 1500 | 169769 | 169999.312 | −230.312 | −54.296 | 32.251 | −9.681 | −36.292 | 38.22 | 84.51 |
| 1501 | 169734 | 169994.000 | −260.000 | −80.204 | 6.057 | −6.848 | −31.602 | 38.16 | 84.51 |
| 1502 | 169743 | 169988.984 | −245.984 | −63.210 | 22.014 | −1.653 | −26.604 | 38.06 | 84.51 |
| 1503 | 169790 | 169985.000 | −195.000 | −11.676 | 70.239 | 11.288 | −20.915 | 37.93 | 84.51 |
| 1504 | 169828 | 169981.859 | −153.859 | 28.139 | 105.101 | 28.174 | −14.140 | 37.77 | 84.51 |
| 1505 | 169821 | 169978.641 | −157.641 | 23.262 | 95.714 | 40.331 | −6.232 | 37.58 | 84.51 |
| 1506 | 169844 | 169975.953 | −131.953 | 46.746 | 113.835 | 53.562 | 2.960 | 37.40 | 84.51 |
| 1507 | 169842 | 169973.281 | −131.281 | 45.284 | 107.316 | 63.238 | 12.804 | 37.23 | 84.51 |
| 1508 | 169832 | 169970.453 | −138.453 | 36.397 | 94.000 | 68.775 | 22.830 | 37.11 | 84.51 |
| 1509 | 169844 | 169967.922 | −123.922 | 48.637 | 101.458 | 74.658 | 32.184 | 37.07 | 84.51 |

**What it shows:** the baseline is falling (a slow pressure change), so after F1 the signal still carries −120 to −260 counts of drift. The two drift stages remove most of it. The averaged signal is climbing out of a dip (a beat a little earlier) at about 5–10 counts per sample. The amplitude is about 38 counts RMS, far above `MIN_AMPLITUDE` = 12, and a beat must be at least 0.8 × 38 ≈ 30.6 counts deep.

### 3.4.4 From the filtered signal to beats and a rate

- **Pulse size (E1):** `pulse_signal_energy = pulse_signal_energy + 0.01f * (averaged² - pulse_signal_energy)`, a running mean square with a 1 s time constant; $amplitude = \sqrt{energy}$ is the **RMS**. For a sine of peak $A$, RMS = $A/\sqrt 2$, so a 0.8 × RMS threshold is about 0.57 of the peak: real beats pass, small wiggles do not.
- **Beat test (B1):** the last 41 averaged samples are kept in `beat_window`. The middle one (taken 21 samples ago) is a beat if it is the lowest of the window, `-middle_value >= 0.8 * amplitude`, and at least 40 samples after the last beat. It looks for **dips** because more blood absorbs more light, so the IR reading falls with each beat.
- **Why a movement does not produce beats:** a spike makes the energy (and the amplitude) jump for about a second, so ordinary dips stop being 0.8 × RMS deep.
- **Gaps and the median (M1):** a gap of 40–150 samples is kept (or ignored by the 10 bpm rule, J1). With 3–5 stored gaps, $bpm = 6000 / \text{median}$. The median is a **nonlinear** filter: it ignores up to two wrong gaps out of five completely, where an average would move.
- There is **no smoothing of the rate** any more: the median of 5 gaps is already steady, and the phone gets the most common value of each second (M2).

![Finding beats and gaps](images/hr_beats.svg)

---

## 3.5 The step counter: autocorrelation instead of filters (`Steps`)

### 3.5.1 Why no filters

The earlier counter band-passed the acceleration magnitude and counted peaks over an adaptive threshold. At the wrist each step makes two or three uneven bumps, so the filtered peaks came irregularly and only 22 of 88 real steps were counted. The current method compares the shape of the movement with itself, which needs no filtering: the window's average (gravity and the sensor offset) is removed inside the correlation, and noise simply lowers the score.

### 3.5.2 The correlation (C1)

For each lag $L$ from 80 to 220 samples, on the newest window $x$ (300 samples) and the window $L$ samples earlier $y$, for each axis $a \in \{x,y,z\}$:

$$r(L) = \frac{\sum_a \sum_{i} (x_{a,i} - \bar x_a)(y_{a,i} - \bar y_a)}{\sqrt{\sum_a\sum_i (x_{a,i} - \bar x_a)^2 \cdot \sum_a\sum_i (y_{a,i} - \bar y_a)^2}}$$

- It is the **Pearson correlation** with the three axes added together before dividing. So $-1 \le r \le 1$, it does not depend on how hard the arm swings, and an axis that moves more counts more.
- **Why three axes and not the magnitude:** the magnitude $\sqrt{a_x^2+a_y^2+a_z^2}$ loses the direction of the swing; forward and backward halves of the arm swing can have similar magnitudes, which makes a single step look like the period.
- **Cost:** 141 lags × 3 axes × 2 passes × 300 samples ≈ 254,000 simple loop iterations, once per second.
- **Ambiguity:** a stride of $L$ samples also repeats at $2L$, and a single step partly repeats at $L/2$. The search picks the best lag from 80, then checks $2L$: if $r(2L) \ge r(L) - 0.1$, the stride is $2L$ (this fixed the double counting: 93 → 86 of 88).

### 3.5.3 Real example (`dump_steps` on the recorded walk)

At t = 20.0 s the best lag was **128** samples (1.28 s) with $r = 0.38$, the average rotation 37.9 °/s, and the previous stride agreed. So walking; this second adds $200/128 = 1.56$ steps; cadence $= 12000/128 = 93.8$ steps/min. While tapping on a table the correlation can be as high (0.35), but the rotation is 10–17 °/s, below 25.

![Stride search: a walking second and a tap second](images/steps_stride.svg)

---

## 3.6 The SpO₂ filters (`SpO2::filter`)

Each colour goes through **identical copies** of F1–F5 plus a power estimator (α = 0.01). Because the red and IR chains have the same transfer function, the filter gain $|H(f)|$ multiplies both AC values equally and **cancels in the ratio**:

$$R = \frac{\sqrt{P_{red}}/DC_{red}}{\sqrt{P_{IR}}/DC_{IR}}, \qquad \sqrt{P} \approx |H|\cdot AC_{true} \;\Rightarrow\; |H| \text{ cancels}$$

(Strictly this is exact only for a single frequency. For a broadband pulse the ratio is weighted by $|H|^2$ across the spectrum, the same for both colours.)

- The function takes the filter variables **by reference** (`float& baseline`, ...) so one function serves both colours.
- **Every 25 samples** (after a 400-sample warm-up, and only while `heart.valid`): compute $R$, reject it outside 0.2–1.4, $new\_percent = \min(107 - 25R, 100)$.
- **Smoothing S6:** `percent = 0.9f * percent + 0.1f * new_percent` per estimate. With 4 estimates per second, $0.9^4 = 0.656$, close to the old $0.7$ once a second: the same smoothing per second.
- **Worked example:** $R = 0.396$ gives $107 - 9.9 = 97.1\%$; $R = 0.43$ gives 96.25%; $R = 0.31$ gives 99.25%.

![SpO2 formula and measured ratios](images/spo2_formula.svg)

![SpO2 on a recording](images/spo2_timeline.svg)

---

## 3.7 "What if" questions on the filters

### 3.7.1 If a coefficient is increased or decreased

| Coefficient | Increase | Decrease |
|---|---|---|
| baseline 0.02 | The cutoff moves toward the heartbeat band and the pulse is attenuated | More drift passes |
| drift 0.045 | The cutoff rises from 0.73 Hz: slow heart rates (40–60 bpm) are lost | Drift returns; documented result: wrong or no readings on the strapped wrist |
| smoothing 0.18 | Less smoothing, more noise, more small dips | Over-smoothing: dips get rounder and later, but the gap is unchanged |
| average N = 10 | 25: ripple gone, slower recovery after movement; 50: the pulse at 120 bpm is cancelled (zero at 2 Hz) | 5: the 4 Hz ripple comes back and makes extra dips |
| energy 0.01 | Amplitude follows beat-to-beat, so the 0.8 × RMS level jumps | After a movement the amplitude stays high longer, so beats are missed longer |
| `BEAT_LEVEL` 0.8 | Weak beats missed | Ripple and noise dips counted |
| `BEAT_HALF_WIDTH` 20 | At high rates two beats fall in one window, one is lost (above ~150 bpm) | Small dips near a beat count as beats |
| `MIN_CORRELATION` 0.15 (steps) | Uneven walking missed | Random arm motion counted |

### 3.7.2 If the sampling frequency changes but the coefficients do not

All these filters are defined **per sample**, so every cutoff scales with $f_s$: $f_c \approx \alpha f_s / 2\pi$, and the moving average's zeros sit at multiples of $f_s/N$.

- **Halve to 50 Hz:** the drift high-pass moves to 0.37 Hz (drift passes), the low-pass to 1.6 Hz, and the rolling average's first zero to 5 Hz.
- **Worse, the constants in samples change meaning:** `MIN_GAP = 40` would mean 0.8 s (75 bpm maximum), the ±20-sample window ±0.4 s, `HOLD_SAMPLES` 20 s, and `6000.0f / gap` would have to become `3000.0f / gap`. In `Steps`, `WINDOW`, the lag range and `200 / lag` all assume 100 Hz. **The heart-rate and step code are hard-wired to 100 Hz.**
- **A small mismatch matters too:** an older recording measured **99.58 Hz** from the read times, so the true gap is $G/99.58$ s and the reported bpm about **0.4% high** (≈ 0.35 bpm at 85 bpm). Negligible here, but a real systematic error.

---

## 3.8 Alternatives and why they were (or were not) needed

| Alternative | What it would give | Cost / why not used |
|---|---|---|
| FIR band-pass (e.g. 101 taps) | Linear phase, sharp edges | 101 multiplies per sample and a 101-sample buffer per channel; phase linearity does not matter, because every beat is delayed equally |
| Butterworth biquad (2nd-order IIR) | Sharper roll-off with 2 states | Coefficients must be designed (bilinear transform); the cascade already gives 60 dB/decade at the low end |
| Notch at 4 Hz | Removes the ripple exactly | Its frequency is not known to be fixed; a heart rate of 240 bpm is impossible anyway, but harmonics of fast rates sit near 4 Hz |
| Autocorrelation for heart rate (used before) | Robust period from the whole waveform | Needed several agreeing seconds, valid only about 40% of the time on the wrist, lost the reading at every movement; replaced by beats + median |
| FFT peak picking | Frequency-domain heart rate | Resolution $f_s/N$: 8 s gives 0.125 Hz = 7.5 bpm unless interpolated; harmonics and drift confuse it; more RAM |
| Peak counting for steps (used before) | Simple | 22 of 88 steps at the wrist; taps counted. Replaced by stride autocorrelation |
| Adaptive noise cancellation using the accelerometer (LMS) | Removes motion artifacts from the PPG | Needs synchronised IMU and PPG, more computation and validation |
| Kalman / complementary filter for orientation | Gravity direction | Not needed: the stride search works on all three axes without it |

**Defensible summary:** "The heart-rate chain is four first-order IIR stages and a 10-sample moving average: cheap, stable, and easy to reason about in samples. I don't need sharp cutoffs, because the rate comes from the gaps between beats, which a filter delay does not change; what I need is drift removed, which the triple zero at DC does, and the ripple weakened, which the moving average does. For steps I use no filters: autocorrelation of three seconds of movement finds the stride directly."
