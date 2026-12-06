#include "SpO2.h"                 //class declaration
#include <math.h>                 //library for sqrtf

//settings used to decide when to estimate and which ratios to accept
static const int WARMUP = 400;                    //4 s for the filters to settle
static const int UPDATE_EVERY = 25;               //one estimate every 250 ms, the phone gets the most common of the 4
static const float MIN_RATIO = 0.2f;              //below this the ratio is too small to be a real reading, at rest it measured 0.31-0.42
static const float MAX_RATIO = 1.4f;              //above this (under 71%) it is almost surely motion, not blood

//settings used to hold the estimate through movement
static const int SETTLE_AFTER_MOTION = 300;       //3 s after a movement for the pulse sizes to forget it
static const int HOLD_SAMPLES = 1000;             //without a new estimate, keep the last one for 10 s

//start from a clean state
SpO2::SpO2() {
  reset();
}

//resets the variables, used at start, when a reading clips and when the pulse sensor overflowed
void SpO2::reset() {

  //set the initial value of the red filters
  red_baseline = 0;
  red_drift_filter1 = 0;
  red_drift_filter2 = 0;
  red_pulse_signal = 0;
  red_pulse_energy = 0;

  //set the initial value of the IR filters
  IR_baseline = 0;
  IR_drift_filter1 = 0;
  IR_drift_filter2 = 0;
  IR_pulse_signal = 0;
  IR_pulse_energy = 0;

  //clear the rolling averages
  for (int i = 0; i < AVERAGE_SAMPLES; i++) {
    red_average_history[i] = 0;
    IR_average_history[i] = 0;
  }
  average_write_index = 0;

  //clear the counters and the results
  samples_seen = 0;
  samples_since_update = 0;
  samples_since_motion = 0;
  samples_since_estimate = 0;
  percent = 0;
  ratio = 0;
  valid = false;
}

/*
same filters as HeartRate: remove the baseline, remove slow changes twice, smooth,
then the 0.1 s rolling average.
both colours go through identical filters, so the filters cancel out in the ratio.
the variables are passed by reference so the same function works for red and for IR
*/
void SpO2::filter(float signal,
                  float& baseline,
                  float& drift_filter1,
                  float& drift_filter2,
                  float& pulse_signal,
                  float& pulse_energy,
                  float* average_history) {

  //on the first sample, set the baseline to the reading so the filter does not start from 0
  if (samples_seen == 0) {
    baseline = signal;
  }

  //calculate the baseline and remove it from the signal
  baseline = baseline + 0.02f * (signal - baseline);
  signal = signal - baseline;

  //remove slow changes caused by wrist movement and breathing, twice
  drift_filter1 = drift_filter1 + 0.045f * (signal - drift_filter1);
  signal = signal - drift_filter1;
  drift_filter2 = drift_filter2 + 0.045f * (signal - drift_filter2);
  signal = signal - drift_filter2;

  //smooth the remaining pulse signal
  pulse_signal = pulse_signal + 0.18f * (signal - pulse_signal);

  //store the smoothed signal and average the last 0.1 s
  average_history[average_write_index] = pulse_signal;
  float average_sum = 0;
  for (int i = 0; i < AVERAGE_SAMPLES; i++) {
    average_sum = average_sum + average_history[i];
  }
  const float averaged_pulse_signal = average_sum / AVERAGE_SAMPLES;

  //average of the averaged pulse signal squared, about 1 s
  pulse_energy = pulse_energy + 0.01f * (averaged_pulse_signal * averaged_pulse_signal - pulse_energy);
}

/*
processes one red + IR sample.
pulse_valid is HeartRate's valid: without a clear pulse the ratio means nothing,
so an estimate is only made every 250 ms while the heart rate is accepted.
while the wrist moves, and for 3 s after, the last estimate is held instead
*/
void SpO2::update(uint32_t red,
                  uint32_t ir,
                  bool pulse_valid,
                  bool wrist_moving) {

  //if either colour is empty or saturated, start over
  if (red == 0 || ir == 0 || red >= 0x3FFF0 || ir >= 0x3FFF0) {
    reset();
    return;
  }

  //filter each colour with its own variables
  filter(
    (float)red,
    red_baseline,
    red_drift_filter1,
    red_drift_filter2,
    red_pulse_signal,
    red_pulse_energy,
    red_average_history);
  filter(
    (float)ir,
    IR_baseline,
    IR_drift_filter1,
    IR_drift_filter2,
    IR_pulse_signal,
    IR_pulse_energy,
    IR_average_history);

  //both colours stored their sample at the same position, move to the next one
  average_write_index = (average_write_index + 1) % AVERAGE_SAMPLES;

  //count samples until the warmup is done
  if (samples_seen < WARMUP) {
    samples_seen = samples_seen + 1;
  }

  samples_since_update = samples_since_update + 1;
  samples_since_estimate = samples_since_estimate + 1;

  //count the samples since the last movement, stopping at the settle time
  if (wrist_moving) {
    samples_since_motion = 0;
  } else if (samples_since_motion < SETTLE_AFTER_MOTION) {
    samples_since_motion = samples_since_motion + 1;
  }

  //check if 250 ms have passed and the warmup is done
  if (samples_since_update < UPDATE_EVERY || samples_seen < WARMUP) {
    return;
  }
  samples_since_update = 0;

  //without a clear pulse there is nothing to hold
  if (!pulse_valid) {
    valid = false;
    return;
  }

  //while the wrist moves or settles, hold the last estimate, but not for longer than 10 s
  if (samples_since_motion < SETTLE_AFTER_MOTION) {
    if (samples_since_estimate > HOLD_SAMPLES) {
      valid = false;
    }
    return;
  }

  //values that would divide by 0 give no estimate
  if (IR_pulse_energy <= 0 || red_baseline <= 0) {
    valid = false;
    return;
  }

  //ratio of ratios: (red pulse / red baseline) / (IR pulse / IR baseline)
  //oxygen rich blood absorbs less red light, so a smaller ratio means more oxygen
  ratio = (sqrtf(red_pulse_energy) / red_baseline) / (sqrtf(IR_pulse_energy) / IR_baseline);

  //check if the ratio can correspond to a real reading
  if (ratio < MIN_RATIO || ratio > MAX_RATIO) {
    valid = false;
    return;
  }

  //linear approximation from the sensor app notes (110 - 25 x ratio), shifted down by 3.
  //set so a wrist at rest reads 97%: measured live at the bright setting, median ratio 0.396.
  //no reference oximeter was used: an estimate only
  float new_percent = 107.0f - 25.0f * ratio;
  if (new_percent > 100.0f) {
    new_percent = 100.0f;                    //the oxygen saturation can not be above 100%
  }

  //if the previous value is valid, use it to smooth the new reading
  if (valid) {
    percent = 0.9f * percent + 0.1f * new_percent;   //4 estimates per second keep about the same smoothing as 0.7 / 0.3 once per second
  } else {
    percent = new_percent;                   //if no previous value is available, use the new one
  }
  valid = true;
  samples_since_estimate = 0;                //a new estimate was accepted
}
