#!/usr/bin/env python3
"""
writes Study_Guide/11_FLASHCARDS.md and Study_Guide/12_FLASHCARDS.csv from one list,
so the markdown deck and the Anki import always match

usage: python3 Study_Guide/tools/make_flashcards.py
the CSV has three columns (front, back, tags) and Anki header lines for comma separation
"""
import csv                        #library to write the CSV safely
import pathlib                    #library for file paths

HERE = pathlib.Path(__file__).resolve().parent
GUIDE = HERE.parent

#every card: (topic, front, back)
CARDS = [
  ("system", "What three components make up the HealthWatch hardware?", "ESP32 NodeMCU-32S (processing, BLE), MPU6050 (accelerometer + gyro), MAX30102 (red/IR PPG)."),
  ("system", "What does `loop()` do every pass?", "IMU read if due (10 ms) + steps + motion check -> PPG retry if missing -> drain PPG FIFO (heart, oxygen, count values) -> overflow reset -> once a second: most common values, send, diagnostics, keep advertising -> delay(1)."),
  ("system", "Where is all signal processing done?", "On the ESP32. The phone only decodes, holds, stores and displays."),
  ("system", "What is the BLE packet rate and size?", "Two 20-byte notifications (snapshot + diagnostics) once a second = 40 B/s."),
  ("system", "What value of heart rate is sent each second?", "The most common rounded value of that second (the mode), from one count per PPG sample."),
  ("system", "What is the firmware's flash and RAM use?", "607,116 B flash (46% of 1.25 MB app partition); 44,892 B global RAM (13%)."),
  ("system", "Does the firmware print anything over USB?", "No. replay/debug_firmware.py flashes a temporary copy that streams raw samples, then restores the normal one."),
  ("system", "What is the single most important limitation?", "No validation against reference devices (no chest strap or reference oximeter; one hand-counted walk)."),
  ("hardware", "ESP32 CPU?", "2 x Xtensa LX6, up to 240 MHz, single-precision FPU (datasheet)."),
  ("hardware", "ESP32 SRAM?", "520 KB (datasheet); 4 MB external flash on this module."),
  ("hardware", "Which ESP32 resources are unused?", "Wi-Fi, ADC, DAC, SPI (except flash), UART (except the debug copy), direct timers, project interrupts, sleep modes."),
  ("hardware", "Which pins are SDA and SCL?", "SDA GPIO 21, SCL GPIO 22."),
  ("hardware", "Why not an Arduino Uno?", "2 KB RAM (the step history alone is 6.2 KB), no FPU, 16 MHz, no radio."),
  ("hardware", "Better MCU for a real wearable?", "An nRF52-class BLE SoC (low power, Cortex-M4F with FPU)."),
  ("hardware", "How to power it from a 9 V Li-ion battery?", "A buck converter to 5 V on VIN; the board's linear regulator would burn the difference as heat."),
  ("mpu6050", "MPU6050 I2C address?", "0x68 (AD0 low); 0x69 if AD0 high."),
  ("mpu6050", "Accelerometer range and sensitivity used?", "+/-4 g, 8192 LSB/g (ACCEL_CONFIG 0x1C = 0x08)."),
  ("mpu6050", "Gyroscope range and sensitivity used?", "+/-500 deg/s, 65.5 LSB/(deg/s) (GYRO_CONFIG 0x1B = 0x08)."),
  ("mpu6050", "What do registers 0x1A = 0x03 and 0x19 = 0x09 do?", "DLPF 44 Hz (accel) / 42 Hz (gyro) with 1 kHz internal rate; divider 9 -> 1000/(1+9) = 100 Hz."),
  ("mpu6050", "What does 0x6B = 0x01 do?", "Wakes the chip (clears SLEEP) and selects the X-gyro PLL clock."),
  ("mpu6050", "How many bytes does IMU::read request and from where?", "14 bytes from 0x3B: accel XYZ, temperature, gyro XYZ (2 bytes each)."),
  ("mpu6050", "How does a MEMS accelerometer sense acceleration?", "Proof mass on springs; displacement changes the capacitance of comb fingers."),
  ("mpu6050", "How does a MEMS gyro sense rotation?", "Coriolis force on a vibrating proof mass, F = -2m(Omega x v), sensed capacitively."),
  ("mpu6050", "Why does an accelerometer read 1 g at rest?", "It measures specific force: the support holds the proof mass against gravity. This board reads about 1.08 g (uncalibrated)."),
  ("mpu6050", "What is the gyroscope used for?", "Its magnitude: the step counter needs an average of 25 deg/s (wrist swinging), and the motion flag uses 40 deg/s."),
  ("mpu6050", "Convert raw 4096 at +/-4 g.", "4096 / 8192 = 0.5 g."),
  ("mpu6050", "Convert raw 655 at +/-500 deg/s.", "655 / 65.5 = 10.0 deg/s."),
  ("mpu6050", "Is the IMU calibrated?", "No offsets or scale correction; a still board shows about -4 to +3 deg/s gyro bias and 1.08 g."),
  ("max30102", "MAX30102 I2C address and part ID?", "0x57; register 0xFF reads 0x15."),
  ("max30102", "What does SPO2_CONFIG = 0x67 mean?", "ADC range 16384 nA, 100 samples/s, 411 us pulse width = 18-bit."),
  ("max30102", "LED current used?", "0xC8 = 200 x 0.2 mA = 40 mA per LED."),
  ("max30102", "Why 40 mA?", "At 8.8 mA a standing wrist's pulse was noise-sized (rate 61 vs 108 counted). 40 mA with the 16384 nA range doubled the pulse and cut the noise to 1.5-2 counts."),
  ("max30102", "Why the 16384 nA range?", "So 40 mA doesn't saturate: skin reads 140,000-190,000 of 262,143."),
  ("max30102", "FIFO depth and sample size in SpO2 mode?", "32 samples; 6 bytes each (3 red, 3 IR)."),
  ("max30102", "Why is FIFO rollover disabled?", "So a full FIFO stops and counts overflows (detectable) instead of silently overwriting."),
  ("max30102", "available() formula?", "(write_pointer - read_pointer) & 0x1F, after checking the overflow counter."),
  ("max30102", "Why check OVF_COUNTER before the pointers?", "A full FIFO has write = read, which looks empty."),
  ("max30102", "How is an 18-bit sample assembled?", "((b0 << 16) | (b1 << 8) | b2) & 0x3FFFF."),
  ("max30102", "ADC LSB at 16384 nA, 18 bits?", "About 62.5 pA."),
  ("max30102", "What if the sensor doesn't answer at power-up?", "The sketch retries ppg.init() every 2 s (PPG_RETRY_MS)."),
  ("max30102", "Does the MAX30102 have a green LED?", "No, only red and IR (the MAX30101 adds green)."),
  ("physics", "What is PPG?", "Optical measurement of blood-volume changes: each heartbeat adds arterial blood, absorbing more light."),
  ("physics", "PPG AC and DC?", "DC: tissue + non-pulsatile blood (steady); AC: pulsatile arterial blood (well under 1% at the wrist)."),
  ("physics", "Measured wrist vs finger AC/DC (IR)?", "About 0.056% strapped wrist vs 0.32% fingertip (old LED setting)."),
  ("physics", "Why is a beat a dip in the IR signal?", "More blood in the light path absorbs more light, so less returns to the photodiode."),
  ("physics", "Why do watches use green light?", "Strong shallow absorption: bigger superficial pulse, less motion artifact."),
  ("physics", "Why red and IR for SpO2?", "Hb absorbs more red; HbO2 slightly more IR; their pulse ratio depends on saturation."),
  ("physics", "Beer-Lambert law?", "I = I0 exp(-epsilon c d)."),
  ("physics", "Why is the wrist harder than the finger?", "Lower perfusion, tendon/bone motion, pressure drift 3-10x the pulse, light leaks, arm swing in the heart band; standing shrinks the pulse further."),
  ("i2c", "I2C wires?", "SDA (data) and SCL (clock), open-drain with pull-up resistors."),
  ("i2c", "START and STOP conditions?", "START: SDA falls while SCL high. STOP: SDA rises while SCL high."),
  ("i2c", "What is ACK?", "The receiver pulls SDA low on the 9th clock after a byte."),
  ("i2c", "Repeated start in code?", "Wire.endTransmission(false) before requestFrom: keeps the bus and register pointer."),
  ("i2c", "Can both sensors talk at once?", "No: one bus, one controller, sequential transactions."),
  ("i2c", "Time for IMU::read at 400 kHz?", "About 0.39 ms (17 bytes x 9 bits + S/Sr/P at 2.5 us per bit)."),
  ("i2c", "Time for MAX30102::available()?", "About 0.29 ms (3 register reads), done on every loop pass."),
  ("i2c", "Why I2C, not SPI/UART?", "Both sensors offer it (MAX30102 only I2C); two shared wires; ~2 kB/s data is tiny."),
  ("ble", "GAP roles in the project?", "ESP32 = peripheral (advertises); iPhone = central (scans, connects)."),
  ("ble", "GATT roles?", "ESP32 = server (holds the characteristics); iPhone = client."),
  ("ble", "Service and characteristic UUIDs?", "Service f0a1c001-...; snapshot f0a1c002-...; diagnostics f0a1c003-... (both READ | NOTIFY)."),
  ("ble", "Why is the packet exactly 20 bytes?", "Default ATT_MTU 23 minus 3 bytes of notification header."),
  ("ble", "Notification vs indication?", "Notification: no application-level confirmation; indication: confirmed by the client."),
  ("ble", "What is the CCCD?", "Descriptor 0x2902 the client writes to enable notifications (NimBLE adds it)."),
  ("ble", "BLE byte order?", "Little-endian on both sides."),
  ("ble", "Packet byte 1?", "Flags: bit0 IMU, bit1 PPG, bit2 HR valid, bit3 contact, bit4 SpO2 valid."),
  ("ble", "Packet bytes 18 and 19?", "Heart rate bpm (0 if invalid), SpO2 % (0 if invalid): the most common values of the second."),
  ("ble", "What is in the diagnostics packet?", "Version, reason code, last gap, valid, uptime, and floats: IR baseline, amplitude, beat strength."),
  ("ble", "What does keep_advertising() do?", "Once a second: if no phone is connected and the watch isn't advertising for two checks in a row, start advertising again."),
  ("ble", "On-air size of one notification?", "37 bytes (~296 us at 1 Mbit/s): fits one link-layer packet."),
  ("ble", "Is the link secure?", "No pairing or encryption."),
  ("timing", "Wrap period of micros()?", "2^32 us = 71.6 minutes."),
  ("timing", "Wrap period of millis()?", "About 49.7 days."),
  ("timing", "Wrap-safe deadline test?", "(int32_t)(now - deadline) >= 0."),
  ("timing", "Why add the period to the old deadline instead of to now?", "Keeps a drift-free 10 ms grid (average exactly 100 Hz)."),
  ("timing", "What does the resync do?", "If still late after adding the period, set deadline = now + period (skip missed slots)."),
  ("timing", "Why not delay()?", "It blocks everything and adds processing time to each period, so the rate drifts."),
  ("timing", "Hard or soft real-time?", "Soft: deadlines exist, misses degrade gracefully, no guarantees."),
  ("timing", "Measured MAX30102 sample rate?", "99.58 Hz on an older recording -> reported bpm ~0.4% high."),
  ("timing", "FIFO buffer time?", "32 samples x 10 ms = 320 ms before overflow."),
  ("timing", "Longest job in the loop?", "The once-a-second stride search, about 20 ms (estimated)."),
  ("dsp", "Recursive filter used in the PPG chain?", "First-order IIR EMA: y = y + alpha (x - y)."),
  ("dsp", "EMA transfer function?", "H(z) = alpha / (1 - (1-alpha) z^-1); pole at 1 - alpha."),
  ("dsp", "High-pass from an EMA?", "x - lowpass(x): H = (1-alpha)(1 - z^-1)/(1 - (1-alpha) z^-1); zero at z = 1."),
  ("dsp", "Stability condition?", "0 < alpha < 2 (pole inside unit circle); all project alpha <= 0.18."),
  ("dsp", "Time constant of an EMA?", "About 1/alpha samples."),
  ("dsp", "Approximate cutoff of an EMA?", "f_c ~ alpha f_s / (2 pi)."),
  ("dsp", "Cutoff of alpha 0.02 / 0.045 / 0.18 at 100 Hz?", "0.32 Hz / 0.73 Hz / 3.17 Hz (exact)."),
  ("dsp", "Rolling average?", "Mean of the last 10 samples (FIR); zeros at 10, 20 ... 50 Hz; 4 Hz x 0.76, 1.33 Hz x 0.97."),
  ("dsp", "Why 10 samples in the rolling average?", "Chosen live: 5 let the 4 Hz ripple back, 25 slowed recovery after movement, 50 cancelled the pulse (zero at 2 Hz)."),
  ("dsp", "HR chain order and peak?", "IIR part 4th order (triple zero at DC) + 10-tap average; peak 0.66 at 1.74 Hz; -3 dB 0.81-3.71 Hz."),
  ("dsp", "0.5 Hz drift gain with/without extra stages?", "0.25 with vs 0.82 without."),
  ("dsp", "HR chain gain at 40 bpm?", "About 0.38: slow heart rates are weakened."),
  ("dsp", "Does filter delay bias the bpm?", "No: every beat is delayed equally, so the gaps are unchanged."),
  ("dsp", "FIR or IIR?", "Both: four IIR stages and one FIR moving average. No FFT, no Butterworth."),
  ("dsp", "Nyquist frequency at 100 Hz?", "50 Hz."),
  ("dsp", "Quantization noise RMS?", "Delta / sqrt(12): ~0.29 counts PPG, ~0.035 mg accel."),
  ("steps", "Step method?", "Once a second: autocorrelation of the last 3 s of acceleration (3 axes) for strides of 0.8-2.2 s; walking -> 200/stride steps per second."),
  ("steps", "Why the stride and not the step?", "Each wrist step makes 2-3 uneven bumps; the arm swing repeats cleanly once per stride (2 steps)."),
  ("steps", "Old method's result on the real walk?", "Peak counting: 22 of 88 steps; taps were counted."),
  ("steps", "New method's result?", "86 of 88 on the recorded walk; 0 for taps; 0 sitting."),
  ("steps", "Three walking conditions?", "Correlation >= 0.15; average rotation >= 25 deg/s; stride within 15% of the previous second's."),
  ("steps", "How are taps rejected?", "Rotation: taps 10-17 deg/s, walking 35-110; the limit is 25."),
  ("steps", "Twice-the-lag check?", "If correlation(2 x lag) >= best - 0.1, the stride is 2 x lag (fixed double counting: 93 -> 86)."),
  ("steps", "MIN_LAG and MAX_LAG?", "80 (0.8 s, 150 spm) and 220 (2.2 s, 55 spm); 60 found single steps."),
  ("steps", "Held steps?", "Swinging seconds that fail the rhythm keep 200/lag steps for up to 3 s; added if walking is confirmed (72 -> 86-87 of 88)."),
  ("steps", "Cadence formula?", "12000 / stride in samples (128 -> 93.8 spm)."),
  ("steps", "History length and why?", "520 samples per axis = 300 window + 220 longest stride; no search for the first 5.2 s."),
  ("steps", "What isn't counted?", "Walks under ~5-7 s, walking without arm swing, running (stride < 0.8 s)."),
  ("heart", "HR method?", "Filter, average 10 samples, find beats as dips, rate = 6000 / median of the last 5 gaps."),
  ("heart", "Beat test?", "The sample 0.2 s ago is the lowest of 41 samples, at least 0.8 x RMS amplitude deep, at least 40 samples after the last beat."),
  ("heart", "Gaps kept?", "40-150 samples (150-40 bpm)."),
  ("heart", "bpm from gaps?", "6000 / median gap (60 x 100 Hz / gap)."),
  ("heart", "10 bpm rule?", "While valid, a gap more than 10 bpm from the shown rate is ignored; 3 ignored gaps that agree replace the stored gaps."),
  ("heart", "Before the first value?", "3 gaps, all within 10 bpm of their median; else keep only the newest."),
  ("heart", "Contact rule?", "sample_number >= 200 and IR_baseline > 5000 counts."),
  ("heart", "Amplitude rule?", "RMS of the averaged signal (energy alpha 0.01) >= 12 counts; no-pulse noise reached 5.8."),
  ("heart", "Clipping test?", "ir == 0 or ir >= 0x3FFF0 -> reset()."),
  ("heart", "Hold time?", "10 s (1000 samples) without a new gap, then forget_beats(): valid = false."),
  ("heart", "Smoothing of the rate?", "None besides the median; the phone gets the most common value of each second."),
  ("heart", "First reading after contact?", "About 4 beats (3 agreeing gaps); 5.6 s in the sitting recording."),
  ("heart", "Sitting-wrist replay result?", "Valid 81% of the time, 84.5-85.7 bpm; no reference."),
  ("heart", "Known false-reading risk?", "At the old dim LED setting, recordings without a pulse gave 120-130 bpm (4 Hz ripple); at 40 mA a no-pulse object gives 0."),
  ("heart", "Motion pause?", "PAUSE_WHEN_MOVING exists (0.15 g / 40 deg/s / 1.5 s) but is off: measuring through movement recovered faster."),
  ("heart", "Rate resolution at gap 70?", "About 1.2 bpm (6000/(70 x 71))."),
  ("spo2", "SpO2 formula?", "R = (sqrt(P_red)/dc_red)/(sqrt(P_ir)/dc_ir); SpO2 = min(107 - 25R, 100)."),
  ("spo2", "Why 107 and not 110?", "The textbook line read 99-100%; shifted so the live resting ratio (middle 0.396) reads 97%. Not a calibration."),
  ("spo2", "Accepted ratio range?", "0.2 to 1.4 (0.4 rejected 82% of real ratios)."),
  ("spo2", "When is SpO2 estimated?", "Every 25 samples (4 per second) after a 4 s warm-up, only while heart.valid."),
  ("spo2", "SpO2 smoothing?", "0.9 old + 0.1 new per estimate (about 0.7/0.3 per second)."),
  ("spo2", "Why do the filters cancel in the ratio?", "Red and IR pass through identical filters, so the gain multiplies both AC values equally."),
  ("code", "Why the f suffix (0.02f)?", "Keeps arithmetic in single precision on the FPU; double is software."),
  ("code", "Why (int16_t) on IMU bytes?", "Two's complement: 0xE000 -> -8192."),
  ("code", "Why are algorithm classes hardware-free?", "So the exact firmware code compiles on a PC (replay and dump tools)."),
  ("code", "Dynamic memory in project code?", "None: global objects and fixed arrays."),
  ("code", "Object sizes?", "Steps ~6.3 KB, HeartRate ~290 B, SpO2 ~160 B; sketch counts 714 B."),
  ("code", "Only inheritance in the project?", "Bluetooth::ServerCallbacks : NimBLEServerCallbacks (onConnect/onDisconnect)."),
  ("code", "How does most_common_reading work?", "Finds the index with the highest count (strict >, lower wins ties), clears all counts, returns false if none."),
  ("app", "App stack?", "Swift, SwiftUI, CoreBluetooth, Charts, Codable JSON; iOS 17."),
  ("app", "How does decode reject bad packets?", "Length must be 20, version 1, valid activity/quality enums."),
  ("app", "Main screen?", "Connect bar, steps today, heart rate and SpO2 with last-hour graphs; held values in grey with 'Last at ...'."),
  ("app", "History?", "Per-minute sums/counts/min/max for 30 days (vitals.json); Day/Week/Month views; CSV export."),
  ("app", "Daily steps rule?", "Sum of positive since-boot differences between records of the same watch today, plus the live packet."),
  ("app", "Auto-reconnect?", "Yes: connect is called again on disconnect unless the user tapped Disconnect; the request never times out."),
  ("validation", "Accuracy vs precision?", "Accuracy: closeness to truth (bias). Precision: repeatability (spread)."),
  ("validation", "MAE and RMSE?", "MAE = mean |error|; RMSE = sqrt(mean error^2)."),
  ("validation", "Precision and recall?", "TP/(TP+FP) and TP/(TP+FN)."),
  ("validation", "HR reference for validation?", "Chest strap / ECG, compared with MAE and Bland-Altman."),
  ("validation", "Step count error on the recorded walk?", "(86 - 88) / 88 = -2.3%."),
  ("power", "Average LED current per LED?", "40 mA x 411 us x 100/s = about 1.6 mA (3.3 mA both)."),
  ("power", "Battery life formula?", "t = C x eta / I_avg (I_avg not measured for this project)."),
]


def main():
  #markdown deck grouped by topic
  lines = ["# 11. Flashcards", "",
           f"{len(CARDS)} cards. Cover the right column and answer aloud. The same cards are in `12_FLASHCARDS.csv` for Anki (File > Import, comma separated, fields Front, Back, Tags).",
           "",
           "Generated by `tools/make_flashcards.py`; edit the list there, not this file.", ""]
  topic = None
  for number, (card_topic, front, back) in enumerate(CARDS, 1):
    if card_topic != topic:
      topic = card_topic
      lines += ["", f"## {topic.upper()}", "", "| # | Question | Answer |", "|---|---|---|"]
    #a | inside a cell would end the table cell, so escape it
    front_cell = front.replace("|", "\\|")
    back_cell = back.replace("|", "\\|")
    lines.append(f"| {number} | {front_cell} | {back_cell} |")
  (GUIDE / "11_FLASHCARDS.md").write_text("\n".join(lines) + "\n")

  #anki CSV: header lines tell anki the separator and which column holds the tags
  with open(GUIDE / "12_FLASHCARDS.csv", "w", newline="", encoding="utf-8") as csv_file:
    csv_file.write("#separator:comma\n#html:false\n#tags column:3\n")
    writer = csv.writer(csv_file)
    for card_topic, front, back in CARDS:
      writer.writerow([front, back, f"healthwatch {card_topic}"])
  print("wrote", len(CARDS), "cards")


if __name__ == "__main__":
  main()
