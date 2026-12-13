# 10. Mock Oral Examinations

Four exams. **Answer each question out loud (or in writing) before opening the answer key.** Time yourself: about 1 minute per question.

## Scoring (all exams)

Each question is worth **2 points**: 2 = correct with the key number/mechanism and a reason; 1 = the right idea but missing the number, the mechanism or the justification; 0 = wrong or vague.

| Score | Level | Meaning |
|---|---|---|
| ≥ 90% | Ready | You can defend the project under follow-up questioning |
| 75–89% | Solid | Review the questions you got 1 on; practise saying the numbers |
| 60–74% | Partial | Re-read the chapters for the weak areas, then retake in 2 days |
| < 60% | Not ready | Study `01` §13 and `13_QUICK_REVIEW.md` first, then redo the exam |

---

# Examination 1: Fundamental knowledge (25 questions, 50 points)

1. In one sentence, what does HealthWatch do?
2. Name the three main hardware components and their roles.
3. What are the I2C addresses of the two sensors?
4. Which ESP32 pins carry SDA and SCL, and at what clock speed?
5. What does an accelerometer read when lying still on a table, and why?
6. What physical effect does a MEMS gyroscope use?
7. What accelerometer range and sensitivity are configured?
8. What gyroscope range and sensitivity are configured?
9. What is photoplethysmography?
10. Why does the PPG signal have a DC and an AC part?
11. Which LEDs does the MAX30102 have, and which does commercial watch heart-rate sensing usually use?
12. What sample rate and resolution does the MAX30102 use here?
13. What is the MAX30102 FIFO and how deep is it?
14. What is the LED current, and how was it chosen?
15. What do START and STOP look like on the I2C bus?
16. What is an ACK, and who sends it during a register write?
17. Can the two sensors communicate at the same time?
18. What is the difference between a BLE peripheral and a central here?
19. What is a GATT characteristic, and which ones does the project use?
20. How big is the BLE packet and how often is it sent?
21. Why 20 bytes?
22. Does the project calculate SpO₂? How reliable is it?
23. What does the phone do with each packet?
24. What happens to step counting when the phone disconnects?
25. Name three limitations of the project.

---

# Examination 2: Technical implementation (30 questions, 60 points)

1. What does `loop()` do on every pass, in order?
2. Explain `(int32_t)(current_time_us - next_imu_time_us) >= 0`.
3. Why add `IMU_PERIOD_US` to the old deadline rather than to `now`?
4. What does the resync block do and when does it trigger?
5. Why is the IMU read with one 14-byte burst?
6. What does `endTransmission(false)` do?
7. Why `(int16_t)` in the IMU byte assembly?
8. How does `available()` count samples? Evaluate it for write 3, read 30.
9. Why must the overflow counter be checked first in `available()`?
10. What happens in the sketch after an overflow?
11. How is an 18-bit sample assembled from 3 bytes?
12. Why is `heart.update` called before `oxygen.update`?
13. How does the sketch choose the heart rate it sends each second?
14. What does `Steps` store, and how much memory is it?
15. When does `Steps` search for the stride, and over which lags?
16. What is the twice-the-lag check and why is it there?
17. Which three conditions make a second "walking"?
18. What are held steps?
19. How are steps added to `count` without losing fractions?
20. Why does `HeartRate` seed `IR_baseline` with the first sample?
21. What are the contact and amplitude conditions?
22. What is the rolling average and how long is it?
23. Describe the three tests a beat must pass.
24. Which gaps are kept, and what is the 10 bpm rule?
25. What must happen before the first heart rate is shown?
26. How is bpm computed from the gaps?
27. How long is a rate held without new gaps, and what does `forget_beats` do?
28. What does `SpO2::filter` take by reference, and why?
29. How is the 20-byte packet laid out (bytes 0–3 and 18–19)?
30. How does the app reconnect after the connection drops?

---

# Examination 3: DSP and mathematics (25 questions, 50 points)

1. Write the difference equation of the exponential filter used in the PPG chain.
2. Derive its transfer function.
3. Where is its pole, and when is it stable?
4. Derive the high-pass version used for baseline removal.
5. Compute the −3 dB cutoff for α = 0.02 at 100 Hz (exactly or approximately).
6. What is the time constant of α = 0.045 in samples and seconds, and its cutoff?
7. Write the transfer function of the 10-sample rolling average. Where are its zeros?
8. What order is the IIR part of the heart-rate chain, and where are its poles and zeros?
9. At what frequency does the whole HR chain peak, and with what gain?
10. What does the rolling average do to a 4 Hz ripple and to an 80 bpm pulse?
11. What does the group delay of the HR chain do to the measured gaps?
12. Is the pulse-size estimate (RMS) linear? What is its time constant?
13. State the Nyquist theorem and apply it.
14. Why sample at 100 Hz if Nyquist needs less?
15. Compute the quantization noise RMS of the PPG ADC in counts.
16. Write the correlation used by `Steps::correlation`.
17. Why is the correlation independent of how hard the arm swings?
18. Derive bpm = 6000/gap.
19. What is the rate resolution at a gap of 70 and of 40?
20. Gaps 70, 72, 64, 70, 140: what are the median and the mean, in bpm?
21. Compute cadence and steps per second for a stride of 128 samples.
22. Is a stride of 150 consistent after 120?
23. A shown rate of 85.71 bpm and a gap of 57 samples: stored or ignored?
24. Compute SpO₂ for R = 0.396 with the code's formula. What would the textbook line give?
25. The measured sample rate is 99.58 Hz. What is the bpm bias?

---

# Examination 4: Advanced technical defense (30 questions, 60 points)

1. How do you know the detected dips are heartbeats?
2. What prevents extra dips from being counted? Give a real example from your data.
3. What happens above 150 bpm?
4. Why did you replace autocorrelation with beat detection for heart rate?
5. How would you validate heart-rate accuracy?
6. How would you validate the step counter?
7. Isn't tuning on the same recordings you report overfitting?
8. Can your step counter tell walking from brushing teeth?
9. What happens if the user walks pushing a cart?
10. Why count strides and not individual steps?
11. How do you reject taps on a table?
12. Why not an FFT for heart rate?
13. Why not machine learning?
14. Why first-order IIR filters and a moving average instead of Butterworth?
15. Is the system real-time?
16. What if the sampling rate changed to 50 Hz?
17. What if a sensor fails after boot?
18. What if the FIFO overflows?
19. What happens at the `micros()` wrap after 71.6 minutes?
20. Why does polling `available()` every pass matter?
21. How much power does the system use and how would you reduce it?
22. Is your BLE link secure?
23. What happens when BLE disconnects, on both sides?
24. Why is the SpO₂ value not trustworthy? What did you do to it?
25. Why does the LED current matter, and what did you find?
26. Why is the wrist harder than the fingertip?
27. What is the weakest aspect of the design?
28. What would you do with another semester, in priority order?
29. A professor suggests processing everything on the phone. Respond.
30. What evidence would convince you the project meets its objectives?

---
---

# Answer keys

## Examination 1

1. A wrist prototype that counts steps, measures heart rate and estimates SpO₂ on an ESP32, and sends the results to an iPhone app over BLE once a second.
2. ESP32 (processing, BLE); MPU6050 (acceleration and rotation for steps, and a motion flag); MAX30102 (red/IR PPG for heart rate and SpO₂).
3. MPU6050 0x68; MAX30102 0x57.
4. SDA GPIO 21, SCL GPIO 22, 400 kHz.
5. +1 g on the vertical axis: it measures specific force; the support pushes the proof mass against gravity. (This board reads about 1.08 g: an uncalibrated offset.)
6. The Coriolis effect on a vibrating proof mass.
7. ±4 g, 8192 LSB/g (register 0x1C = 0x08).
8. ±500 °/s, 65.5 LSB/(°/s) (register 0x1B = 0x08).
9. Measuring blood-volume changes optically: each heartbeat increases arterial blood in the light path, absorbing more light.
10. DC: light absorbed by tissue and non-pulsatile blood; AC: the pulsatile arterial part (well under 1% at the wrist).
11. Red and infrared; commercial watches mostly use green.
12. 100 samples/s per colour, 18-bit (411 µs pulse width, 16384 nA range).
13. A 32-sample buffer in the chip with write/read pointers; the ESP32 drains it whenever it can; it holds 320 ms.
14. 0xC8 = 40 mA. Measured: at 8.8 mA a standing wrist's pulse was the size of the noise and the rate was wrong (61 vs 108 counted); 40 mA with a four times wider ADC range doubled the pulse and cut the noise to 1.5–2 counts.
15. START: SDA falls while SCL is high; STOP: SDA rises while SCL is high.
16. The receiver pulls SDA low on the 9th clock; during a write, the peripheral (sensor) sends it.
17. No: one shared bus, one controller, sequential transactions.
18. The ESP32 (peripheral) advertises and serves data; the iPhone (central) scans, connects and subscribes.
19. A value with properties inside a service; two custom characteristics, READ + NOTIFY, 20 bytes each: the snapshot `f0a1c002-…` and the diagnostics `f0a1c003-…`.
20. 20 bytes once a second (plus the 20-byte diagnostics packet): 40 B/s.
21. The default ATT MTU is 23; a notification uses 3 bytes of header, leaving 20, so no MTU negotiation is needed.
22. Yes, the ratio of ratios with 107 − 25R: the textbook line shifted so a resting wrist reads 97%. Not calibrated against a reference: an estimate only.
23. Decodes it (`WatchSnapshot.decode`), updates the published snapshot and the held values (the UI redraws), stores the vitals of that minute and at most one record per minute.
24. The watch keeps counting since boot; the app reconnects by itself and adds the difference to today's total.
25. Any three: no reference validation; uncalibrated SpO₂; steps tuned and tested on one walk; a 4 Hz ripple only weakened (false readings at the old LED setting); no power management; open BLE.

## Examination 2

1. IMU deadline check and read (then `steps.update` and the motion check); the motion flag; retry the PPG if missing; drain the FIFO (`heart.update`, `oxygen.update`, count the rounded values); reset on overflow; once a second: most common values, `send`, `send_diagnostics`, `keep_advertising`; `delay(1)`.
2. Unsigned difference modulo 2³² reinterpreted as signed: non-negative means the deadline has passed; correct across the 71.6-minute wrap.
3. Adding to the old deadline keeps a fixed 10 ms grid (average exactly 100 Hz); `now + period` would accumulate lateness and drift.
4. If still late after adding the period (a stall over one period), set the deadline to now + 10 ms: skip missed samples instead of reading them in a burst.
5. All six axes from the same sample, and fewer bus transactions; the registers are contiguous from 0x3B.
6. Ends the write with a repeated START, keeping the bus and the register pointer for the read.
7. The sensor sends two's complement; the cast makes values ≥ 0x8000 negative.
8. `(write − read) & 0x1F`: (3 − 30) = −27, & 31 = 5.
9. Because a full FIFO has write = read, which looks empty, so it would never be read again.
10. `heart.reset()` and `oxygen.reset()`, because the waveform has a hole.
11. `((b0 << 16) | (b1 << 8) | b2) & 0x3FFFF`, with `uint32_t` casts before shifting.
12. `oxygen` needs `heart.valid` for the same sample.
13. Every PPG sample with a valid rate adds 1 to `heart_rate_counts[rounded bpm]`; once a second `most_common_reading` picks the value with the highest count (the mode; the lower one on a tie) and clears the counts.
14. The last 520 samples of each acceleration axis (5.2 s), the rotation sum, the last stride, the step credit and held steps: about 6.3 KB.
15. Once a second (every 100 samples), once 520 samples are stored; lags 80–220 samples (0.8–2.2 s, 150–55 steps per minute).
16. If twice the best lag scores within 0.1 of it, twice the lag is the stride: a single step partly repeats the movement and was sometimes taken as the stride, doubling the count.
17. Correlation ≥ 0.15, average rotation ≥ 25 °/s, and the stride within 15% of the previous second's.
18. A second where the wrist swings but the rhythm wasn't clear keeps its `200/lag` steps for up to 3 seconds; they are added if walking is confirmed, dropped otherwise.
19. `step_credit` accumulates `200/lag` (plus held steps) each walking second; whole steps move into `count`, the fraction stays for the next second.
20. To start the baseline at the right level and avoid a huge start-up transient.
21. Contact: `sample_number >= 200 && IR_baseline > 5000`; amplitude: RMS of the averaged signal ≥ 12 counts.
22. The mean of the last 10 smoothed samples (0.1 s), an FIR filter that weakens the 4 Hz ripple.
23. The sample 0.2 s ago is the lowest of the 41-sample window; it is at least 0.8 × the RMS amplitude deep; it is at least 40 samples after the last beat.
24. Gaps of 40–150 samples. While a rate is shown, a gap more than 10 bpm from it is ignored; 3 ignored gaps that agree with each other replace the stored gaps.
25. At least 3 gaps, all within 10 bpm of their median; otherwise only the newest gap is kept and collecting starts again.
26. `6000 / median of the last 5 gaps` (3 or 4 if fewer are stored).
27. Up to 10 s (1000 samples) without a new gap; `forget_beats` clears the beats, gaps and rate but keeps the filters.
28. The baseline, the two drift filters, the smoothed signal and the energy (`float&`), plus the colour's average history (`float*`), so one function updates either the red or the IR state.
29. Byte 0 version (1), 1 flags (bits: IMU, PPG, HR valid, contact, SpO₂ valid), 2 activity (1/2), 3 quality (0/2/3); 18 heart rate (or 0), 19 SpO₂ (or 0).
30. In `didDisconnectPeripheral` (and `didFailToConnect`) it calls `central.connect` again unless the user tapped Disconnect; the request never times out, so iOS connects when the watch is back. The watch keeps advertising, and `keep_advertising()` restarts it if it stopped.

## Examination 3

1. $y[n] = y[n-1] + \alpha(x[n] - y[n-1])$.
2. $Y = \alpha X + (1-\alpha)z^{-1}Y$, so $H = \alpha/(1-(1-\alpha)z^{-1})$.
3. At $z = 1-\alpha$; stable for $0 < \alpha < 2$ (all project α ≤ 0.18).
4. $H_{HP} = 1 - H_{LP} = (1-\alpha)(1-z^{-1})/(1-(1-\alpha)z^{-1})$: a zero at z = 1.
5. Exact 0.322 Hz; approximately $\alpha f_s/2\pi = 0.318$ Hz.
6. About 22 samples = 0.22 s; cutoff 0.733 Hz.
7. $H(z) = \frac{1}{10}\sum_{k=0}^{9} z^{-k} = \frac{1}{10}\frac{1-z^{-10}}{1-z^{-1}}$; zeros at 10, 20, 30, 40, 50 Hz.
8. Fourth order; poles 0.98, 0.955 (×2), 0.82; a triple zero at z = 1.
9. About 1.74 Hz, gain 0.66 (−3 dB at 0.81–3.71 Hz).
10. 4 Hz × 0.76; 1.33 Hz × 0.97.
11. Nothing: every beat is delayed by the same amount, so the gaps are unchanged.
12. No (squaring is nonlinear); time constant 1 s (α = 0.01); amplitude = √energy.
13. Sample above twice the highest frequency: signals < ~5 Hz vs a 50 Hz Nyquist frequency.
14. Time resolution of the gaps (10 ms ≈ 1.2 bpm at 85 bpm) and of the stride.
15. Δ/√12 with Δ = 1 count: 0.29 counts.
16. $r(L) = \dfrac{\sum_a\sum_i (x - \bar x)(y - \bar y)}{\sqrt{\sum_a\sum_i (x-\bar x)^2 \sum_a\sum_i (y-\bar y)^2}}$ over 3 axes, 300 samples, y = x shifted by L.
17. It divides by both windows' spreads; a larger swing scales numerator and denominator equally.
18. IBI = G/100 s; HR = 60/IBI = 6000/G.
19. 6000/(70·71) ≈ 1.21 bpm; 6000/(40·41) ≈ 3.66 bpm.
20. Sorted 64, 70, 70, 72, 140: median 70 = 85.7 bpm; mean 83.2 samples = 72.1 bpm.
21. 12000/128 = 93.75 spm; 200/128 = 1.5625 steps per second.
22. |150 − 120| = 30 > 18 (0.15 × 120): not consistent; not walking that second.
23. 6000/57 = 105.3, 19.6 bpm away: ignored.
24. 107 − 25 × 0.396 = 97.1%; the textbook line 110 − 25R would give 100.1, capped at 100.
25. True bpm = reported × 0.9958, so reported is ~0.42% high (~0.35 bpm at 85).

## Examination 4

1. It can't be proven without a reference; the evidence: physiological band, consistent gaps, skin-level DC, a matching spectral line, beats matching my felt pulse in the live viewer, nothing from an object without a pulse. Validate with a chest strap.
2. The beat test (lowest within ±0.2 s, ≥ 0.8 × RMS, ≥ 0.4 s apart), the median, the 10 bpm rule, agreement before the first value. Real: gaps of 51, 40, 57 samples (117.6, 150, 105.3 bpm) on the sitting recording were ignored; the rate stayed 84.5–85.7.
3. Beats closer than 40 samples are not accepted, so every other beat is skipped and 180 bpm reads about 90.
4. It needed several agreeing seconds, gave a value ~40% of the time, lost it at every movement, and read 61 standing when the true rate was 108 (at the old LED setting). Beats with a median recover within a second.
5. A simultaneous chest strap / ECG; rest, standing, walking, recovery; MAE, RMSE, Bland–Altman; several people; separate test data.
6. More hand-counted walks (count error per speed and person) plus timed non-walking activities (false steps per minute); precision/recall with video timestamps.
7. Yes; the reported numbers are development results. A fair test uses new recordings with frozen parameters.
8. Not reliably: if brushing repeats every 0.8–2.2 s and turns the wrist faster than 25 °/s, it would count. Untested.
9. Probably not counted: no arm swing, rotation under 25 °/s (walking while holding a laptop gave nothing).
10. At the wrist each step makes several uneven bumps (the peak counter got 22 of 88); the arm swing repeats cleanly once per stride (86 of 88).
11. The gyroscope: taps barely turn the wrist (10–17 °/s average) while walking gives 35–110; the limit is 25.
12. A few seconds of data give tens of bpm per FFT bin; harmonics and drift confuse peak picking; gaps give the period directly beat by beat.
13. No labelled data and a goal of explainability; a classifier is a good next step with data.
14. Cheap, unconditionally stable, tuned by time constants; sharp cutoffs aren't needed because the filter delay doesn't change the gaps; the moving average adds zeros cheaply against the ripple.
15. Soft real-time: periodic deadlines, graceful degradation, no guaranteed worst case.
16. Cutoffs halve; `6000/gap`, the beat window, gap limits, hold, and all `Steps` sample constants become wrong (bpm and steps doubled).
17. Reads fail silently; outputs freeze; the presence flags still say true (only a PPG missing at start is retried).
18. `available()` detects it, clears the FIFO, increments `overflows`; the sketch resets heart and oxygen; a few seconds without a value, no wrong values.
19. Nothing visible: the comparisons use wrap-safe signed differences, and the algorithms count samples.
20. Three register reads on every pass keep the I2C bus busy, waste CPU and power; poll every 20–50 ms or use the INT pin.
21. Not measured; reduce via interrupts + light sleep, less polling, a lower clock, a longer BLE interval, LED tuning, a bare module; a buck converter for the 9 V battery.
22. No: no pairing or encryption; anyone in range can read.
23. Watch: keeps processing, re-advertises (and the watchdog restarts advertising if it stops). App: clears the live value, keeps the last values in grey, reconnects automatically; steps are recovered from the since-boot count.
24. A textbook line shifted by −3 so a resting wrist reads 97% (the unshifted line read 99–100); the lower ratio limit was lowered from 0.4 to 0.2 because it rejected 82% of real ratios; no reference oximeter.
25. It sets DC, SNR and clipping together; at 8.8 mA the standing pulse was noise-sized; 40 mA with the 16384 nA range doubled it and cut noise to 1.5–2; an object without a pulse then gave nothing.
26. Lower perfusion (AC/DC 0.056% vs 0.32%), tendon and bone motion, pressure drift 3–10× the pulse, light leaks, arm swing in the heart band, and a smaller pulse with the arm horizontal.
27. No ground-truth validation; technically, motion robustness and the unexplained ripple.
28. Validation → motion handling (adaptive filtering) → power (interrupts, sleep, measurement, battery) → robustness (runtime re-init, background reconnect, security, storage) → hardware (green LED, enclosure).
29. Feasible (~2 kB/s raw), allows heavier algorithms, but needs the phone always connected, costs radio power, and loses offline counting; local processing sends 40 B/s.
30. Reference-based error metrics on held-out recordings from several people, measured coverage, packet-loss rate, and a measured current with a battery-life estimate.
