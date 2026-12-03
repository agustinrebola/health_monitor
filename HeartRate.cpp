#include "HeartRate.h"            //class declaration
#include <math.h>                 //library for sqrtf and fabsf
#include <stdlib.h>               //library for abs

//limits used to decide if the sensor is on the skin and if there is a pulse
static const float CONTACT_LEVEL = 5000.0f;       //minimum IR level to consider the sensor in contact with the skin, uncovered is ~1000
static const float MIN_AMPLITUDE = 30.0f;         //minimum amplitude of the pulse signal, uncovered noise is ~11

//settings used to search for the period of the pulse signal
static const int WINDOW = 200;                   //number of samples used for the correlation, 2 s
static const int MIN_LAG = 40;                    //minimum period used to calculate the heart rate, 0.40 s = 150 bpm
static const int MAX_LAG = 150;                   //maximum period used to calculate the heart rate, 1.50 s = 40 bpm
static const float MIN_CORRELATION = 0.65f;       //how well the signal must repeat to be used
static const float TIE_MARGIN = 0.03f;            //peaks this close count as equal, the shortest period wins
static const int SCAN_EVERY = 100;                //search for the period once per second

//settings used to decide if the heart rate is valid
static const int LAG_TOLERANCE = 8;               //two scans agree if their periods are within 80 ms
static const int HOLD_SCANS = 3;                  //keep showing the heart rate this many scans after the last good one
static const int MEMORY_SCANS = 15;               //a heart rate this recent is used to reject sudden jumps

//start from a clean state
HeartRate::HeartRate() {
  reset();
}

//resets the variables, used at start and when the sensor moves
void HeartRate::reset() {

  //set the initial value of the filters
  IR_baseline = 0;
  drift_filter1 = 0;
  drift_filter2 = 0;
  pulse_signal = 0;
  pulse_signal_energy = 0;

  //clear the stored samples
  for (int i = 0; i < HISTORY; i++) {
    pulse_signal_history[i] = 0;
  }
  history_write_index = 0;
  history_sample_count = 0;

  //clear the variables used to decide if the heart rate is valid
  samples_since_scan = 0;
  last_lag = 0;
  stable_scans = 0;
  scans_since_valid = 1000;                  //long ago: there is no recent heart rate to compare with

  //clear the results
  bpm = 0;
  amplitude = 0;
  valid = false;
  contact = false;
}

/*
this function compares the last 2 s of the pulse signal with the same signal
shifted back by lag samples, to determine how well the signal repeats.
1.0 means a perfect repeat and 0 means there is no relation.
the period that repeats best is then used to calculate the heart rate
*/
float HeartRate::correlation(int lag) {

  //sums used to calculate the correlation
  float sum_x = 0;
  float sum_y = 0;
  float sum_xx = 0;
  float sum_yy = 0;
  float sum_xy = 0;

  //newer_index starts at the newest sample, older_index at the same point lag samples earlier
  int newer_index = history_write_index - 1;
  if (newer_index < 0) {
    newer_index = newer_index + HISTORY;
  }
  int older_index = newer_index - lag;
  if (older_index < 0) {
    older_index = older_index + HISTORY;
  }

  //walk both back through the history and add up the sums
  for (int i = 0; i < WINDOW; i++) {
    const float newer = pulse_signal_history[newer_index];
    const float older = pulse_signal_history[older_index];
    sum_x = sum_x + newer;
    sum_y = sum_y + older;
    sum_xx = sum_xx + newer * newer;
    sum_yy = sum_yy + older * older;
    sum_xy = sum_xy + newer * older;

    //move both one sample back, wrapping around the end of the history
    newer_index = newer_index - 1;
    if (newer_index < 0) {
      newer_index = HISTORY - 1;
    }
    older_index = older_index - 1;
    if (older_index < 0) {
      older_index = HISTORY - 1;
    }
  }

  //calculate how much each window varies
  const float variance_x = sum_xx - sum_x * sum_x / WINDOW;
  const float variance_y = sum_yy - sum_y * sum_y / WINDOW;

  //a flat signal has nothing to compare
  if (variance_x <= 0 || variance_y <= 0) {
    return 0;
  }

  //pearson correlation: how much both windows vary together, relative to how much each one varies
  return (sum_xy - sum_x * sum_y / WINDOW) / sqrtf(variance_x * variance_y);
}

/*
processes one IR sample:
filters it, stores it, checks if the sensor is on the skin and if there is a pulse,
and once per second searches for the period where the signal repeats best,
then calculates the heart rate from that period
*/
void HeartRate::update(uint32_t ir) {

  //if the sample is empty or the sensor is saturated, start over
  if (ir == 0 || ir >= 0x3FFF0) {
    reset();
    return;
  }

  //a big jump in the baseline means the sensor moved, start over
  if (history_sample_count >= 200 && fabsf((float)ir - IR_baseline) > 0.35f * IR_baseline) {
    reset();
    return;
  }

  //on the first sample, set the baseline to the reading so the filter does not start from 0
  if (history_sample_count == 0) {
    IR_baseline = ir;
  }

  //calculate the baseline of the IR signal and remove it from the signal
  IR_baseline = IR_baseline + 0.02f * ((float)ir - IR_baseline);
  float signal = (float)ir - IR_baseline;

  //remove slow changes caused by wrist movement and breathing, twice
  drift_filter1 = drift_filter1 + 0.045f * (signal - drift_filter1);
  signal = signal - drift_filter1;
  drift_filter2 = drift_filter2 + 0.045f * (signal - drift_filter2);
  signal = signal - drift_filter2;

  //smooth the signal by using part of the previous value and part of the new reading
  pulse_signal = pulse_signal + 0.18f * (signal - pulse_signal);

  //store the filtered signal in the history and keep track of how many samples have been collected
  pulse_signal_history[history_write_index] = pulse_signal;
  history_write_index = (history_write_index + 1) % HISTORY;
  if (history_sample_count < HISTORY) {
    history_sample_count = history_sample_count + 1;
  }

  //size of the pulse, from the average of the pulse signal squared
  pulse_signal_energy = pulse_signal_energy + 0.01f * (pulse_signal * pulse_signal - pulse_signal_energy);
  amplitude = sqrtf(pulse_signal_energy);

  //check if the sensor is in contact with the skin, once the baseline has had 2 s to settle
  contact = history_sample_count >= 200 && IR_baseline > CONTACT_LEVEL;

  //if there is no contact or the pulse signal is too small, the heart rate is not valid
  if (!contact || amplitude < MIN_AMPLITUDE) {
    valid = false;
    stable_scans = 0;
    return;
  }

  samples_since_scan = samples_since_scan + 1;

  //check if a second has passed and enough samples have been collected to search for the period
  if (samples_since_scan < SCAN_EVERY || history_sample_count < WINDOW + MAX_LAG) {
    return;
  }
  samples_since_scan = 0;

  //calculate how well the signal repeats for every possible period
  float score[MAX_LAG + 2];
  for (int lag = MIN_LAG - 1; lag <= MAX_LAG + 1; lag++) {
    score[lag] = correlation(lag);
  }

  //find the best score among the periods that are local peaks of the score
  float best_peak = -1;
  for (int lag = MIN_LAG; lag <= MAX_LAG; lag++) {
    if (score[lag] > score[lag - 1] && score[lag] >= score[lag + 1] && score[lag] > best_peak) {
      best_peak = score[lag];
    }
  }

  //take the shortest period nearly as good as the best, so a period of two beats loses
  int lag = 0;
  for (int candidate_lag = MIN_LAG; candidate_lag <= MAX_LAG; candidate_lag++) {
    if (score[candidate_lag] > score[candidate_lag - 1] &&
        score[candidate_lag] >= score[candidate_lag + 1] &&
        score[candidate_lag] >= best_peak - TIE_MARGIN) {
      lag = candidate_lag;
      break;
    }
  }

  //check if the period found can correspond to a valid heart rate
  const bool period_usable = lag != 0 && score[lag] >= MIN_CORRELATION;

  if (period_usable) {

    //count the scans in a row that agree on the same period
    if (last_lag != 0 && abs(lag - last_lag) <= LAG_TOLERANCE) {
      stable_scans = stable_scans + 1;
    } else {
      stable_scans = 1;                      //a different period starts a new count
    }
    last_lag = lag;                          //stores the period for the next scan

    //calculate the new heart rate from the period found: 100 samples/s * 60 s / lag
    const float new_heart_rate = 6000.0f / lag;

    int required_scans;

    //slower heart rates require more scans because there are fewer pulses in the window
    if (lag >= 100) {
      required_scans = 3;
    } else {
      required_scans = 2;
    }

    //if the new heart rate is more than 25% different from a recently accepted value,
    //require more scans before accepting it: a resting heart does not jump like that,
    //but drift at twice the beat period does
    if (scans_since_valid < MEMORY_SCANS &&
        fabsf(new_heart_rate - bpm) > 0.25f * bpm) {
      required_scans = 4;
    }

    //check if enough scans have agreed on the same heart rate
    if (stable_scans >= required_scans) {

      //if the previous heart rate is valid, use it to smooth the new reading
      if (valid) {
        bpm = 0.6f * bpm + 0.4f * new_heart_rate;
      } else {
        bpm = new_heart_rate;                //if no previous value is available, use the new heart rate
      }

      valid = true;                          //the calculated heart rate is now valid
      scans_since_valid = 0;                 //reset the number of scans since the last valid reading
      return;
    }
  } else {
    stable_scans = 0;                        //the period was not usable, so the count of agreeing scans starts over
  }

  //keep showing the last heart rate for a few scans, then mark it as not valid
  scans_since_valid = scans_since_valid + 1;
  if (scans_since_valid > HOLD_SCANS) {
    valid = false;
  }
}
