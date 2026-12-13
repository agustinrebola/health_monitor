# HealthWatch Study Guide

Preparation material for the HealthWatch final presentation: a complete technical guide plus question banks, mock exams and flashcards, all grounded in the **current** source code of this repository (firmware `HealthWatch/`, iPhone app `ios/`, tools `replay/`).

**Ground rules used throughout:** nothing is presented as implemented, tested or accurate unless the repository or a measurement shows it. Every document tags claims as *implemented, bench-tested*, *implemented, not validated*, *not implemented*, *theory* or *future*, and marks values as *(datasheet)*, *(measured)* or *(inferred)*. Numerical examples come from running the real firmware code on the project's own recordings.

## Files

| File | What it is | When to use it |
|---|---|---|
| `01_COMPLETE_STUDY_GUIDE.md` | The main guide: overview and pitches, protocols (I2C, BLE), timing, step and heart-rate algorithms with real worked examples, architecture, app, the full parameter table, design decisions, testing, presentation strategy | Start here; the backbone of the preparation |
| `02_HARDWARE_AND_SENSOR_THEORY.md` | ESP32, MPU6050, MAX30102: physics, registers, conversions, comparisons | When studying hardware questions |
| `03_DIGITAL_SIGNAL_PROCESSING.md` | Every filter in the code and the step counter's autocorrelation: equations, transfer functions, cutoffs, Bode/pole-zero plots, 10-sample worked tables | The most important technical chapter |
| `04_MATHEMATICAL_FOUNDATIONS.md` | About 50 equations, each tagged as in the code or as supporting knowledge, with examples | Practising calculations |
| `05_SOURCE_CODE_EXPLANATION.md` | A card for every class and function, C++ details, and the list of potential bugs | Before the code walk-through; pairs with `docs/CODE_GUIDE.md` (line by line) |
| `06_PROFESSOR_QUESTION_BANK.md` | 200 questions in 25 categories with level, likelihood, short and detailed answers, code references, follow-ups and common mistakes | Daily oral practice |
| `07_ADVANCED_TECHNICAL_DEFENSE.md` | 40 hard questions that probe weaknesses, with follow-up chains | The last two days |
| `08_CODE_EXAMINATION.md` | 50 questions on real code snippets, with evaluated examples | Code practice |
| `09_TROUBLESHOOTING.md` | 19 failure scenarios: causes, measurements, fixes, verification | "What would you do if…" questions; the lab |
| `10_MOCK_EXAMINATIONS.md` | 4 timed oral exams (110 questions), answer keys at the end, scoring | Self-testing |
| `11_FLASHCARDS.md` / `12_FLASHCARDS.csv` | 150 flashcards (Markdown table / Anki import) | Spaced repetition |
| `13_QUICK_REVIEW.md` | Condensed review: diagrams, numbers, equations, the 40 likely + 20 hard questions | The night before and the morning of |
| `14_STUDY_SCHEDULE.md` | 1-day, 3-day and 7-day plans | Planning |
| `HealthWatch_Study_Guide.pdf` | Everything above (except the CSV) in one PDF with a table of contents | Reading on a tablet or printing |
| `HealthWatch_Quick_Review.pdf` | `13_QUICK_REVIEW.md` as a PDF | Last-minute review |
| `images/` | All diagrams and plots used by the documents | |
| `tools/` | Scripts that regenerate the figures, flashcards and PDFs | After code changes |

## Recommended order

1. `13_QUICK_REVIEW.md` (20 minutes): get the whole picture and the key numbers.
2. `01_COMPLETE_STUDY_GUIDE.md` §0–1: what's proven, the pitches.
3. `03_DIGITAL_SIGNAL_PROCESSING.md`, then `04_MATHEMATICAL_FOUNDATIONS.md`: filters and maths, with pen and paper.
4. `01` §6–7 (steps, heart rate), with `05` §5.5–5.7 and the source open.
5. `02_HARDWARE_AND_SENSOR_THEORY.md` and `01` §3–4 (I2C, BLE, timing).
6. `01` §8–12 (architecture, app, parameters, decisions, testing).
7. Practice: `06` (by category), `08`, `10` (exams 1–3), flashcards daily.
8. Defense: `07`, `10` exam 4, `01` §13–14, `09` highlights.
9. `13` again on the day.

`14_STUDY_SCHEDULE.md` turns this into 1-, 3- or 7-day plans.

## Regenerating

Requires Python 3 with `matplotlib`, `numpy`, `markdown`, `pygments` and `latex2mathml` (a throwaway virtual environment is fine), and a Chromium-based browser (Brave or Chrome) for the PDFs.

```
python3 -m venv /tmp/sg-venv && /tmp/sg-venv/bin/pip install matplotlib numpy markdown pygments latex2mathml
/tmp/sg-venv/bin/python Study_Guide/tools/make_study_figures.py   #images (the PPG spectrum needs the recordings in ~/Documents/HealthWatch-traces, or TRACE_DIR)
python3 Study_Guide/tools/make_flashcards.py                        #11_FLASHCARDS.md and 12_FLASHCARDS.csv
/tmp/sg-venv/bin/python Study_Guide/tools/build_pdf.py             #both PDFs
```

The figures copied from `docs/figures/` are produced by `docs/tools/` (see `docs/CODE_GUIDE.md`, Appendix B). The worked examples in `01`, `03` and `04` were computed with the firmware's own code through `docs/tools/dump_heartrate.cpp`, `dump_steps.cpp` and `dump_spo2.cpp` on the recordings in `~/Documents/HealthWatch-traces` (sitting wrist `ppg-wrist-2026-12-06.csv`, the counted walk `imu-walk-2026-12-06.csv`); if the firmware changes, re-run them and update the tables. Line numbers quoted in `04`–`08` refer to the current source and must be updated with it.

## Privacy note

Several figures and tables contain excerpts of the author's own recorded pulse and movement signals (the raw recordings themselves are not in the repository), and the text quotes hand-counted heart rates. Consider this before publishing the guide.
