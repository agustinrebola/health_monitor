#include "Steps.h"                //class declaration
#include <math.h>                 //library for sqrtf, fabsf, fminf, fmaxf

//limits used to decide how big a peak must be to be a step
static const float MIN_THRESHOLD = 0.035f;        //smallest peak that can be a step, in g
static const float THRESHOLD_GAIN = 1.7f;         //threshold is this many times the activity level
static const float MAX_NOISE = 0.06f;             //cap on the activity level

//limits used to decide if the peaks have the rhythm of walking
static const uint32_t MIN_INTERVAL_MS = 320;      //faster than this is not a step
static const uint32_t MAX_INTERVAL_MS = 1100;     //slower than this breaks the walk
static const uint32_t WALK_TIMEOUT_MS = 1500;     //no step for this long ends walking
static const float CONSISTENCY = 0.35f;           //intervals must agree within this fraction

//start from a clean state
Steps::Steps() {
  reset();
}

//resets the count and all the variables used to detect steps
void Steps::reset() {

  //clear the count and the timing
  count = 0;
  last_peak_ms = 0;
  last_motion_ms = 0;
  previous_interval_ms = 0;
  candidate_count = 0;

  //set the initial value of the filters
  gravity_baseline = 1.0f;                   //gravity is about 1 g, so the baseline starts there
  filtered_acceleration = 0;
  previous_filtered_acceleration = 0;
  older_filtered_acceleration = 0;
  noise_level = 0.012f;                      //small first guess of the activity level
  threshold = MIN_THRESHOLD;

  //not walking at the start
  walking = false;
  cadence = 0;
}

/*
processes one accelerometer sample:
removes gravity, finds peaks above an adaptive threshold,
and only counts them once three peaks in a row have a steady rhythm
*/
void Steps::update(float ax, float ay, float az, uint32_t current_time_ms) {

  //total acceleration, about 1 g at rest because of gravity
  const float acceleration_magnitude = sqrtf(ax * ax + ay * ay + az * az);

  //remove gravity with a slow average, then smooth what is left
  gravity_baseline = gravity_baseline + 0.005f * (acceleration_magnitude - gravity_baseline);
  filtered_acceleration = filtered_acceleration + 0.30f * ((acceleration_magnitude - gravity_baseline) - filtered_acceleration);

  //calculate the threshold from how much the arm has been moving recently
  noise_level = noise_level + 0.001f * (fabsf(filtered_acceleration) - noise_level);
  noise_level = fminf(noise_level, MAX_NOISE);                              //the activity level can not go above the cap
  threshold = fmaxf(MIN_THRESHOLD, noise_level * THRESHOLD_GAIN);           //the threshold can not go below the minimum

  //a peak is where the previous sample was rising and is now no longer rising
  const bool peak_found =
      previous_filtered_acceleration > older_filtered_acceleration &&
      previous_filtered_acceleration >= filtered_acceleration &&
      previous_filtered_acceleration > threshold;

  //stores the previous values for the next sample
  older_filtered_acceleration = previous_filtered_acceleration;
  previous_filtered_acceleration = filtered_acceleration;

  //stop walking if there was no consistent step for a while
  if (walking && current_time_ms - last_motion_ms > WALK_TIMEOUT_MS) {
    walking = false;
    candidate_count = 0;
    last_peak_ms = 0;
    previous_interval_ms = 0;
    cadence = 0;
  }

  //nothing more to do between peaks
  if (!peak_found) {
    return;
  }

  //the first peak only sets the timing reference
  if (last_peak_ms == 0) {
    last_peak_ms = current_time_ms;
    candidate_count = 1;
    return;
  }

  //calculates how much time has passed since the last accepted peak
  const uint32_t interval_ms = current_time_ms - last_peak_ms;

  //too soon, it is part of the same step, so it is ignored and the reference stays the same
  if (interval_ms < MIN_INTERVAL_MS) {
    return;
  }

  //too long, the rhythm is broken, so this peak starts a new candidate sequence
  if (interval_ms > MAX_INTERVAL_MS) {
    walking = false;
    candidate_count = 1;
    previous_interval_ms = 0;
    last_peak_ms = current_time_ms;
    return;
  }

  //check if the interval is similar to the previous one
  const bool interval_consistent =
      previous_interval_ms == 0 ||
      fabsf((float)interval_ms - (float)previous_interval_ms) <= CONSISTENCY * previous_interval_ms;

  last_peak_ms = current_time_ms;                   //this peak is the new timing reference

  //if the rhythm is not consistent, start a new candidate sequence
  if (!interval_consistent) {
    walking = false;
    candidate_count = 1;
    previous_interval_ms = 0;
    return;
  }

  //store the consistent interval and calculate the number of steps per minute
  previous_interval_ms = interval_ms;
  last_motion_ms = current_time_ms;
  cadence = 60000.0f / interval_ms;                 //one step per interval, per minute

  //three consistent peaks confirm walking, credit them together
  if (!walking) {
    candidate_count = candidate_count + 1;
    if (candidate_count >= 3) {
      walking = true;
      count = count + candidate_count;
    }
    return;
  }

  //already walking: every consistent peak is one step
  count = count + 1;
}
