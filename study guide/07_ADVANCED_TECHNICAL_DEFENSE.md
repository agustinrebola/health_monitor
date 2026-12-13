# 7. Challenging Technical Defense Questions

40 questions designed to expose weaknesses. Each has a **full answer**, a **realistic chain of follow-ups** (the professor pushes; you answer), and a line on **how to acknowledge the limitation** without losing credibility.

The rule for this chapter: *never hide a weakness; explain its cause, quantify it if you can, and say how you would fix and verify it.*

---

### D1. How do you know your sampling frequency is sufficient?

**Answer.** Two criteria. (1) **Nyquist:** the signals of interest are below about 3 Hz (heart 0.67–2.5 Hz plus harmonics; the arm swing near 0.8 and 1.6 Hz while walking), and the measured PPG spectrum shows the heart line near 1.4 Hz and its harmonic near 2.8 Hz with nothing structured above ~5 Hz except a 4 Hz ripple. 100 Hz gives a 50 Hz Nyquist frequency, so the margin is about 10×. (2) **Resolution:** gaps between beats and strides are measured in whole samples, so 100 Hz gives 10 ms, about 1.2 bpm at 85 bpm; at 25 Hz it would be about 5 bpm.
**Follow-up 1:** "So you could sample at 25 Hz?" → For Nyquist yes; I'd lose resolution unless I interpolated the dip position, and the IMU's 44 Hz DLPF would then alias, so it would also need a lower DLPF setting.
**Follow-up 2:** "Did you verify the 100 Hz?" → For the PPG an older recording measured 99.58 Hz from 5,977 timestamps; I haven't scoped the IMU timing; I'd toggle a GPIO per read.
**Acknowledge:** "The criteria are sound, but I've only measured the PPG rate, not the IMU's."

### D2. What is the highest frequency component present in your signal?

**Answer.** For the PPG, from data: the sitting recording's spectrum has its fundamental near 1.4 Hz and a 2nd harmonic near 2.8 Hz; beyond ~5 Hz it's a flat noise floor (figure `ppg_spectrum`). In the live viewer there is also a steady ripple near 4 Hz of unknown origin, which the rolling average weakens. For acceleration, the recorded walk repeats at about 0.8 Hz (stride) with sharper parts up to roughly 10 Hz; the MPU6050's DLPF limits the bandwidth to 44 Hz before sampling.
**Follow-up:** "Then is the DLPF too wide?" → For steps yes, a 20 Hz DLPF would be enough and reduce noise; 44 Hz still sits below the 50 Hz Nyquist frequency.
**Acknowledge:** "I don't know where the 4 Hz ripple comes from; I only weaken it."

### D3. How did you calculate your filter coefficients?

**Answer.** Not by a formal design method. Each first-order stage is characterised by a time constant τ = 1/α samples and a cutoff ≈ αfs/2π. I chose τ from the physics, then tuned on data: 0.5 s optical baseline (α = 0.02), drift stages at 0.73 Hz (0.045), ~3 Hz smoothing (0.18). The drift stages were added after measuring 3–10× drift on the wrist. The rolling average's length I chose by watching the filter stages live: 5 let the ripple back, 25 slowed recovery after movement, 50 cancelled the pulse itself.
**Follow-up 1:** "Why not a Butterworth?" → I didn't need sharp edges; the rate comes from gaps between beats, which a smooth filter doesn't change. A 2nd-order Butterworth band-pass designed with the bilinear transform would be a good comparison on the same recordings.
**Follow-up 2:** "Is 0.73 Hz right for 40 bpm?" → It's slightly above 40 bpm (0.67 Hz); the chain passes 40 bpm at 0.38. A known trade-off against drift.
**Acknowledge:** "They're engineering choices tuned empirically, not optimised."

### D4. What is the transfer function of your filter?

**Answer.** The building block: $H(z) = \alpha/(1-(1-\alpha)z^{-1})$. High-pass: $1-H = (1-\alpha)(1-z^{-1})/(1-(1-\alpha)z^{-1})$. Rolling average: $\frac{1}{10}\sum_{k=0}^{9} z^{-k}$. Heart-rate chain: $H_{HR} = H_{HP}(0.02)\,H_{HP}(0.045)^2\,H_{LP}(0.18)\,H_{MA}$: an IIR part of fourth order, poles at 0.98, 0.955 (double), 0.82, a triple zero at z = 1, then the FIR average with zeros at 10, 20, ... 50 Hz.
**Follow-up:** "Derive the low-pass from the code." → `y = y + α(x − y)` means $y[n] = \alpha x[n] + (1-\alpha)y[n-1]$; Z-transform: $Y = \alpha X + (1-\alpha)z^{-1}Y$, so $Y/X = \alpha/(1-(1-\alpha)z^{-1})$.
**Acknowledge:** nothing to hide; derive it on the board.

### D5. Is your filter FIR or IIR?

**Answer.** Both. The four stages are IIR: each output depends on the previous output (recursive), so the impulse response $\alpha(1-\alpha)^n$ never ends. The 10-sample rolling average is FIR: its impulse response is 0.1 for ten samples, then zero.
**Follow-up:** "IIR filters have non-linear phase. Problem?" → Not for the average rate: every beat goes through the same filter, so each is delayed about equally and the gaps are unchanged. It would matter slightly for beat-to-beat timing (HRV) when the rate changes quickly, and for aligning PPG with acceleration.

### D6. How do you determine whether your filter is stable?

**Answer.** All poles inside the unit circle. Each IIR stage has one pole at $1-\alpha$ with $0 < \alpha \le 0.18$, so $0.82 \le z_p < 1$: stable, and because the pole is positive real, the step response is monotonic. The FIR average has no poles (except at the origin): always stable. A cascade of stable stages is stable.
**Follow-up:** "What about float rounding?" → First-order sections are well-conditioned; rounding can't push a pole at 0.98 outside the circle. The slowest filter (α = 0.01) updates by about 1% each sample, fine in float.

### D7. What is the cutoff frequency of your filter?

**Answer.** Exact −3 dB from $\cos\omega_c = 1 - \alpha^2/(2(1-\alpha))$: 0.322 Hz (0.02), 0.733 Hz (0.045), 3.17 Hz (0.18). The whole heart-rate chain, with the average, peaks at 0.66 near 1.74 Hz, with −3 dB at 0.81–3.71 Hz relative to the peak.
**Follow-up:** "The pulse-size filter on the squared signal: cutoff?" → It's nonlinear (squaring first), so a cutoff isn't meaningful; its time constant is 1 s.

### D8. How much delay does your filter introduce?

**Answer.** Group delay of the IIR part: 24 samples at 1 Hz, 17 at 1.33 Hz, 9.5 at 2 Hz; the average adds 4.5 samples; and the beat test waits 20 samples to see both sides of a dip. So a beat is found about 0.4 s after it happened. The *reporting* latency is dominated by the algorithm: 2 s to settle contact, then about 4 beats for 3 agreeing gaps (first value at 5.6 s in the sitting recording), and up to 1 s for the once-a-second packet.
**Follow-up:** "Does the delay bias the bpm?" → No: two beats delayed by the same amount have the same gap.

### D9. What happens if the sampling frequency changes?

**Answer.** Every filter is per-sample, so cutoffs scale with fs. Worse, `6000/gap`, `MIN_GAP`, `MAX_GAP`, `BEAT_HALF_WIDTH`, `HOLD_SAMPLES` and SpO₂'s `UPDATE_EVERY` assume 100 samples/s, and so do `Steps`'s window, stride limits and `200/lag`: at 50 sps every bpm and every step count would be doubled. Even a 0.42% deviation (99.58 Hz) makes bpm 0.4% high.
**Follow-up:** "How would you make it robust?" → A single `SAMPLE_RATE_HZ` from which every sample count and α is derived, and ideally a measured rate.
**Acknowledge:** "Both algorithms are hard-wired to 100 Hz; that's a maintainability weakness."

### D10. Does calculating acceleration magnitude remove gravity?

**Answer.** No. At rest the magnitude is 1 g, which *is* gravity. It removes **orientation** dependence, not gravity. I use the magnitude only for the motion flag (more than 0.15 g away from 1 g). The step counter doesn't use the magnitude: it correlates the three axes separately, and each window's average (gravity's projection) is subtracted inside the correlation.
**Follow-up:** "Why not the magnitude for steps?" → It loses direction: the forward and backward halves of the arm swing have similar magnitudes, which makes one step look like the period.

### D11. How do you distinguish gravity from movement?

**Answer.** I don't need to separate them for steps: the correlation compares the *shape* of the movement with itself one stride earlier, and the window average removes the constant part. Gravity's projection changes as the arm swings, but it changes the same way every stride, so it is part of the repeating pattern. A proper separation would estimate the gravity *vector* with a complementary filter (accelerometer + gyro).
**Follow-up:** "When does that fail?" → If the wrist orientation changes slowly during a walk (raising the arm to look at the phone), the windows differ and the score drops for a second; held steps cover that.

### D12. Can the gyroscope measure absolute orientation?

**Answer.** No. It measures angular velocity; orientation requires integrating from a known start, and bias integrates into drift. Absolute tilt needs the accelerometer (gravity); absolute heading needs a magnetometer, which the MPU6050 doesn't have. I only use the gyroscope's *magnitude* (how fast the wrist turns), which needs no integration.

### D13. Why does gyroscope integration produce drift?

**Answer.** $\theta(t) = \int(\omega + b + n)dt$: the bias b gives an error growing linearly (b·t); the noise n gives a random walk growing with √t. Measured bias here: up to ~4 °/s, so 240° of error per minute if integrated naively. Fusion with the accelerometer (complementary/Kalman filter) bounds it. For my rotation check a 4 °/s bias is small against the 25 °/s limit.

### D14. How do you know a repeating movement is walking?

**Answer.** I don't know it for certain. A second counts as walking if the movement repeats with a stride of 0.8–2.2 s (correlation ≥ 0.15), the wrist turns at least 25 °/s on average, and the stride agrees with the previous second's within 15%. That is evidence of a rhythmic arm swing at walking rates, not proof of walking.
**Follow-up:** "Then what's your false-positive rate?" → Measured: 0 for tapping on a table and 0 sitting. Unknown for rhythmic activities that turn the wrist.
**Acknowledge:** "A rhythmic arm swing is necessary for my counter, not sufficient for walking."

### D15. What prevents unrelated movements from being counted?

**Answer.** The correlation (random motion doesn't repeat), the rotation limit (taps don't turn the wrist: 10–17 °/s), the stride agreement (irregular motion changes period), and the 5.2 s history (a short gesture never fills it). Not prevented: rhythmic movements with wrist rotation at 0.8–2.2 s per cycle.
**Follow-up:** "Give me an everyday example that would be counted." → Brushing teeth, stirring a pot, waving, possibly cycling with the hands moving.

### D16. What happens if the user walks without moving their arms?

**Answer.** Not counted. Measured: walking while holding the laptop with the watch arm gave nothing. The rotation stays below 25 °/s and the arm's movement barely repeats.
**Follow-up:** "Pushing a shopping cart?" → Same: probably not counted. A commercial watch would fall back on vertical acceleration patterns, which mine doesn't use.
**Acknowledge:** "My counter needs an arm swing; that's a design choice that rejects taps and costs these cases."

### D17. What happens if the user moves their arm without walking?

**Answer.** Irregular gestures fail the correlation and agreement tests; a single gesture never fills the history. Rhythmic gestures with wrist rotation at walking-like rates would be counted, two steps per cycle.
**Fix:** more recorded activities, features such as the vertical acceleration shape and the ratio of rotation to acceleration, and a labelled-data classifier.

### D18. How did you select your detection thresholds?

**Answer.** From recordings. The rotation limit 25 °/s sits between taps (10–17) and walking (35–110). The correlation limit 0.15 is below walking's 0.2–0.55. `MIN_LAG` went from 60 to 80 because 60 found single steps and doubled the count. `DOUBLE_MARGIN` 0.1 fixed double counting (93 → 86 of 88). Holding uneven seconds for 3 s took the count from 72 to 86–87. For heart rate: `MIN_AMPLITUDE` 12 is above the no-pulse noise (up to 5.8); `MAX_JUMP_BPM` 10 was my proposal; `BEAT_LEVEL` 0.8 and the ±0.2 s window came from watching the live viewer.
**Acknowledge:** "They were tuned and then reported on the same small set of recordings."

### D19. Are your thresholds appropriate for different users?

**Answer.** Probably not universally. The stride and arm swing depend on gait and wear position; the PPG amplitude depends on skin tone, perfusion and wrist anatomy. `MIN_AMPLITUDE`, `CONTACT_LEVEL` and the LED current are fixed. Everything was tuned on one person.
**Follow-up:** "How would you test it?" → Several participants of different body types and skin tones; report per-person results.

### D20. What prevents the same heartbeat from being detected twice?

**Answer.** Four things. A beat must be the lowest point within ±0.2 s, so the dicrotic notch and wiggles next to a beat don't count. It must be at least 0.8 × RMS deep, so small dips don't count. Beats closer than 0.4 s are not accepted. And if an extra dip still gets through, its gap is far from the shown rate and the 10 bpm rule ignores it; the median ignores up to two odd gaps out of five.
**Follow-up:** "Show me it works." → Sitting recording: gaps of 51, 40 and 57 samples (extra dips between real beats) were all ignored, and the rate stayed at 84.5–85.7.
**Follow-up 2:** "And at the start, before a rate is shown?" → The first 3 gaps must agree within 10 bpm; in the recording 84, 64, 70 didn't, so only 70 was kept.

### D21. How do you know the detected dips are heartbeats?

**Answer.** Converging evidence, not proof: the rate is in the physiological band, the dips repeat consistently, the signal comes from skin (DC 140k–190k counts), the spectrum shows a matching line, I watched the beats in the live viewer while feeling my pulse, and an object with no pulse gives nothing at the current LED setting. But rhythmic motion could produce the same evidence, and at the old dim LED setting a ripple gave false 120–130 bpm values on recordings without a pulse. Without a reference (ECG) I can't prove it.
**Follow-up:** "What experiment would convince me?" → A simultaneous chest-strap recording, a skin recording without a pulse at 40 mA, and a test where the hand moves rhythmically at a different rate than the heart.

### D22. Why does motion interfere with PPG measurements?

**Answer.** Motion changes the optical coupling: the pressure of the sensor on the skin (blood is pushed out of the tissue), the path length through tissue, venous blood sloshing, and the gap letting ambient light in. These change the DC and AC by far more than the pulse, often at 0.5–3 Hz, inside the heart band.
**Follow-up:** "What does your code do about it?" → A movement spike raises the RMS amplitude, so normal dips stop counting until it settles (about a second); dips that do count usually give gaps far from the shown rate, which the 10 bpm rule ignores; the rate is held meanwhile. There is a motion-pause option using the IMU, switched off because measuring through movement recovered faster. No motion *cancellation*.

### D23. Why are commercial smartwatches more accurate?

**Answer.** Green LEDs and multiple photodiodes (stronger superficial signal), mechanical design for constant pressure and light sealing, accelerometer-based motion cancellation, algorithms trained on large labelled datasets, and validation against ECG. My prototype has a breakout board strapped to the wrist and a rule-based algorithm tuned on one person.

### D24. What is the difference between precision and accuracy?

**Answer.** Accuracy is how close the average is to the truth (bias); precision is how close repeated measurements are to each other (spread). Example from this project: a 0.42% clock difference is a bias; the one-sample gap resolution limits precision. For steps I have one accuracy number (−2.3% on one walk); for heart rate, only one hand count.

### D25. How do you validate the measurements?

**Answer.** Currently I validate **behaviour** and have a few hand counts: replay of recorded traces through the production code (coverage, ranges, no values without a pulse), the live viewer against my own pulse, a hand-counted walk (86 of 88), taps (0), one hand-counted standing pulse (108). Accuracy validation needs references: a chest strap for HR, more counted walks, a reference oximeter for SpO₂; then MAE, RMSE, Bland–Altman, and precision/recall.
**Acknowledge:** "I've verified the system does what I designed it to do, plus a few hand counts; I haven't verified that it is accurate."

### D26. What experimental evidence supports your claims?

**Answer.** Nine PPG recordings at 100 Hz (sitting, standing, moving, contact checks, objects with no pulse at both LED settings) and two motion recordings (a walk of 88 counted steps, taps on a table); replay results (sitting 81% valid at 84.5–85.7 bpm; standing 59%; no-pulse object at 40 mA 0%; walk 86/88; taps 0); the live SpO₂ ratio at rest (0.37–0.43); the earlier LED sweep; the build sizes; a diagnostic Bluetooth run. No reference measurements, no power measurements.

### D27. What happens when the sensor FIFO becomes full?

**Answer.** Rollover is disabled (FIFO_CONFIG = 0x00), so the chip stops writing and increments `OVF_COUNTER`. A full FIFO has write pointer = read pointer, indistinguishable from empty by the pointer subtraction, so `available()` reads the overflow counter first; if non-zero it clears all three registers, increments `overflows` and returns 0. The sketch sees `overflows` change and calls `heart.reset()` and `oxygen.reset()`, because the waveform now has a hole and a gap across it would be wrong.
**Follow-up:** "When does it fill?" → After ~320 ms without reading (32 samples × 10 ms), e.g. during `ble.init`.

### D28. Can both sensors communicate simultaneously over I2C?

**Answer.** No. One controller, one shared SDA/SCL pair; transactions are sequential. The firmware reads the IMU when its deadline arrives and polls the MAX30102 the rest of the time.

### D29. What happens when the timer overflows?

**Answer.** `micros()` wraps every 71.6 minutes and `millis()` every 49.7 days. All deadline comparisons use `(int32_t)(now − deadline) >= 0`, which is correct across the wrap as long as deadlines are within ±35.8 minutes (µs) of now; the motion check uses an unsigned difference, also wrap-safe. The algorithms count samples, not time, so they don't see the wrap at all (`HeartRate`'s `sample_number` is 32-bit signed: it would overflow after 248 days).
**Follow-up:** "Tested?" → Not over 71 minutes on hardware; verified by reasoning and could be tested by offsetting the time base.

### D30. What happens if one sensor becomes disconnected?

**Answer.** If the IMU is missing at boot, `imu_present` is false and is sent to the phone; steps stay at 0; the PPG keeps working. If the PPG is missing at boot, it is retried every 2 s (added after it once failed to start at power-up). If either fails later, reads fail silently, the outputs freeze (the heart rate stops being valid after 10 s), and **the presence flag still says true**.
**Acknowledge:** "The runtime case is a real weakness; I'd count consecutive failures, clear the flag and re-initialise, as I already do for the PPG at start."

### D31. What happens if Bluetooth communication stops?

**Answer.** Processing continues; the step count keeps growing since boot; heart-rate values are computed but not stored. The watch keeps advertising (and `keep_advertising()` restarts advertising if it ever stops, which happened once). The app keeps a connection request pending without a time limit, so it reconnects as soon as the watch is back, and adds the step difference to today. If the watch rebooted meanwhile, the steps since the last record are lost.

### D32. Is your system truly real-time?

**Answer.** Soft real-time. There are periodic deadlines (10 ms IMU, FIFO capacity 320 ms), but no guaranteed worst-case execution time, no timing analysis, and it runs on FreeRTOS shared with the BLE stack. Missed deadlines degrade gracefully (resync, overflow reset) rather than causing failure. The longest job, the once-a-second stride search (~20 ms estimated), delays one or two IMU reads.

### D33. What is the computational complexity of your algorithms?

**Answer.** Per PPG sample: filters O(1) (~15 floating-point operations), the 10-sample average O(10), the 41-sample minimum O(41), a sort of 5 gaps when a beat is found. Per second: the stride search O(3·2·W·L) = 3 × 600 × 142 ≈ 256,000 iterations.

### D34. How much memory do your algorithms require?

**Answer.** `Steps` about 6.3 KB (three histories of 520 floats), `HeartRate` about 290 B, `SpO2` about 160 B, the sketch's counts 714 B. The whole firmware's global RAM is 44,892 B (13%), dominated by the libraries.

### D35. What is the limiting factor of your system?

**Answer.** Technically, the optical signal quality at the wrist: the pulse is a small fraction of a percent of the light, motion is much larger, and an unexplained ripple sits near the heart band. Methodologically, the lack of ground-truth data, which prevents proper tuning and validation. Computationally, nothing: the CPU and memory are far from limits; the loop is bound by I2C polling.

### D36. How would you reduce power consumption?

**Answer.** Measure first (none measured). Then: interrupt-driven FIFO reads (FIFO almost-full on the INT pin) with light sleep in between; poll I2C every 20–50 ms instead of continuously; reduce the CPU clock; lengthen the BLE connection interval; lower the LED current where the pulse allows it (automatic gain control); use a module without the dev-board USB chip; consider an nRF52. For the planned 9 V battery, a buck converter instead of the board's linear regulator.

### D37. What is the weakest aspect of your design?

**Answer.** No ground-truth validation of the heart rate or SpO₂, and only one walk for steps. On the technical side: no motion cancellation for heart rate, and the ripple that at the old LED setting produced false readings without a pulse.
**Follow-up:** "Then why should we believe any number?" → Believe the behaviour I demonstrate (replay, live viewer, hand counts); don't take the numbers as accurate until the validation is done.

### D38. How would you improve the design with another semester?

**Answer.** (1) Validation with a chest strap, more counted walks and a reference oximeter, with separate tuning and test recordings; (2) motion handling: adaptive filtering of the PPG with the accelerometer; (3) power: interrupts, sleep, a measured current profile, the battery; (4) robustness: sensor re-initialisation at runtime, background reconnection, BLE security, on-watch storage; (5) hardware: a green-LED sensor and an enclosure.

### D39. Your heart-rate method fails above 150 bpm. Isn't that a serious flaw for a fitness device?

**Answer.** It's a real limitation: beats closer than 40 samples are not accepted, and the beat window is ±20 samples, so at 180 bpm (33 samples) every other beat would be skipped and the watch would read about 90. The limit protects against counting extra dips as beats at normal rates. For exercise I'd shrink the window and minimum gap when the step cadence says the user is running, and check the rate against the cadence.

### D40. You tuned on the same recordings you report. Isn't that overfitting?

**Answer.** Yes, the reported numbers are in-sample: the same recordings guided the tuning (the walk for the step limits, the wrist recordings for the heart-rate limits). They show the code behaves as intended on those signals, not how it generalises. A fair evaluation needs new recordings (ideally new people) that were not used for any decision, with frozen parameters.
**Acknowledge:** "Correct. I report them as development results, not as test results."
