#!/usr/bin/env python3
"""
makes every picture used by the Study_Guide documents and puts it in Study_Guide/images

it copies the figures already made for docs/CODE_GUIDE.md and draws the extra ones
the study guide needs (block diagram, I2C and BLE sequences, class and state diagrams,
filter step, pole-zero and Bode plots, and the spectrum of a real PPG recording)

usage: python3 Study_Guide/tools/make_study_figures.py   (needs matplotlib and numpy)
the PPG spectrum needs ~/Downloads/ppg-wrist-strapped-led44.csv (or set TRACE_DIR)
"""
import os                         #library for environment settings
import pathlib                    #library for file paths
import shutil                     #library to copy the existing figures
import sys                        #library to find docs/tools

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parent.parent
IMAGES = HERE.parent / "images"
sys.path.insert(0, str(REPO / "docs" / "tools"))

import numpy as np                #library for the filter math
from figlib import *              #shared style and drawing helpers  # noqa: F401,F403

#figures made by docs/tools that the study guide reuses as they are
COPIED = ["architecture", "loop_timeline", "imu_burst", "fifo", "adc_bytes", "ble_packet", "ios_flow",
          "hr_flow", "steps_flow", "spo2_flow", "hr_filter_response", "hr_stages", "hr_beats",
          "hr_timeline", "steps_stride", "steps_walk", "spo2_formula", "spo2_timeline", "ios_steps_total"]

#figures of an earlier version that are no longer made, deleted from images/ so they cannot be used by mistake
RETIRED = ["hr_overlay", "hr_scores", "hr_ablation", "steps_filter_response", "steps_rejections", "steps_threshold"]

SAMPLE_RATE_HZ = 100.0
TRACE_DIR = pathlib.Path(os.environ.get("TRACE_DIR", pathlib.Path.home() / "Documents" / "HealthWatch-traces"))


def save_here(fig, name):
  #write into Study_Guide/images instead of docs/figures
  IMAGES.mkdir(parents=True, exist_ok=True)
  fig.savefig(IMAGES / f"{name}.svg", bbox_inches="tight")

  #optional PNG copy for a quick look
  if os.environ.get("STUDY_PNG_DIR"):
    pathlib.Path(os.environ["STUDY_PNG_DIR"]).mkdir(parents=True, exist_ok=True)
    fig.savefig(pathlib.Path(os.environ["STUDY_PNG_DIR"]) / f"{name}.png", dpi=70, bbox_inches="tight")
  plt.close(fig)
  print("wrote", name)


def lowpass(alpha, f):
  #y[n] = y[n-1] + alpha (x[n] - y[n-1])  ->  H(z) = alpha / (1 - (1 - alpha) z^-1)
  z1 = np.exp(-1j * 2 * np.pi * f / SAMPLE_RATE_HZ)
  return alpha / (1 - (1 - alpha) * z1)


def highpass(alpha, f):
  #x[n] minus its lowpass
  return 1 - lowpass(alpha, f)


def fig_system_block():
  fig, ax = canvas(13, 8.4, 160, 104)
  layers = [(97, "physical world"), (79, "sensors (I2C peripherals)"), (67, "ESP32 firmware, one loop()"),
            (35, "radio"), (14, "iPhone app")]
  for y, text in layers:
    label(ax, 1, y, text, fs=8.5, color=MUTED, style="italic")
  box(ax, 45, 97, 34, 8, "wrist motion\n(gravity + arm swing + turning)", PALE_GRAY, MUTED)
  box(ax, 110, 97, 40, 8, "blood volume under the skin\n(heartbeat, oxygen in red vs IR)", PALE_GRAY, MUTED)
  box(ax, 45, 79, 34, 10, "MPU6050 @ 0x68\naccel +/-4 g, gyro +/-500 dps\n100 Hz, DLPF 44 Hz", PALE_BLUE, BLUE)
  box(ax, 110, 79, 40, 10, "MAX30102 @ 0x57\nred + IR LEDs 40 mA, 16384 nA range\n18-bit, 100 samples/s, 32-sample FIFO", PALE_BLUE, BLUE)
  arrow(ax, (45, 93), (45, 84))
  arrow(ax, (110, 93), (110, 84))
  ax.plot([20, 140], [70.5, 70.5], color=MUTED, lw=2)
  label(ax, 142, 70.5, "I2C bus 400 kHz\nSDA 21 / SCL 22", fs=7.5, color=MUTED)
  arrow(ax, (45, 74), (45, 71))
  arrow(ax, (110, 74), (110, 71))
  box(ax, 22, 60, 26, 9, "IMU::read()\nevery 10 ms (micros)", PALE_BLUE, BLUE, fs=8)
  box(ax, 22, 46, 26, 9, "Steps::update(a, g)\nstride rhythm, 1 per s", PALE_GREEN, GREEN, fs=8)
  box(ax, 64, 60, 32, 9, "MAX30102::available() + read()\ndrain the FIFO", PALE_BLUE, BLUE, fs=8)
  box(ax, 56, 46, 26, 9, "HeartRate::update(ir)\nbeats, median gap", PALE_GREEN, GREEN, fs=8)
  box(ax, 88, 46, 26, 9, "SpO2::update(red, ir,\nheart.valid): 4 per s", PALE_GREEN, GREEN, fs=8)
  box(ax, 125, 60, 30, 9, "most_common_reading()\nbpm and SpO2 of each second", PALE_ORANGE, ORANGE, fs=8)
  box(ax, 125, 46, 30, 9, "Bluetooth::send() 1 per s\n+ send_diagnostics()", PALE_PURPLE, PURPLE, fs=8)
  arrow(ax, (22, 70), (22, 64.5))
  arrow(ax, (64, 70), (64, 64.5))
  arrow(ax, (22, 55.5), (22, 50.5))
  arrow(ax, (60, 55.5), (57, 50.5))
  arrow(ax, (70, 55.5), (86, 50.5))
  arrow(ax, (69, 46), (75, 46), "valid", label_offset=(0, 1.8), fs=7)
  arrow(ax, (101, 48.5), (110, 58))
  arrow(ax, (125, 55.5), (125, 50.5))
  arrow(ax, (35, 46), (40, 40), color=MUTED)
  ax.plot([40, 110], [40, 40], color=MUTED, lw=1.3)
  arrow(ax, (110, 40), (112, 44), color=MUTED)
  label(ax, 70, 38, "steps go straight into the packet", fs=6.8, color=MUTED, ha="center")
  box(ax, 125, 35, 30, 7, "BLE notify (NimBLE)\nservice f0a1c001..., snapshot c002, diagnostics c003", PALE_PURPLE, PURPLE, fs=6.8)
  arrow(ax, (125, 41.5), (125, 38.5))
  box(ax, 125, 22, 30, 8, "BluetoothManager\nscan, connect, keep reconnecting", PALE_GOLD, GOLD, fs=8)
  box(ax, 88, 22, 28, 8, "WatchSnapshot.decode\n20 bytes -> values", PALE_GOLD, GOLD, fs=8)
  box(ax, 52, 22, 28, 8, "HistoryStore\nrecords + vitals per minute", PALE_GOLD, GOLD, fs=8)
  box(ax, 52, 8, 60, 8, "ContentView: steps today, heart rate and SpO2 (held between readings)\nwith last-hour graphs; HistoryView: day / week / month, CSV export", PALE_GOLD, GOLD, fs=7.6)
  arrow(ax, (125, 31.5), (125, 26))
  arrow(ax, (110, 22), (102, 22))
  arrow(ax, (74, 22), (66, 22))
  arrow(ax, (88, 18), (70, 12))
  arrow(ax, (52, 18), (52, 12))
  label(ax, 1, 2, "all firmware boxes run in one thread (Arduino loop()); the firmware has no Serial output; the phone does no signal processing, only decoding, storage and display", fs=7.6, color=MUTED, style="italic")
  save_here(fig, "system_block")


def fig_i2c_transactions():
  fig, ax = canvas(13, 6.2, 160, 62)

  def frame(x, y, w, text, fc):
    box(ax, x + w / 2, y, w - 0.4, 6, text, fc, MUTED, fs=7.2, rounded=False)
    return x + w

  label(ax, 1, 58, "A.  write_register(0x6B, 0x01) on the MPU6050  (IMU::init, wake up)", fs=9.5, bold=True)
  x = 2
  for w, text, fc in [(5, "S", PALE_GOLD), (20, "address 0x68 + W (0)", PALE_BLUE), (5, "ACK", PALE_GREEN),
                      (20, "register 0x6B", PALE_PURPLE), (5, "ACK", PALE_GREEN), (20, "data 0x01", PALE_ORANGE),
                      (5, "ACK", PALE_GREEN), (5, "P", PALE_GOLD)]:
    x = frame(x, 50, w, text, fc)
  label(ax, x + 2, 50, "3 bytes x 9 clocks + start/stop\n~29 SCL periods = ~73 us at 400 kHz", fs=8, color=MUTED)

  label(ax, 1, 40, "B.  IMU::read(): register pointer write, repeated start, 14-byte burst read", fs=9.5, bold=True)
  x = 2
  for w, text, fc in [(5, "S", PALE_GOLD), (17, "0x68 + W", PALE_BLUE), (5, "ACK", PALE_GREEN),
                      (17, "register 0x3B", PALE_PURPLE), (5, "ACK", PALE_GREEN), (6, "Sr", PALE_GOLD),
                      (17, "0x68 + R (1)", PALE_BLUE), (5, "ACK", PALE_GREEN), (26, "14 data bytes from the sensor", PALE_ORANGE),
                      (21, "ACK x13, NACK on last", PALE_GREEN), (5, "P", PALE_GOLD)]:
    x = frame(x, 32, w, text, fc)
  label(ax, 2, 24, "endTransmission(false) sends Sr instead of P, so the sensor keeps the register pointer 0x3B.   17 bytes x 9 clocks + S, Sr, P = ~156 SCL periods = ~390 us",
        fs=8, color=MUTED)

  label(ax, 1, 16, "C.  Who drives the wires", fs=9.5, bold=True)
  label(ax, 2, 10, "controller (ESP32) drives: S, Sr, P, address, register number, data on writes, ACK/NACK on reads, and every SCL clock edge", fs=8.3)
  label(ax, 2, 6, "peripheral (sensor) drives: ACK after each byte it receives, and the data bytes on reads.   Lines are open-drain with pull-up resistors:", fs=8.3)
  label(ax, 2, 2, "anyone can pull a line low, nobody drives it high, so a missing device simply leaves SDA high during ACK = NACK (endTransmission() != 0)", fs=8.3)
  save_here(fig, "i2c_transactions")


def fig_ble_sequence():
  fig, ax = canvas(12, 8.0, 120, 80)
  ax.plot([25, 25], [4, 72], color=MUTED, lw=1, ls="--")
  ax.plot([95, 95], [4, 72], color=MUTED, lw=1, ls="--")
  box(ax, 25, 75, 30, 6, "ESP32 (peripheral, GATT server)\nBluetooth.cpp / NimBLE", PALE_PURPLE, PURPLE, fs=8)
  box(ax, 95, 75, 30, 6, "iPhone (central, GATT client)\nBluetoothManager.swift", PALE_GOLD, GOLD, fs=8)
  steps_ = [
    (66, "->", "advertising: service UUID f0a1c001..., name in the scan response  (advertising->start())"),
    (60, "<-", "scanForPeripherals(withServices: [service]) finds it; user taps; connect()"),
    (54, "<-", "connection request  ->  onConnect(): phone_connected = true"),
    (48, "<-", "discoverServices([service])  ->  discoverCharacteristics([snapshot, diagnostics])"),
    (42, "<-", "setNotifyValue(true) on both: writes the CCCD (descriptor 0x2902) to enable notifications"),
    (36, "<-", "readValue(): one ATT read of each so the screen fills at once"),
    (30, "->", "every 1000 ms: snapshot notify (20 bytes) + diagnostics notify (20 bytes)"),
    (24, "->", "notify ... (no acknowledgement; a lost notification is just a gap in sequence_number)"),
    (16, "x", "link lost: onDisconnect(); advertising restarts (and keep_advertising() checks every second)"),
    (9, "x", "phone: didDisconnectPeripheral: snapshot = nil, held values kept; connect() again, waits until the watch is back"),
  ]
  for y, direction, text in steps_:
    if direction == "->":
      arrow(ax, (25, y), (95, y), color=PURPLE)
    elif direction == "<-":
      arrow(ax, (95, y), (25, y), color=GOLD)
    else:
      ax.plot([25, 95], [y, y], color=RED, lw=1, ls=":")
    ax.text(60, y + 1.5, text, ha="center", fontsize=7.4, color=INK)
  save_here(fig, "ble_sequence")


def fig_class_diagram():
  fig, ax = canvas(13, 8.6, 160, 106)

  def cls(cx, cy, w, h, name, fields, methods, fc):
    box(ax, cx, cy + h / 2 - 2.5, w, 5, name, fc, MUTED, fs=8.5, bold=True, rounded=False)
    box(ax, cx, cy, w, h - 5, fields + "\n" + "-" * 30 + "\n" + methods, "white", MUTED, fs=6.6, rounded=False, ha="left")

  cls(80, 94, 56, 18, "HealthWatch.ino (globals)", "imu, ppg, steps, heart, oxygen, ble\nimu_present, ppg_present, heart_rate_counts[256], oxygen_counts[101]\nnext_imu_time_us, next_ble_time_ms, next_ppg_retry_ms, last_motion_time_ms",
      "setup(), loop(), most_common_reading()", PALE_GRAY)
  cls(18, 60, 32, 26, "IMU", "- sensor_present: bool\n+ ax, ay, az: float (g)\n+ gx, gy, gz: float (dps)", "+ init(): bool\n+ read(): bool\n- write_register(reg, value): bool", PALE_BLUE)
  cls(55, 60, 34, 26, "MAX30102", "- sensor_present: bool\n+ red, ir: uint32_t\n+ overflows: uint32_t", "+ init(): bool\n+ available(): uint8_t\n+ read(): bool\n- write/read_register", PALE_BLUE)
  cls(96, 60, 36, 26, "Steps", "- ax/ay/az_history[520]\n- rotation_sum, last_lag\n- step_credit, held_steps\n+ count, walking, cadence", "+ reset()\n+ update(ax, ay, az, gx, gy, gz)\n- correlation(lag): float", PALE_GREEN)
  cls(138, 60, 40, 26, "HeartRate", "- filters, average_history[10]\n- beat_window[41], beat_gaps[5]\n- ignored_gaps[3], last_beat_sample\n+ bpm, valid, contact, amplitude", "+ reset()\n+ update(ir, wrist_moving)\n- find_beat(), store_gap()\n- median_gap(), forget_beats()", PALE_GREEN)
  cls(50, 20, 44, 26, "SpO2", "- red/IR filters + average_history[10]\n- red/IR_pulse_energy\n- samples_since_motion, ..._estimate\n+ percent, valid, ratio", "+ reset()\n+ update(red, ir, pulse_valid, wrist_moving)\n- filter(signal, baseline&, ..., history*)", PALE_GREEN)
  cls(122, 20, 48, 26, "Bluetooth", "- phone_connected, sequence_number\n- snapshot, diagnostics: NimBLECharacteristic*\n- callbacks, silent_checks", "+ init(name)\n+ send(steps, cadence, walking, ...)\n+ send_diagnostics(heart), keep_advertising()\n(ServerCallbacks : NimBLEServerCallbacks)", PALE_PURPLE)

  #one bus under the sketch, then a drop to each class
  ax.plot([80, 80], [85, 78], color=MUTED, lw=1)
  ax.plot([18, 138], [78, 78], color=MUTED, lw=1)
  for x in (18, 55, 96, 138):
    arrow(ax, (x, 78), (x, 73), color=MUTED, lw=1)
  for x_gap, x_class in ((36, 50), (116, 122)):
    ax.plot([x_gap, x_gap], [78, 37], color=MUTED, lw=1)
    arrow(ax, (x_gap, 37), (x_class, 33), color=MUTED, lw=1)
  label(ax, 2, 101, "the sketch owns one global object of each class (composition).\nno class knows about another: loop() passes the values between them", fs=7.5, color=MUTED)
  label(ax, 1, 3, "+ public   - private.   The only inheritance is Bluetooth::ServerCallbacks deriving from NimBLE's NimBLEServerCallbacks.", fs=8, color=MUTED)
  save_here(fig, "class_diagram")


def fig_steps_state():
  fig, ax = canvas(12, 6.0, 120, 60)
  box(ax, 16, 36, 26, 12, "FILLING\nhistory < 520 samples\nno search yet", PALE_GRAY, MUTED, fs=8)
  box(ax, 60, 36, 28, 12, "NOT WALKING\nsearch once a second\nno steps added", PALE_GOLD, GOLD, fs=8)
  box(ax, 104, 36, 26, 12, "WALKING\neach second:\ncount += 200 / stride", PALE_GREEN, GREEN, fs=8)
  box(ax, 60, 12, 28, 10, "HOLDING\nwrist swinging, rhythm unclear\nsteps kept up to 3 s", PALE_ORANGE, ORANGE, fs=7.6)
  arrow(ax, (29, 36), (46, 36), "5.2 s of data", label_offset=(0, 2))
  arrow(ax, (74, 38), (91, 38), "score >= 0.15, rotation >= 25,\nstride agrees", label_offset=(0, 3.4))
  arrow(ax, (91, 33), (74, 33), "any check fails", label_offset=(0, -2.4), color=ORANGE)
  arrow(ax, (95, 30), (70, 17), "fails, wrist still swinging", label_offset=(9, 0), color=ORANGE, fs=7.3)
  arrow(ax, (74, 12), (104, 30), "walking again: held steps added", label_offset=(10, -3), color=GREEN, fs=7.3)
  arrow(ax, (46, 12), (50, 30), "no swinging or 3 s: dropped", label_offset=(-12, -2), color=RED, fs=7.3)
  label(ax, 60, 3, "the stride is two steps: its length (0.8 to 2.2 s) is where the arm movement repeats best; twice that length is used if it scores nearly as well", fs=7.6, color=MUTED, ha="center")
  save_here(fig, "steps_state")


def fig_hr_state():
  fig, ax = canvas(12.5, 6.2, 125, 62)
  box(ax, 14, 44, 24, 11, "RESET / NO CONTACT\nfewer than 200 samples\nor baseline <= 5000", PALE_GRAY, MUTED, fs=7.8)
  box(ax, 48, 44, 26, 11, "COLLECTING\nbeats found, fewer than 3\nagreeing gaps", PALE_BLUE, BLUE, fs=7.8)
  box(ax, 86, 44, 28, 11, "VALID\nbpm = 6000 / median gap\ngaps > 10 bpm off ignored", PALE_GREEN, GREEN, fs=7.8)
  box(ax, 86, 14, 28, 11, "HOLDING\npulse < 12 or wrist moving:\nbpm kept, no beats looked for", PALE_ORANGE, ORANGE, fs=7.8)
  box(ax, 40, 14, 28, 11, "CHANGING\n3 ignored gaps agree:\nstart again from them", PALE_GOLD, GOLD, fs=7.8)
  arrow(ax, (26, 44), (35, 44), "contact", label_offset=(0, 2), fs=7.5)
  arrow(ax, (61, 44), (72, 44), "3 gaps within 10 bpm", label_offset=(0, 2.4), fs=7.5)
  arrow(ax, (84, 38.5), (84, 19.5), "weak or moving", label_offset=(-8, 0), fs=7.5, color=ORANGE)
  arrow(ax, (90, 19.5), (90, 38.5), "beats again", label_offset=(8, 0), fs=7.5, color=GREEN)
  arrow(ax, (72, 40), (54, 19.5), "rate really changed", label_offset=(8, 2), fs=7.5)
  arrow(ax, (54, 19.5), (76, 38.5), "", fs=7.5, color=GREEN)
  label(ax, 1, 3, "from any state: clipped sample -> reset();  no contact -> beats forgotten;  no new gap for 10 s -> valid = false.  SpO2 follows 'valid'.", fs=7.8, color=RED)
  save_here(fig, "hr_state")


def fig_ema_responses():
  n = np.arange(0, 400)
  fig, axs = plt.subplots(1, 2, figsize=(11, 4.0))
  ax = axs[0]
  for alpha, name, color in [(0.18, "pulse_signal smoother (0.18)", GREEN), (0.045, "drift_filter1/2 (0.045)", PURPLE),
                             (0.02, "IR_baseline (0.02)", ORANGE), (0.01, "pulse energy (0.01)", GOLD)]:
    y = 1 - (1 - alpha) ** (n + 1)
    ax.plot(n / SAMPLE_RATE_HZ, y, color=color, lw=1.6, label=f"{name}: tau = {1 / alpha / SAMPLE_RATE_HZ:.2f} s")
  ax.axhline(1 - np.exp(-1), color=GRID, lw=1)
  ax.text(3.95, 0.6, "63%", fontsize=8, color=MUTED, ha="right")
  ax.set_xlabel("seconds after a unit step at the input")
  ax.set_ylabel("low-pass output")
  ax.set_title("A. Step response of y += alpha (x - y)")
  ax.legend(fontsize=7, loc="lower right")
  ax = axs[1]
  for alpha, color in [(0.02, ORANGE), (0.045, PURPLE)]:
    y = (1 - alpha) ** (n + 1)
    ax.plot(n / SAMPLE_RATE_HZ, y, color=color, lw=1.6, label=f"x - lowpass(alpha = {alpha})")
  ax.set_xlim(0, 2)
  ax.set_xlabel("seconds after a unit step at the input")
  ax.set_ylabel("high-pass output")
  ax.set_title("B. High-pass forgets a step: why a baseline jump fades")
  ax.legend(fontsize=8)
  fig.tight_layout()
  save_here(fig, "ema_step_response")


def fig_bode():
  f = np.logspace(np.log10(0.01), np.log10(50), 1000)
  fig, axs = plt.subplots(2, 2, figsize=(11, 6.6), sharex=True)
  for alpha, color in [(0.01, GOLD), (0.02, ORANGE), (0.045, PURPLE), (0.18, GREEN)]:
    h = lowpass(alpha, f)
    axs[0, 0].plot(f, 20 * np.log10(np.abs(h)), color=color, lw=1.4, label=f"alpha {alpha}")
    axs[1, 0].plot(f, np.degrees(np.angle(h)), color=color, lw=1.4)
    if alpha in (0.02, 0.045):
      g = highpass(alpha, f)
      axs[0, 1].plot(f, 20 * np.log10(np.abs(g)), color=color, lw=1.4, label=f"x - lowpass, alpha {alpha}")
      axs[1, 1].plot(f, np.degrees(np.angle(g)), color=color, lw=1.4)
  for ax in axs.flat:
    ax.set_xscale("log")
    ax.axvline(50, color=GRID)
  for ax in axs[0]:
    ax.axhline(-3, color=GRID, lw=1)
    ax.set_ylim(-45, 3)
    ax.set_ylabel("magnitude (dB)")
  for ax in axs[1]:
    ax.set_xlabel("frequency (Hz), fs = 100 Hz, Nyquist 50 Hz")
    ax.set_ylabel("phase (degrees)")
  axs[0, 0].set_title("A. One-pole low-pass  H(z) = a / (1 - (1-a) z^-1)")
  axs[0, 1].set_title("B. High-pass  H(z) = (1-a)(1 - z^-1) / (1 - (1-a) z^-1)")
  axs[0, 0].legend(fontsize=7, loc="lower left")
  axs[0, 1].legend(fontsize=7, loc="lower right")
  fig.tight_layout()
  save_here(fig, "filters_bode")


def fig_pole_zero():
  fig, axs = plt.subplots(1, 2, figsize=(10, 4.8))
  t = np.linspace(0, 2 * np.pi, 400)
  for ax, title, show_zero in [(axs[0], "A. Low-pass y += a (x - y): one pole, zero at the origin", False),
                               (axs[1], "B. High-pass x - lowpass: same pole, zero at z = 1 (DC)", True)]:
    ax.plot(np.cos(t), np.sin(t), color=MUTED, lw=1)
    for alpha, color in [(0.02, ORANGE), (0.045, PURPLE), (0.18, GREEN)]:
      ax.plot(1 - alpha, 0, "x", color=color, ms=9, mew=2, label=f"pole 1 - {alpha} = {1 - alpha:.3f}")
    if show_zero:
      ax.plot(1, 0, "o", mfc="none", color=RED, ms=10, mew=2, label="zero at z = 1")
    else:
      ax.plot(0, 0, "o", mfc="none", color=RED, ms=10, mew=2, label="zero at z = 0")
    ax.set_aspect("equal")
    ax.set_xlim(-1.2, 1.4)
    ax.set_ylim(-1.2, 1.2)
    ax.axhline(0, color=GRID)
    ax.axvline(0, color=GRID)
    ax.set_title(title, fontsize=9)
    ax.legend(fontsize=7, loc="lower left")
  save_here(fig, "pole_zero")


def fig_ppg_spectrum():
  path = TRACE_DIR / "ppg-wrist-2026-12-06.csv"
  if not path.exists():
    print("skipped ppg_spectrum: no", path)
    return
  data = np.genfromtxt(path, delimiter=",", skip_header=1)
  ir = data[:, 2].astype(float)
  ir = ir[400:]
  f = np.fft.rfftfreq(ir.size, 1 / SAMPLE_RATE_HZ)
  window = np.hanning(ir.size)
  raw = np.abs(np.fft.rfft((ir - ir.mean()) * window))

  #run the same filter stages as HeartRate::update over the whole trace, with the 10-sample rolling average
  baseline = ir[0]
  drift_filter1 = 0.0
  drift_filter2 = 0.0
  pulse_signal = 0.0
  history = np.zeros(10)
  filtered = np.zeros(ir.size)
  for k, sample in enumerate(ir):
    baseline = baseline + 0.02 * (sample - baseline)
    signal = sample - baseline
    drift_filter1 = drift_filter1 + 0.045 * (signal - drift_filter1)
    signal = signal - drift_filter1
    drift_filter2 = drift_filter2 + 0.045 * (signal - drift_filter2)
    signal = signal - drift_filter2
    pulse_signal = pulse_signal + 0.18 * (signal - pulse_signal)
    history[k % 10] = pulse_signal
    filtered[k] = history.mean()
  cooked = np.abs(np.fft.rfft(filtered * window))

  fig, axs = plt.subplots(2, 1, figsize=(9, 6.4), sharex=True)
  for ax, spectrum, title in [(axs[0], raw, "A. Raw IR (mean removed): drift below 1 Hz dominates"),
                              (axs[1], cooked, "B. After the HeartRate filter stages and rolling average: the heartbeat line stands out")]:
    ax.plot(f, spectrum / spectrum.max(), color=BLUE, lw=1)
    ax.axvspan(0.67, 2.5, color=GREEN, alpha=0.1, lw=0)
    ax.set_xlim(0, 10)
    ax.set_ylabel("relative magnitude")
    ax.set_title(title)
  k = np.argmax(cooked * ((f > 0.67) & (f < 2.5)))
  axs[1].annotate(f"{f[k]:.2f} Hz = {f[k] * 60:.0f} bpm", xy=(f[k], cooked[k] / cooked.max()), xytext=(f[k] + 1.5, 0.8),
                  fontsize=8.5, arrowprops=dict(arrowstyle="-|>", color=MUTED))
  axs[1].set_xlabel("frequency (Hz).  Green band: 40 to 150 bpm, the range the beat finder accepts.  Recorded wrist trace, sitting, 26 s")
  fig.tight_layout()
  save_here(fig, "ppg_spectrum")


def main():
  IMAGES.mkdir(parents=True, exist_ok=True)
  figures = REPO / "docs" / "figures"
  for name in COPIED:
    shutil.copyfile(figures / f"{name}.svg", IMAGES / f"{name}.svg")
  print("copied", len(COPIED), "figures from docs/figures")
  for name in RETIRED:
    retired_path = IMAGES / f"{name}.svg"
    if retired_path.exists():
      retired_path.unlink()
  fig_system_block()
  fig_i2c_transactions()
  fig_ble_sequence()
  fig_class_diagram()
  fig_steps_state()
  fig_hr_state()
  fig_ema_responses()
  fig_bode()
  fig_pole_zero()
  fig_ppg_spectrum()


if __name__ == "__main__":
  main()
