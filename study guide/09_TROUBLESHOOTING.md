# 9. Troubleshooting and Failure Scenarios

Each scenario: **causes → principle → code → what to inspect → measurements → procedure → fixes → verification.** Useful both for the lab and for "what would you do if…" questions.

General tools: the app (the flag bits say whether each sensor answered: "Pulse sensor not detected"; long-press the heart rate to share ten minutes of pulse diagnostics), `replay/debug_firmware.py` (flashes a temporary copy that streams raw samples over USB at 115200, then restores the normal firmware, which has no Serial output), `replay/capture_ppg.py`, `replay/live_pulse.py` and `replay/filter_stages.py` (live views), `replay/ppg_replay`, a multimeter, a logic analyser or oscilloscope on SDA/SCL, a USB power meter.

---

### T1. The ESP32 does not start
- **Causes:** no power or a bad USB cable (charge-only); a wrong board selected or a failed upload; a boot-strapping pin held in the wrong state (GPIO0, GPIO2, GPIO12, GPIO15) by a connected module; a brown-out from an inadequate supply; a crash loop in `setup()`.
- **Principle:** the ESP32 samples strapping pins at reset to choose the boot mode and flash voltage; a brown-out detector resets it if the voltage dips (e.g. during the BLE radio start).
- **Code:** `setup()`: `Wire.begin`, `imu.init()`, `ppg.init()`, `ble.init()`.
- **Inspect:** the boot ROM messages at 115200 on reset (`rst:0x...`, `boot:0x...`), "Brownout detector was triggered", Guru Meditation panics. These are printed by the chip itself, even though the sketch prints nothing.
- **Measure:** 3.3 V rail under load; current at boot.
- **Procedure:** upload a blink sketch → if OK, add modules back one by one; disconnect the sensors to rule out strapping-pin effects.
- **Fixes:** a data cable, a powered USB port, a capacitor on 3.3 V, correct the board selection (`esp32:esp32:esp32`), correct the wiring.
- **Verify:** the phone finds "HealthWatch" and receives a packet every second; the uptime (bytes 8–11) increases.

### T2. The MPU6050 fails to initialise (flag bit 0 off, steps stay at 0)
- **Causes:** wiring (SDA/SCL swapped), no power, missing pull-ups, the address is 0x69 (AD0 high), a damaged module, a bus held by another device.
- **Principle:** `write_register` returns false on NACK; the `&&` chain stops at the first failure.
- **Code:** `IMU::init`, `IMU::write_register` (`Wire.endTransmission() == 0`), `MPU6050_ADDR 0x68`.
- **Inspect:** `imu_present`; the return code of `endTransmission` (2 = address NACK).
- **Measure:** VCC at the module; SDA/SCL idle high (≈ 3.3 V); a logic analyser: does the address byte get an ACK?
- **Procedure:** run an I2C scanner sketch: expect 0x68 and 0x57. If 0x69 appears, AD0 is high; if nothing, wiring or power.
- **Fixes:** correct the wiring, add 4.7 kΩ pull-ups, change the address define if AD0 is high, replace the module.
- **Verify:** the IMU flag is set, and a walk counts steps (or, with the debug copy, the gyro values change when the board is rotated).

### T3. The MAX30102 fails to initialise ("Pulse sensor not detected")
- **Causes:** as T2, plus: the part ID ≠ 0x15 (a clone or a different chip, e.g. a MAX30100 returns 0x11), a missing 1.8 V regulator on some breakouts, a red/IR LED supply issue.
- **Code:** `MAX30102::init` line 46 (part ID), `read_register` (returns 0 on failure); the sketch retries `ppg.init()` every 2 s while it is missing (added after the sensor once failed to answer at power-up).
- **Inspect:** print `read_register(0xFF)`.
- **Procedure:** the I2C scanner for 0x57; read the part ID.
- **Fixes:** wiring, power, the correct sensor.
- **Verify:** the PPG flag is set; in the debug stream IR reads ~1,000 uncovered and 140,000–190,000 on skin.

### T4. Both sensors work alone but not together
- **Causes:** an address conflict (another device at 0x68); combined pull-ups too strong (several boards' pull-ups in parallel, e.g. three 4.7 kΩ ≈ 1.6 kΩ) or too weak; total bus capacitance too high for 400 kHz with long wires; one module powering the bus through its I/O pins when unpowered.
- **Principle:** open-drain bus: rise time ≈ 0.85·R·C must be ≤ 300 ns at 400 kHz; devices must sink current through the pull-ups (3 mA spec).
- **Measure:** an oscilloscope on SCL: rounded edges (too much C or R) or low levels not reaching ~0 V (R too small).
- **Fixes:** shorter wires, remove duplicate pull-ups or pick ~2.2–4.7 kΩ total, drop to 100 kHz (`Wire.setClock(100000)`) as a test.
- **Verify:** both init, no read failures over an hour.

### T5. The I2C bus stops responding mid-run
- **Causes:** a peripheral holding SDA low after an interrupted transaction (reset during a read), a brown-out of one module, EMI on long wires.
- **Principle:** if a peripheral is mid-byte when the controller resets, it may drive SDA low waiting for clocks; the bus appears stuck.
- **Code:** reads return false (`imu.read()`), `available()` returns 0; nothing is reported to the phone (`imu_present` is set only at boot; `ppg_present` is only retried while it is false).
- **Measure:** SDA level when idle (stuck at 0 V).
- **Fixes:** a bus-recovery routine (toggle SCL 9 times, then STOP), then re-initialise both sensors; add error counters and periodic re-init (improvement).
- **Verify:** pull a sensor's power briefly during operation and check recovery.

### T6. Sensor measurements remain constant
- **Causes:** the MPU6050 still asleep (the 0x6B write failed silently: but `init` would then return false); reads failing, so old values remain; the MAX30102 not in SpO2 mode or the FIFO stuck full (pointers equal).
- **Code:** `IMU::read` returns false → values unchanged; `MAX30102::available` overflow branch.
- **Inspect:** `ppg.overflows` increasing? `imu.read()` return? (with the debug copy, or in a test sketch).
- **Procedure:** flash the debug copy and watch the raw stream; read `OVF_COUNTER` and the pointers.
- **Fixes:** check init, wiring and FIFO handling.
- **Verify:** the values follow motion and skin contact.

### T7. Acceleration readings are incorrect
- **Causes:** the wrong range assumption (e.g. the sensor at ±2 g while dividing by 8192: values half the real ones); a missing signed cast (`int16_t`); a byte order error; sensor offsets (uncalibrated); saturation at ±4 g.
- **Principle:** sensitivity = 32768 / full scale; two's complement.
- **Code:** `IMU.cpp` lines 32–33, 65, 69–74.
- **Measure:** at rest, the magnitude should be ≈ 1.00 g in any orientation (this board reads about 1.08 g: an uncorrected offset); each axis ±1 g when pointing up/down (the 6-position test).
- **Fixes:** correct the register/scale pair; add offset calibration.
- **Verify:** |a| = 1.00 ± 0.03 g in 6 orientations.

### T8. The step counter detects steps while stationary
- **Causes:** rhythmic hand movement that also turns the wrist (brushing teeth, stirring, waving), at 0.8–2.2 s per cycle; a loose strap letting the board swing.
- **Principle:** a second counts if the movement repeats (correlation ≥ 0.15), the wrist turns at least 25 °/s on average, and the stride agrees with the previous second's. Taps on a table fail the rotation check (10–17 °/s).
- **Code:** `Steps.cpp` `MIN_CORRELATION`, `MIN_ROTATION_DPS`, `LAG_TOLERANCE`.
- **Inspect:** record the movement with the debug copy (`t_ms,ax,ay,az,gx,gy,gz`) and run `docs/tools/dump_steps`: it prints, for every second, the rotation, the stride, the score and whether it counted.
- **Measure:** which of the three checks passed; the average rotation of the activity.
- **Fixes:** raise `MIN_ROTATION_DPS` or `MIN_CORRELATION` if the activity sits just above them (check the walk still gives 86/88); add features (vertical acceleration shape) for activities that look like walking.
- **Verify:** zero steps over 10 minutes of desk work and the tested activity; the recorded walk unchanged.

### T9. The step counter misses actual steps
- **Causes:** walks shorter than about 5–7 s (5.2 s of history plus two agreeing seconds); no arm swing (carrying something, hands in pockets: rotation < 25 °/s); running (stride < 0.8 s) or very slow walking (stride > 2.2 s); uneven seconds longer than the 3 s hold; a stride taken for twice its length (the double check).
- **Code:** `HISTORY`, `MIN_LAG`, `MAX_LAG`, `MIN_ROTATION_DPS`, `DOUBLE_MARGIN`, `MAX_HELD_SECONDS`.
- **Procedure:** record a walk with hand-counted steps; replay through `Steps.cpp` with `dump_steps`; look at the seconds that were not walking and which check failed.
- **Fixes:** tune on more recordings with a separate test set; count held steps retroactively for longer at the start of a walk.
- **Verify:** count error on new, held-out walks (the tuning walk gave 86 of 88).

### T10. The heart rate stays at "Waiting for a clear pulse" or "Waiting for skin contact"
- **Causes:** no contact (IR baseline < 5000); pulse amplitude < 12 counts RMS (loose strap, cold hands, standing with the arm horizontal at a low LED current); the first 4–5 beats after placement (3 agreeing gaps); a noisy start where the first gaps keep disagreeing; the LED current too high (clipping, so constant resets); the FIFO overflowing constantly.
- **Code:** `HeartRate::update` gates, `diagnostic_reason`; `ppg.overflows`.
- **Inspect:** the pulse diagnostics shared from the app: reason 1 = no contact, 2 = pulse too small, 3 = clipped, 6 = beats found but not enough agreeing gaps, 7 = accepted; the amplitude and IR baseline columns.
- **Procedure:** flash the debug copy and watch `live_pulse.py`: are beats marked? Is the amplitude above 12? Capture 60 s with `capture_ppg.py` and run `ppg_replay`.
- **Fixes:** strap the sensor to the back of the wrist, keep still for a few seconds, shield from light; check `LED_CURRENT` (0xC8) and the 16384 nA range are flashed.
- **Verify:** valid most of a still minute (the sitting recording gives 81%).

### T11. The heart rate shows a wrong value or jumps
- **Causes:** extra dips counted as beats (a ripple or noise when the pulse is small: the rate reads too high, e.g. 120–130); missed beats (the rate reads too low); motion with a steady rhythm; a wrong first value (prevented by the agreement rule); quantization at high rates (3.7 bpm per sample at 150 bpm); a real change (the 10 bpm rule follows it after 3 agreeing gaps).
- **Code:** `BEAT_LEVEL`, `BEAT_HALF_WIDTH`, `MAX_JUMP_BPM`, `CHANGE_GAPS`, `AVERAGE_SAMPLES`, `MIN_AMPLITUDE`.
- **Procedure:** count your pulse by hand for 30 s while watching `live_pulse.py`: are the marked beats your beats? Then `filter_stages.py` to see which stage lets the extra dips through. Replay the recording with `dump_heartrate` to see every gap and whether it was used.
- **Fixes:** more light (that fixed 61 vs 108 standing); a longer average against the ripple (at the cost of recovery after movement); a higher `MIN_AMPLITUDE`.
- **Verify:** hand counts or a chest strap at rest, standing and after walking.

### T12. Sensor contact is detected incorrectly
- **Causes:** a reflective surface (a desk read 7,600 > 5,000); strong ambient light raising the DC; a very dark or thick skin site lowering the DC below 5,000.
- **Code:** `CONTACT_LEVEL` (5000), `sample_number >= 200`.
- **Fixes:** add an AC/DC (perfusion index) condition (the archived version required AC/DC ≥ 0.00015) and hysteresis (enter 5000, exit 3000).
- **Verify:** contact false on desk, cloth and air; true on wrist and finger.

### T13. The PPG signal becomes saturated
- **Causes:** the LED current too high for the ADC range (at the 4096 nA range, 20 mA clipped every sample; the current 40 mA needs the 16384 nA range), strong ambient light, a very reflective site.
- **Principle:** the 18-bit ADC saturates at 262,143; `HeartRate`/`SpO2` reset on ≥ 0x3FFF0.
- **Inspect:** the diagnostics' reason 3 (clipped) and the IR baseline; with the debug copy, IR near 262,143; constant resets (no readings).
- **Fixes:** lower `LED_CURRENT`; check SPO2_CONFIG is 0x67 (16384 nA); shield light.
- **Verify:** DC around 40–75% of full scale (skin reads 140,000–190,000 of 262,143 now).

### T14. Bluetooth disconnects or the watch can't be found
- **Causes:** distance or obstacles (the body attenuates 2.4 GHz strongly); a supervision timeout during long blocking operations; power dips during transmission; advertising that stopped (seen once: `conn_count=0 adv=0` in a diagnostic run); a power bank that switches off at low current, restarting the watch.
- **Principle:** the link drops if no packet is exchanged within the supervision timeout (720 ms here); a peripheral that isn't advertising can't be found.
- **Code:** `onDisconnect`, `advertiseOnDisconnect(true)`, `Bluetooth::keep_advertising()` (restarts advertising after two silent checks); in the app, `didDisconnectPeripheral` and `didFailToConnect` call `connect` again unless the user tapped Disconnect.
- **Measure:** RSSI in `didDiscover`; `sequence_number` gaps before the drop; the uptime (bytes 8–11) going back to a small value means the watch restarted.
- **Fixes:** check supply decoupling and the power source, avoid long blocking work; if the watch restarted, look at the supply first.
- **Verify:** a 1-hour connection at a fixed distance without drops; automatic recovery after leaving range.

### T15. The mobile application receives incorrect data
- **Causes:** a protocol mismatch (firmware and app versions differ: the layout or flag bits changed without bumping the version); endianness errors; casting overflow (e.g. bpm > 255); decoding before subscription (old cached value).
- **Code:** `Bluetooth::send` vs `WatchSnapshot.decode`; the version byte; `invalid_packets`.
- **Procedure:** log the raw bytes in `didUpdateValueFor`; compare with the expected packet (e.g. `01 1F 02 03 D2 04 00 00 …`); check `invalid_packets`.
- **Fixes:** a single protocol definition; bump the version on changes; unit-test the decoder.
- **Verify:** a known packet decodes to known values (done on macOS for the current decoder).

### T16. The sensor FIFO overflows
- **Causes:** the loop blocked > 320 ms (BLE init; in the debug copy, long Serial writes); a bus failure stopping reads.
- **Code:** `MAX30102::available` overflow branch; `ppg.overflows`; the sketch resets heart and oxygen.
- **Inspect:** `ppg.overflows` with the debug copy, or the diagnostics' reason going back to 0 (settling) for no visible reason.
- **Fixes:** avoid blocking calls; read in bigger batches; the FIFO almost-full interrupt.
- **Verify:** `overflows` stays constant over an hour after boot.

### T17. Sampling intervals become inconsistent
- **Causes:** loop passes taking longer (the once-a-second stride search, about 20 ms estimated; I2C retries); in the debug copy, `Serial.printf` blocking when the TX buffer fills; BLE stack activity.
- **Principle:** polling jitter = loop pass duration; the deadline grid prevents drift but not jitter.
- **Measure:** toggle a GPIO per IMU read and scope it; log `micros()` differences.
- **Fixes:** move the IMU to a timer or data-ready interrupt; poll the FIFO less often; split the stride search over several passes.
- **Verify:** an IMU period of 10 ms ± 0.5 ms over 10 minutes, apart from the stride-search pass.

### T18. The ESP32 resets during operation
- **Causes:** brown-out (the radio's current spikes on a weak USB supply); a watchdog (a task starved by a long blocking loop: not expected here); a crash (out-of-bounds access, stack overflow, NimBLE assertion).
- **Inspect:** the reset reason printed at boot (`rst:0xc (SW_CPU_RESET)`, `0xf (BROWNOUT)`, `TG1WDT_SYS_RESET`), the backtrace of a panic.
- **Measure:** 3.3 V rail dips with a scope.
- **Fixes:** better supply and decoupling; decode the backtrace (ESP exception decoder); bounds checks.
- **Verify:** 24 h without a reset; the uptime in the packet (bytes 8–11) keeps increasing.

### T19. Battery life is shorter than expected
- **Causes:** the CPU never sleeps; continuous I2C polling; the LEDs (40 mA pulsed, about 3.3 mA average for both); the dev board's USB chip, LED and regulator quiescent current; BLE parameters; a 9 V battery through the board's linear regulator (wastes about 45% as heat: use a buck converter).
- **Measure:** the current profile per state (advertising, connected) with a shunt and oscilloscope or a power profiler.
- **Fixes:** see `07` D36 (interrupts + sleep, less polling, lower clock, longer connection interval, a bare module, an nRF52).
- **Verify:** the measured average current × battery capacity gives the predicted life; then a real discharge test.
