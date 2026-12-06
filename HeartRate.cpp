#include "HeartRate.h"            //class declaration
#include <math.h>                 //library for sqrtf and fabsf

//limits used to decide if the sensor is on the skin and if there is a pulse
static const float CONTACT_LEVEL = 5000.0f;       //minimum IR level to consider the sensor in contact with the skin, uncovered is ~1000
static const float MIN_AMPLITUDE = 12.0f;         //minimum amplitude of the averaged pulse signal, with no pulse it measured up to 5.8 at 40 mA

//settings used to find the beats
static const float BEAT_LEVEL = 0.8f;             //a beat must be at least this deep, compared with the pulse size
static const int MIN_GAP = 40;                    //at least 0.40 s between beats, 150 bpm
static const int MAX_GAP = 150;                   //at most 1.50 s between beats, 40 bpm
static const int MIN_GAPS = 3;                    //gaps needed before a heart rate is shown
static const float MAX_JUMP_BPM = 10.0f;          //a gap further than this from the heart rate shown is ignored

//settings used to keep the heart rate on screen
static const int32_t HOLD_SAMPLES = 1000;         //without new beats, keep the heart rate for 10 s, then mark it as not valid

//start from a clean state
HeartRate::HeartRate() {
  reset();
}

//resets the variables, used at start and when the signal clips
void HeartRate::reset() {
  diagnostic_reason = 0;
  diagnostic_beat_strength = 0;
  diagnostic_gap = 0;

  //set the initial value of the filters
  IR_baseline = 0;
  drift_filter1 = 0;
  drift_filter2 = 0;
  pulse_signal = 0;
  pulse_signal_energy = 0;

  //clear the rolling average
  for (int i = 0; i < AVERAGE_SAMPLES; i++) {
    average_history[i] = 0;
  }
  average_write_index = 0;
  averaged_pulse_signal = 0;

  //clear the samples used to find the beats
  for (int i = 0; i < BEAT_WINDOW; i++) {
    beat_window[i] = 0;
  }
  window_write_index = 0;
  sample_number = 0;

  //forget the beats and clear the results
  forget_beats();
  amplitude = 0;
  contact = false;
}

//forgets all beats and gaps, so the heart rate has to be found again
void HeartRate::forget_beats() {
  last_beat_sample = -1;
  samples_since_gap = 0;
  for (int i = 0; i < GAP_COUNT; i++) {
    beat_gaps[i] = 0;
  }
  gap_write_index = 0;
  gap_count = 0;
  ignored_count = 0;
  bpm = 0;
  valid = false;
}

/*
checks if the sample in the middle of the window, 0.2 s ago, was a beat.
blood arriving makes the IR light drop, so a beat is a dip: the middle sample
must be the lowest of the window, deep enough compared with the pulse size,
and far enough from the previous beat. a movement spike makes the pulse size
jump, so normal sized dips stop counting until it settles
*/
bool HeartRate::find_beat() {
  //position of the middle sample, wrapping around the end of the window
  int middle_index = window_write_index - 1 - BEAT_HALF_WIDTH;
  if (middle_index < 0) {
    middle_index = middle_index + BEAT_WINDOW;
  }
  const float middle_value = beat_window[middle_index];

  //find the lowest value of the window
  float lowest_value = beat_window[0];
  for (int i = 1; i < BEAT_WINDOW; i++) {
    if (beat_window[i] < lowest_value) {
      lowest_value = beat_window[i];
    }
  }

  //the middle sample was taken BEAT_HALF_WIDTH + 1 samples ago
  const int32_t middle_sample = sample_number - 1 - BEAT_HALF_WIDTH;

  //check if it is the lowest point, deep enough, and far enough from the last beat
  if (middle_value != lowest_value) {
    return false;
  }
  if (-middle_value < BEAT_LEVEL * amplitude) {
    return false;
  }
  if (last_beat_sample >= 0 && middle_sample - last_beat_sample < MIN_GAP) {
    return false;
  }

  //strength of this beat, sent to the phone for troubleshooting
  diagnostic_beat_strength = -middle_value / amplitude;

  //keep the gap to the previous beat if it is in the 40 to 150 bpm range
  if (last_beat_sample >= 0 && middle_sample - last_beat_sample <= MAX_GAP) {
    const int gap = middle_sample - last_beat_sample;
    diagnostic_gap = gap;
    const float gap_bpm = 6000.0f / gap;     //heart rate this one gap would mean

    //while a heart rate is shown, a gap more than 10 bpm away from it is noise or movement
    if (valid && fabsf(gap_bpm - bpm) > MAX_JUMP_BPM) {

      //count the ignored gaps in a row that agree with each other
      if (ignored_count > 0 && fabsf(gap_bpm - 6000.0f / ignored_gaps[ignored_count - 1]) <= MAX_JUMP_BPM) {
        ignored_gaps[ignored_count] = gap;
        ignored_count = ignored_count + 1;
      } else {
        ignored_gaps[0] = gap;               //a gap that does not agree starts a new count
        ignored_count = 1;
      }

      //if enough ignored gaps agree, the heart rate really changed: start again from them
      if (ignored_count >= CHANGE_GAPS) {
        gap_write_index = 0;
        gap_count = 0;
        for (int i = 0; i < CHANGE_GAPS; i++) {
          store_gap(ignored_gaps[i]);
        }
        ignored_count = 0;
      }
    } else {
      store_gap(gap);
      ignored_count = 0;                     //a gap close to the heart rate ends any run of ignored gaps
    }
  }
  last_beat_sample = middle_sample;          //stores the beat to measure the next gap from
  return true;
}

//adds one gap to the gaps used for the median, replacing the oldest
void HeartRate::store_gap(int gap) {
  beat_gaps[gap_write_index] = gap;
  gap_write_index = (gap_write_index + 1) % GAP_COUNT;
  if (gap_count < GAP_COUNT) {
    gap_count = gap_count + 1;
  }
  samples_since_gap = 0;                     //a new gap was added: the heart rate is fresh again
}

/*
median of the stored gaps: the gaps are sorted and the middle one is taken,
so one gap that is much too short or too long does not move the heart rate
*/
float HeartRate::median_gap() {
  int sorted_gaps[GAP_COUNT];
  for (int i = 0; i < gap_count; i++) {
    sorted_gaps[i] = beat_gaps[i];
  }

  //sort the gaps from shortest to longest, one swap at a time
  for (int i = 0; i < gap_count; i++) {
    for (int j = i + 1; j < gap_count; j++) {
      if (sorted_gaps[j] < sorted_gaps[i]) {
        const int swap = sorted_gaps[i];
        sorted_gaps[i] = sorted_gaps[j];
        sorted_gaps[j] = swap;
      }
    }
  }
  return sorted_gaps[gap_count / 2];
}

/*
processes one IR sample:
filters it, checks if the sensor is on the skin and if there is a pulse,
looks for a beat, and calculates the heart rate from the median gap between beats.
while the wrist is moving no beats are counted and the last heart rate is held
*/
void HeartRate::update(uint32_t ir,
                       bool wrist_moving) {

  //if the sample is empty or the sensor is saturated, start over
  if (ir == 0 || ir >= 0x3FFF0) {
    reset();
    diagnostic_reason = 3;
    return;
  }

  //on the first sample, set the baseline to the reading so the filter does not start from 0
  if (sample_number == 0) {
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

  //store the smoothed signal for the rolling average
  average_history[average_write_index] = pulse_signal;
  average_write_index = (average_write_index + 1) % AVERAGE_SAMPLES;

  //average the last 0.1 s: this removes fast noise and weakens the 4 Hz ripple,
  //while the slower heartbeat keeps almost all of its size
  float average_sum = 0;
  for (int i = 0; i < AVERAGE_SAMPLES; i++) {
    average_sum = average_sum + average_history[i];
  }
  averaged_pulse_signal = average_sum / AVERAGE_SAMPLES;

  //store the averaged signal in the beat window and count the sample
  beat_window[window_write_index] = averaged_pulse_signal;
  window_write_index = (window_write_index + 1) % BEAT_WINDOW;
  sample_number = sample_number + 1;
  samples_since_gap = samples_since_gap + 1;

  //size of the pulse, from the average of the averaged pulse signal squared
  pulse_signal_energy = pulse_signal_energy + 0.01f * (averaged_pulse_signal * averaged_pulse_signal - pulse_signal_energy);
  amplitude = sqrtf(pulse_signal_energy);

  //check if the sensor is in contact with the skin, once the baseline has had 2 s to settle
  contact = sample_number >= 200 && IR_baseline > CONTACT_LEVEL;

  //without contact there is no heart rate to hold
  if (!contact) {
    diagnostic_reason = 1;
    forget_beats();
    return;
  }

  //if no new gap was found for too long, the heart rate and the old gaps are out of date
  if (samples_since_gap > HOLD_SAMPLES) {
    forget_beats();
  }

  //while the wrist moves, the dips are not beats: hold the heart rate and measure
  //the next gap only from a beat found after the movement
  if (wrist_moving) {
    diagnostic_reason = 8;
    last_beat_sample = -1;
    return;
  }

  //a pulse that is too small cannot be measured, hold the heart rate
  if (amplitude < MIN_AMPLITUDE) {
    diagnostic_reason = 2;
    return;
  }

  //look for a beat
  find_beat();

  //before the first heart rate is shown, all stored gaps must agree within 10 bpm,
  //otherwise the first value could be noise, and the 10 bpm rule would then keep it.
  //if they do not agree, keep only the newest gap and collect again
  if (!valid && gap_count >= MIN_GAPS) {
    const float median_bpm = 6000.0f / median_gap();
    bool gaps_agree = true;
    for (int i = 0; i < gap_count; i++) {
      if (fabsf(6000.0f / beat_gaps[i] - median_bpm) > MAX_JUMP_BPM) {
        gaps_agree = false;
      }
    }
    if (!gaps_agree) {
      const int newest_gap = beat_gaps[(gap_write_index + GAP_COUNT - 1) % GAP_COUNT];
      gap_write_index = 0;
      gap_count = 0;
      store_gap(newest_gap);
    }
  }

  //with enough gaps calculate the heart rate: 100 samples/s * 60 s / gap
  if (gap_count >= MIN_GAPS) {
    bpm = 6000.0f / median_gap();
    valid = true;
    diagnostic_reason = 7;
  } else {
    diagnostic_reason = 6;                   //beats found, but not enough gaps yet
  }
}
