#include "SpO2.h"                 //class declaration
#include <math.h>                 //library for sqrtf

//settings used to decide when to estimate and which ratios to accept
static const int WARMUP = 400;                    //4 s for the filters to settle
static const int UPDATE_EVERY = 100;              //one estimate per second
static const float MIN_RATIO = 0.4f;              //below this the formula passes 100%: not a real reading
static const float MAX_RATIO = 1.4f;              //above this (under 75%) it is almost surely motion, not blood

//start from a clean state
SpO2::SpO2() {
  reset();
}

//resets the variables, used at start and when the sensor moves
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

  //clear the counters and the results
  samples_seen = 0;
  samples_since_update = 0;
  percent = 0;
  ratio = 0;
  valid = false;
}

/*
same filters as HeartRate: remove the baseline, remove slow changes twice, smooth.
both colours go through identical filters, so the filters cancel out in the ratio.
the variables are passed by reference so the same function works for red and for IR
*/
void SpO2::filter(float signal,
                  float& baseline,
                  float& drift_filter1,
                  float& drift_filter2,
                  float& pulse_signal,
                  float& pulse_energy) {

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

  //average of the pulse signal squared, about 1 s
  pulse_energy = pulse_energy + 0.01f * (pulse_signal * pulse_signal - pulse_energy);
}

/*
processes one red + IR sample.
pulse_valid is HeartRate's valid: without a clear pulse the ratio means nothing,
so an estimate is only made once per second while the heart rate is accepted
*/
void SpO2::update(uint32_t red, uint32_t ir, bool pulse_valid) {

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
    red_pulse_energy);
  filter(
    (float)ir,
    IR_baseline,
    IR_drift_filter1,
    IR_drift_filter2,
    IR_pulse_signal,
    IR_pulse_energy);

  //count samples until the warmup is done
  if (samples_seen < WARMUP) {
    samples_seen = samples_seen + 1;
  }

  samples_since_update = samples_since_update + 1;

  //check if a second has passed and the warmup is done
  if (samples_since_update < UPDATE_EVERY || samples_seen < WARMUP) {
    return;
  }
  samples_since_update = 0;

  //without a clear pulse, or with values that would divide by 0, there is no estimate
  if (!pulse_valid || IR_pulse_energy <= 0 || red_baseline <= 0) {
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

  //common linear approximation from the sensor app notes, not calibrated here
  float new_percent = 110.0f - 25.0f * ratio;
  if (new_percent > 100.0f) {
    new_percent = 100.0f;                    //the oxygen saturation can not be above 100%
  }

  //if the previous value is valid, use it to smooth the new reading
  if (valid) {
    percent = 0.7f * percent + 0.3f * new_percent;
  } else {
    percent = new_percent;                   //if no previous value is available, use the new one
  }
  valid = true;
}
