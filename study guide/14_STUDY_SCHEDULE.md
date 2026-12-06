# 14. Study Schedules

Three plans. All prioritise, in this order: **DSP and filters → the two algorithms (heart rate, steps) → mathematics → sensor physics → timing/I2C/BLE → code walk-through → app/architecture → validation and limitations.** Each plan alternates reading with speaking: say the answers out loud, timed.

Legend: 📖 read · 💻 code review · ✏️ calculations · 🎤 answer aloud · 🃏 flashcards · 📝 mock exam · 🔁 revisit weak areas

---

## One-day intensive (about 10 hours)

| Time | Activity | Material |
|---|---|---|
| 0:00–0:30 | 📖 System overview; memorise the 30-s and 1-min pitches | `01` §1, `13` |
| 0:30–1:45 | 📖✏️ DSP core: the EMA, its transfer function, cutoffs; redo the 10-sample tables by hand (3 rows each) | `03` §3.3–3.5 |
| 1:45–2:45 | 📖💻 Heart rate: algorithm, beat and gap table, rules; walk through `HeartRate.cpp` | `01` §7, `05` §5.6 |
| 2:45–3:30 | 📖💻 Steps: algorithm, consecutive-steps example; walk through `Steps.cpp` | `01` §6, `05` §5.5 |
| 3:30–4:00 | Break | |
| 4:00–4:45 | ✏️ Mathematics: E1–E8, E11–E12, E17–E28, E31–E32 | `04` |
| 4:45–5:30 | 📖 Sensor physics + registers | `02` §2.2–2.3 |
| 5:30–6:15 | 📖 Timing, I2C, BLE (packet byte by byte) | `01` §3–4 |
| 6:15–7:15 | 🎤 40 most likely questions aloud | `13` |
| 7:15–8:15 | 📝 Exam 1 + Exam 3 (self-score) | `10` |
| 8:15–9:00 | 🎤 Defense questions D1–D20 | `07` |
| 9:00–9:30 | 🃏 Flashcards (DSP, heart, steps decks) | `11` |
| 9:30–10:00 | 🔁 Weak areas + limitations + defense strategy | `01` §13–14 |

---

## Three-day preparation

### Day 1: foundations and signals (≈ 6 h)
| Block | Activity | Material |
|---|---|---|
| 1 h | 📖 Overview, evidence table, pitches | `01` §0–1 |
| 1.5 h | 📖✏️ DSP: derivations, cutoffs, Bode/pole-zero figures; hand-compute 5 rows of each table | `03` |
| 1.5 h | ✏️ Mathematics reference, all [CODE] equations | `04` |
| 1 h | 📖 Sensor physics and drivers | `02` |
| 1 h | 🃏 Flashcards: system, hardware, DSP, physics | `11` |

### Day 2: algorithms and code (≈ 6 h)
| Block | Activity | Material |
|---|---|---|
| 1.5 h | 📖💻 Heart rate + SpO₂: rules, real beat and gap table, what-ifs | `01` §7, `05` §5.6–5.7 |
| 1 h | 📖💻 Steps: examples 1–7, behaviour table | `01` §6, `05` §5.5 |
| 1 h | 📖💻 Timing, I2C, BLE, sketch walk-through | `01` §3–4, `05` §5.2 |
| 1 h | 🎤 Code examination C1–C50 (aloud) | `08` |
| 0.5 h | 📝 Exam 2 | `10` |
| 1 h | 🎤 Question bank categories 10–13 | `06` |

### Day 3: defense and rehearsal (≈ 6 h)
| Block | Activity | Material |
|---|---|---|
| 1 h | 📖 Architecture, app, parameters, decisions | `01` §8–11 |
| 1 h | 📖 Validation, limitations, troubleshooting highlights | `01` §12, `09` |
| 1.5 h | 🎤 Defense D1–D40 | `07` |
| 1 h | 📝 Exams 3 and 4 | `10` |
| 1 h | 🔁 Re-do every question scored 0–1 | |
| 0.5 h | 📖 Quick review + 3-min pitch rehearsal | `13`, `01` §1.10 |

---

## Seven-day preparation

| Day | Focus (≈ 3–4 h/day) | Activities |
|---|---|---|
| 1 | Overview and hardware | 📖 `01` §0–2, `02` · 🎤 pitches · 🃏 system/hardware cards |
| 2 | DSP theory | 📖 `03` §3.1–3.3 · ✏️ derive H(z), cutoffs, the step response · 🃏 DSP cards |
| 3 | DSP applied | 📖 `03` §3.4–3.8 · ✏️ all 10-sample tables (full) · 🎤 Q bank cats 9–11 |
| 4 | Heart rate + SpO₂ | 📖 `01` §7 · 💻 `HeartRate.cpp`, `SpO2.cpp` with `05` · ✏️ `04` E24–E34 · 🎤 cat 13 |
| 5 | Steps + timing + protocols | 📖 `01` §3–4, §6 · 💻 `Steps.cpp`, the sketch · ✏️ E17–E23, E40–E42 · 🎤 cats 7, 8, 12 |
| 6 | Code + architecture + app | 🎤 `08` C1–C50 · 📖 `01` §8–11, `05` · 📝 Exams 1 and 2 · 🎤 cats 15–19 |
| 7 | Defense and rehearsal | 🎤 `07` D1–D40 · 📝 Exams 3 and 4 · 🔁 weak areas · 📖 `13` · full 3-min pitch twice |

**Daily habit (all plans):** 15 minutes of flashcards at the start of each day (spaced repetition), and end each day by explaining one figure (e.g. `hr_timeline`, `steps_walk`) out loud without notes.
