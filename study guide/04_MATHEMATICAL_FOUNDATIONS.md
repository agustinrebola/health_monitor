# 4. Mathematical Foundations

Part of the HealthWatch study guide. Every equation below is tagged:

- **[CODE]**: implemented in the project, with the exact file and line.
- **[SUPPORT]**: background knowledge needed to explain or defend the code. It is **not** in the code; do not claim it is.

Notation: $f_s = 100$ Hz (sample rate), $T_s = 1/f_s = 10$ ms, $n$ = sample index, $\alpha$ = filter coefficient.

---

## 4.1 Sensor data conversion

### E1. Two bytes to a signed 16-bit value **[CODE]** `IMU.cpp` line 65

$$raw = \text{int16}\left(H \cdot 2^8 + L\right) = \begin{cases} H\cdot 256 + L & \text{if } < 32768 \\ H\cdot 256 + L - 65536 & \text{otherwise} \end{cases}$$

- **Variables:** $H$ = high byte, $L$ = low byte (0–255 each), $raw$ in counts (−32768…32767).
- **Meaning:** reassembles the sensor's two's-complement output. `<< 8` is multiplication by 256 and `|` is addition when the bits do not overlap.
- **Example:** H = 0xE0 (224), L = 0x00 gives 224·256 = 57344, then 57344 − 65536 = **−8192**.
- **Limitation:** none, beyond saturation at ±32767.

### E2. Counts to acceleration **[CODE]** `IMU.cpp` lines 69–71

$$a = \frac{raw}{S_a}, \qquad S_a = \frac{2^{15}}{FS_a} = \frac{32768}{4\ \text{g}} = 8192\ \text{LSB/g}$$

- **Units:** g (1 g ≈ 9.81 m/s²).
- **Example:** raw = 4096 gives 0.5 g = 4.9 m/s².
- **Assumptions:** the nominal sensitivity; real parts have about ±3% sensitivity tolerance and a zero-g offset (datasheet). No calibration is applied.

### E3. Counts to angular velocity **[CODE]** `IMU.cpp` lines 72–74

$$\omega = \frac{raw}{S_g}, \qquad S_g = \frac{32768}{500\ \text{°/s}} = 65.5\ \text{LSB/(°/s)}$$

- **Example:** raw = 655 gives 10.0 °/s. **Measured:** a still board shows roughly −4 to +3 °/s (uncorrected bias).

### E4. Three bytes to an 18-bit PPG sample **[CODE]** `MAX30102.cpp` lines 109–110

$$v = \left(b_0 \cdot 2^{16} + b_1 \cdot 2^8 + b_2\right) \bmod 2^{18}$$

- `& 0x3FFFF` is "mod 2¹⁸" (keep the 18 low bits).
- **Example:** 0x01, 0xED, 0x99 gives 65536 + 237·256 + 153 = **126,361** counts.
- **Physical meaning (supporting):** at ADC_RGE = 16384 nA, 1 count ≈ 62.5 pA of photodiode current, so 126,361 counts ≈ 7.9 µA.

### E5. Number of unread FIFO samples **[CODE]** `MAX30102.cpp` line 87

$$N = (w - r) \bmod 32$$

- $w$ = write pointer, $r$ = read pointer (0–31). `& 0x1F` is mod 32 for the (wrapped) difference.
- **Example:** w = 3, r = 30: $-27 \bmod 32 = 5$.
- **Limitation:** $N = 32$ (full) and $N = 0$ (empty) both give 0. The overflow counter (register 0x05) resolves this.

### E6. MPU6050 output data rate **[CODE, configuration]** `IMU.cpp` line 31

$$f_{out} = \frac{f_{internal}}{1 + \text{SMPLRT\_DIV}} = \frac{1000}{1 + 9} = 100\ \text{Hz}$$

---

## 4.2 Sampling and timing

### E7. Period and frequency **[CODE]** sketch lines 10–12

$$f = \frac{1}{T} \qquad \text{IMU: } T = 10000\ \mu s \Rightarrow f = 100\ \text{Hz}; \quad \text{BLE: } 1000\ \text{ms} \Rightarrow 1\ \text{Hz}; \quad \text{SpO}_2\text{: } 25 \text{ samples} \Rightarrow 4\ \text{Hz}$$

### E8. Wrap-safe deadline comparison **[CODE]** sketch lines 102, 106, 137, 173

$$\text{due} \iff \text{int32}\big((now - deadline) \bmod 2^{32}\big) \ge 0$$

- **Why:** `micros()` is a 32-bit unsigned counter that wraps every $2^{32}\ \mu s = 4294.97\ \text{s} = 71.6$ minutes; `millis()` wraps every $2^{32}$ ms ≈ 49.7 days.
- **Derivation:** unsigned subtraction is exact modulo $2^{32}$. Reinterpreting it as signed maps differences in $[-2^{31}, 2^{31})$ correctly, so the comparison works as long as the deadline is within ±35.8 minutes (for µs) of now.
- **Example:** deadline = 4,294,967,290, now = 5. Unsigned $5 - 4{,}294{,}967{,}290 = 11$ (mod $2^{32}$), signed +11, so the deadline passed 11 µs ago. The naive `now >= deadline` would say "not yet" for 71 minutes.

### E9. Nyquist condition **[SUPPORT]**

$$f_{max} < \frac{f_s}{2} = 50\ \text{Hz}$$

Heart rate 0.67–2.5 Hz (plus harmonics up to ~5–8 Hz) and the arm swing (strides near 0.8 Hz, steps near 1.6 Hz) are far below 50 Hz.

### E10. Clock-rate error on bpm **[SUPPORT, measured input]**

If the true sample rate is $f_{true}$ but the code assumes 100 Hz:

$$bpm_{true} = \frac{60 f_{true}}{G} = bpm_{reported} \cdot \frac{f_{true}}{100}$$

**Measured** on an older recording: $f_{true} \approx 99.58$ Hz (mean interval 10.042 ms over 5,977 samples), so reported bpm is about 0.42% high: 85.71 reported is 85.35 true.

---

## 4.3 Filters

### E11. First-order IIR low-pass (EMA) **[CODE]** every `x = x + alpha * (input - x)` line

$$y[n] = y[n-1] + \alpha\,(x[n] - y[n-1]), \qquad H(z) = \frac{\alpha}{1 - (1-\alpha)z^{-1}}$$

- **Variables:** $x$ input, $y$ output (same units), $\alpha \in (0, 1)$ dimensionless.
- **Derivation:** Z-transform of the difference equation (03, §3.3.2).
- **Pole** $z_p = 1 - \alpha$; stable if $|z_p| < 1$.
- **Time constant** $\tau \approx 1/\alpha$ samples; **−3 dB** $f_c$ from $\cos(2\pi f_c/f_s) = 1 - \frac{\alpha^2}{2(1-\alpha)}$; for small α, $f_c \approx \alpha f_s/2\pi$.
- **Example (α = 0.02):** τ = 50 samples = 0.5 s, $f_c$ = 0.322 Hz.
- **Assumption:** constant $f_s$.

### E12. High-pass "input minus its low-pass" **[CODE]** `HeartRate.cpp` 201–208, `SpO2.cpp` 73–80

$$H_{HP}(z) = 1 - H_{LP}(z) = \frac{(1-\alpha)(1-z^{-1})}{1-(1-\alpha)z^{-1}}$$

A zero at z = 1 means a DC gain of exactly 0. **Example:** α = 0.045 gives $f_c$ = 0.733 Hz.

### E13. Frequency response **[SUPPORT]**

$$H(e^{j\omega}),\quad \omega = 2\pi f/f_s; \qquad |H| \text{ (gain)},\ \angle H \text{ (phase)},\ \tau_g = -\frac{d\angle H}{d\omega} \text{ (group delay)}$$

For the EMA low-pass, $\tau_g(0) = (1-\alpha)/\alpha$ samples (α = 0.18: 4.56 samples = 46 ms).

### E14. Cascades and the moving average **[CODE]**

$$H_{MA}(z) = \frac{1}{10}\sum_{k=0}^{9} z^{-k}, \qquad H_{HR} = H_{HP}(0.02)\,H_{HP}(0.045)^2\,H_{LP}(0.18)\,H_{MA}$$

- The moving average (`HeartRate.cpp` 213–223) has zeros at 10, 20, ... 50 Hz and a gain $\left|\frac{\sin(10\pi f/f_s)}{10\sin(\pi f/f_s)}\right|$: 0.971 at 1.33 Hz, 0.759 at 4 Hz.
- Computed for the whole chain: peak 0.66 at 1.74 Hz, −3 dB at 0.81–3.71 Hz.

### E15. Mean square and RMS **[CODE]** `HeartRate.cpp` 232–233, `SpO2.cpp` 94

$$P[n] = P[n-1] + 0.01\,(m[n]^2 - P[n-1]), \qquad A = \sqrt{P}$$

**Meaning:** $m$ is the averaged pulse signal; $A$ is the RMS pulse size over about 1 s, in counts. For a sine of peak $V$, the RMS is $V/\sqrt2$. **Gate:** $A \ge 12$ counts (no-pulse noise measured up to 5.8 at 40 mA).

### E16. Quantization noise **[SUPPORT]**

$$\sigma_q = \frac{\Delta}{\sqrt{12}}$$

Accelerometer Δ = 0.122 mg gives 0.035 mg; PPG Δ = 1 count gives 0.29 counts. Both are negligible.

---

## 4.4 Step counting

### E17. Pearson correlation over three axes **[CODE]** `Steps::correlation`, lines 54–106

$$r(L) = \frac{\sum_{a}\sum_{i=0}^{W-1} (x_{a,i} - \bar x_a)(y_{a,i} - \bar y_a)}{\sqrt{\sum_a\sum_i (x_{a,i} - \bar x_a)^2 \cdot \sum_a\sum_i (y_{a,i} - \bar y_a)^2}}, \quad x_{a,i} = a[n-i],\ y_{a,i} = a[n-i-L],\ W = 300$$

- **Meaning:** how similar the last 3 s of arm movement are to the 3 s that started $L$ samples earlier; −1 ≤ r ≤ 1, independent of scale and of the constant part (gravity, sensor offset), which subtracting each window's mean removes.
- **Derivation:** covariance / (σ_x σ_y), with the three axes added before dividing.
- **Real examples (recorded walk):** t = 20 s, r(128) = 0.38; t = 6 s (standing), best r = −0.06.
- **Cost:** 141 lags × 3 axes × 600 ≈ 254,000 iterations per search, once a second.

### E18. Best stride and the double check **[CODE]** lines 146–164

$$L^* = \arg\max_{80 \le L \le 220} r(L); \qquad \text{if } 2L^* \le 220 \text{ and } r(2L^*) \ge r(L^*) - 0.1: \ L^* \leftarrow 2L^*$$

**Why:** a single step partly repeats the movement too; when twice the lag scores almost as well, the found lag was one step.

### E19. Walking decision **[CODE]** lines 167–175

$$\text{walking} = \big(r(L^*) \ge 0.15\big) \wedge \big(\bar\omega \ge 25\ °/s\big) \wedge \big(L_{prev} \ne 0\big) \wedge \big(|L^* - L_{prev}| \le 0.15\,L_{prev}\big)$$

$$\bar\omega = \frac{1}{100}\sum_{n \in \text{second}} \sqrt{g_x^2 + g_y^2 + g_z^2}$$

**Example:** t = 20 s: 0.38 ≥ 0.15, 37.9 ≥ 25, previous stride agrees: walking. Taps: rotation 10–17 °/s: not walking.

### E20. Steps per second, held steps and the credit **[CODE]** lines 178–202

$$credit \leftarrow credit + \frac{200}{L^*} + held, \qquad \text{while } credit \ge 1: \ count \leftarrow count + 1,\ credit \leftarrow credit - 1$$

- $200/L^*$: one second is 100 samples, a stride is $L^*$ samples and holds 2 steps, so $2 \times 100/L^*$ steps per second.
- A not-walking second with $\bar\omega \ge 25$ adds $200/L^*$ to `held_steps` (at most 3 seconds); a walking second adds them to the count, otherwise they are dropped.
- **Example:** $L^* = 128$: 1.5625 steps per second; after 4 seconds: credit 6.25, count +6, credit 0.25 kept.

### E21. Cadence **[CODE]** line 194

$$c = \frac{2 \times 60 \times 100}{L^*} = \frac{12000}{L^*}\ [\text{steps/min}]$$

**Examples:** $L^*$ = 128 gives 93.8 spm; 80 gives 150 (the fastest); 220 gives 54.5 (the slowest).

### E22. Step-count error **[SUPPORT]**

$$\%err = 100\,\frac{\hat N - N}{N}$$

**Measured:** (86 − 88)/88 = −2.3% on the recorded walk.

---

## 4.5 Heart rate

### E23. The beat test **[CODE]** `HeartRate::find_beat`, lines 77–144

$$\text{beat at } m = n - 21 \iff m_{value} = \min_{|k| \le 20} s[m+k] \;\wedge\; -s[m] \ge 0.8\,A \;\wedge\; m - m_{last} \ge 40$$

- $s$ is the averaged pulse signal, $A$ the RMS amplitude (E15).
- **Example:** at sample 1500, $A$ = 38.2, so a beat must be at least 30.6 counts below zero.

### E24. Gap to heart rate **[CODE]** lines 114, 288

$$IBI = \frac{G}{f_s}\ [\text{s}], \qquad HR = \frac{60}{IBI} = \frac{60 f_s}{G} = \frac{6000}{G}\ [\text{bpm}]$$

- **Examples:** G = 70 gives 85.71 bpm; G = 71 gives 84.51; G = 64 gives 93.75; G = 140 gives 42.86 (a missed beat).
- **Accepted range:** G = 40…150 gives 150…40 bpm.

### E25. Quantization of the rate **[SUPPORT]**

$$\Delta HR \approx \frac{6000}{G} - \frac{6000}{G+1} = \frac{6000}{G(G+1)}$$

At G = 70: 1.21 bpm per sample; at G = 40: 3.66; at G = 150: 0.26. This is why 84.5 and 85.7 alternate on the recording and nothing in between appears.

### E26. Median **[CODE]** `median_gap`, lines 160–177

$$\text{median}(G_1..G_k) = G_{(\lfloor k/2 \rfloor + 1)} \text{ of the sorted gaps}$$

- **Example:** 70, 72, 64, 70, 140 sorted: 64, 70, **70**, 72, 140, median 70 (85.7 bpm). The mean, 83.2 samples (72.1 bpm), is pulled by the 140.
- **Breakdown point:** with 5 values, up to 2 can be arbitrarily wrong without moving the median outside the range of the good ones.

### E27. The 10 bpm rule **[CODE]** lines 117–140

$$\text{ignore } G \iff valid \wedge \left|\frac{6000}{G} - bpm\right| > 10$$

Three ignored gaps in a row, each within 10 bpm of the previous one, replace the stored gaps. **Example:** shown 85.7; G = 57 gives 105.3, 19.6 away: ignored.

### E28. Agreement before the first value **[CODE]** lines 270–284

$$\text{if } \neg valid \wedge k \ge 3: \quad \forall i:\ \left|\frac{6000}{G_i} - \frac{6000}{\text{median}}\right| \le 10, \text{ else keep only the newest gap}$$

**Example:** gaps 84, 64, 70: median 70 (85.7); 6000/84 = 71.4 and 6000/64 = 93.8 differ by more than 10: keep 70 only. Later 70, 70, 63 (85.7, 85.7, 95.2) agree: first value 85.7.

### E29. Contact and hold **[CODE]** lines 236, 246

$$contact = (n \ge 200) \wedge (IR\_baseline > 5000), \qquad \text{forget the beats if } samples\_since\_gap > 1000$$

### E30. Ring-buffer indices **[CODE]** lines 215, 227, 149

$$p_{next} = (p + 1) \bmod N, \quad N = 10 \text{ (average)}, 41 \text{ (beat window)}, 5 \text{ (gaps)}; \qquad m = (p - 1 - 20) \bmod 41$$

### E30b. Most common value of a second **[CODE]** sketch `most_common_reading`

$$\hat v = \arg\max_v\, count(v), \qquad count(v) = \#\{\text{samples in the second with } \lfloor bpm + 0.5 \rfloor = v\}$$

The **mode**; on a tie the lower value wins (strict `>`).

---

## 4.6 Blood oxygen

### E31. Ratio of ratios **[CODE]** `SpO2.cpp` line 178

$$R = \frac{AC_{red}/DC_{red}}{AC_{IR}/DC_{IR}} = \frac{\sqrt{P_{red}}/dc_{red}}{\sqrt{P_{IR}}/dc_{IR}}$$

**Measured live:** middle value 0.396 (0.37–0.43) on a resting wrist at 40 mA.

### E32. The shifted calibration line **[CODE]** lines 181–192

$$SpO_2 = \min(107 - 25R,\ 100)\ [\%], \qquad R \in [0.2, 1.4]$$

- **Example:** R = 0.396 gives 97.1%; R = 0.2 would give 102, capped at 100.
- **Assumption:** the textbook line $110 - 25R$ (Maxim application notes) shifted by −3 so the resting wrist reads 97%. **Not calibrated** against a reference. **[Implemented, not validated]**

### E33. Beer–Lambert law **[SUPPORT]**

$$I = I_0\, e^{-\varepsilon(\lambda)\, c\, d}$$

The pulsatile change in path length $\Delta d$ makes $\ln(I_{max}/I_{min}) \approx \varepsilon c \Delta d \approx AC/DC$, which is why AC/DC (not AC alone) is the physically meaningful quantity.

### E34. SpO₂ smoothing **[CODE]** line 196

$$percent \leftarrow 0.9\,percent + 0.1\,SpO_{2,fresh} \quad \text{(4 times per second)}$$

Per second the old value keeps $0.9^4 = 0.656$ of its weight, about the same as $0.7$ once a second.

---

## 4.7 Orientation (supporting only)

### E35. Tilt from gravity **[SUPPORT, not implemented]**

$$\phi_{roll} = \operatorname{atan2}(a_y, a_z), \qquad \theta_{pitch} = \operatorname{atan2}\!\big(-a_x, \sqrt{a_y^2 + a_z^2}\big)$$

Valid only when linear acceleration ≪ 1 g.

### E36. Gyro integration and drift **[SUPPORT, not implemented]**

$$\theta(t) = \theta_0 + \int_0^t \omega\,dt, \qquad \text{bias } b \Rightarrow \text{error } = b\,t$$

**Example:** a 2 °/s bias gives 120° of error after 1 minute. Hence the need for fusion (a complementary filter: $\theta = 0.98(\theta + \omega T_s) + 0.02\,\theta_{acc}$).

---

## 4.8 Communication and data rates

### E37. Little-endian packing **[CODE]** `Bluetooth.cpp` lines 10–15, 109–117; decoded in `BLEProtocol.swift` lines 90–94

$$byte_k = \left\lfloor \frac{v}{2^{8k}} \right\rfloor \bmod 256, \qquad v = \sum_{k=0}^{3} byte_k\, 2^{8k}$$

**Example:** 1234 = 0x04D2 is sent as D2 04 00 00.

### E38. Rounding to an integer **[CODE]** sketch lines 152, 156

$$\text{(uint8\_t)}(x + 0.5) = \lfloor x + 0.5 \rfloor \quad (x \ge 0)$$

85.71 + 0.5 = 86.21, truncated to 86. 84.51 rounds to 85. Valid for 0–255.

### E39. Flag byte **[CODE]** `Bluetooth.cpp` 86–90

$$flags = 1\cdot imu + 2\cdot ppg + 4\cdot hr\_valid + 8\cdot contact + 16\cdot spo2\_valid$$

All on gives 31 = 0b11111.

### E40. I2C transaction time **[SUPPORT, estimate]**

$$t \approx \frac{9 \times bytes + \text{start/stop/repeated-start}}{f_{SCL}}$$

At 400 kHz (2.5 µs per bit): `IMU::read` is 17 bytes, about 156–158 bit times ≈ **0.39 ms**; `MAX30102::read` is 9 bytes ≈ **0.21 ms**; `read_register` is 4 bytes ≈ **0.095 ms**, so `available()` (three reads) ≈ **0.29 ms**. These are ideal values; real ESP32 Wire transactions add software overhead (not measured).

### E41. BLE data rate **[SUPPORT]**

$$R_{payload} = 2 \times 20\ \text{B} \times 1\ \text{s}^{-1} = 40\ \text{B/s} = 320\ \text{bit/s}$$

(the snapshot and the diagnostics packet, once a second each)

On air, one notification: ATT header 3 + payload 20 = 23 (exactly the default ATT_MTU); + L2CAP 4 = 27 (exactly the BLE 4.0/4.1 maximum link-layer payload); + preamble 1, access address 4, LL header 2, CRC 3 = 37 bytes = 296 µs at 1 Mbit/s.

### E42. Serial load of the debug copy **[SUPPORT]**

$$115200\ \text{baud},\ 8N1 \Rightarrow 11520\ \text{B/s}$$

Only the temporary debug firmware uses the serial port: about 20 B per sample × 100/s ≈ 2 kB/s, about 17% of capacity. The normal firmware sends nothing over USB.

---

## 4.9 Validation statistics (supporting)

### E43. Error metrics **[SUPPORT]**

$$e_i = \hat y_i - y_i, \quad MAE = \frac1n\sum|e_i|, \quad RMSE = \sqrt{\frac1n\sum e_i^2}, \quad \%err = 100\frac{|\hat y - y|}{y}$$

**Example (hypothetical, for practice only):** watch 81, 84, 79 vs reference 80, 86, 79: errors +1, −2, 0; MAE = 1.0 bpm; RMSE = $\sqrt{5/3}$ = 1.29 bpm.

### E44. Event detection **[SUPPORT]**

$$precision = \frac{TP}{TP + FP}, \qquad recall = \frac{TP}{TP + FN}, \qquad F_1 = \frac{2PR}{P + R}$$

**Example (recorded walk, real code):** 88 true steps, 86 counted. Without timing each step we cannot match them one by one; if all 86 were real, recall = 86/88 = 0.977 and precision = 1. For taps there were 0 true steps and 0 counted.

### E45. Accuracy vs precision **[SUPPORT]**

Accuracy = closeness of the mean to the truth (bias). Precision = spread of repeated measurements (standard deviation). A clock error (E10) is a *bias*; quantization (E26) is a *precision* limit.

---

## 4.10 Power and battery (supporting, not measured)

### E46. Battery life **[SUPPORT]**

$$t_{battery} = \frac{C\ [\text{mAh}]}{I_{avg}\ [\text{mA}]} \cdot \eta$$

**Example with assumed numbers:** the planned battery is a 9 V Li-ion of 1100 mAh. Through a buck converter (about 85% efficient) to 5 V, if the board drew 120 mA at 5 V on average (CPU always on, 40 mA LEDs pulsed, BLE connected; **not measured**): power $= 5 \times 0.12 / 0.85 = 0.71$ W from a battery of $9 \times 1.1 = 9.9$ Wh, so about **14 h**. Through the board's linear regulator instead, the full 120 mA would be drawn from the battery at 9 V, so about $1100/120 \approx 9$ h, with the difference burnt as heat. **The real current must be measured** before quoting any battery life.

### E47. Average current with duty cycling **[SUPPORT]**

$$I_{avg} = \sum_k I_k \frac{t_k}{T}$$

**Example:** 2 ms at 100 mA every 10 ms plus 8 ms at 1 mA gives 20.8 mA.
