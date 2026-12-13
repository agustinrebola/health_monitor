#include "Steps.h"                //class declaration
#include <math.h>                 //library for sqrtf and fabsf

//settings used to search for the stride, one stride is two steps
static const int WINDOW = 300;                    //samples compared each time, 3 s
static const int MIN_LAG = 80;                    //shortest stride, 0.8 s = 150 steps per minute, so one step is not taken for a stride
static const int MAX_LAG = 220;                   //longest stride, 2.2 s = 55 steps per minute
static const int SCAN_EVERY = 100;                //search for the stride once per second
static const float DOUBLE_MARGIN = 0.1f;          //a lag twice as long that scores nearly as well is the real stride

//limits used to decide if the arm swing is walking
static const float MIN_CORRELATION = 0.15f;       //how well the arm movement must repeat
static const float MIN_ROTATION_DPS = 25.0f;      //walking swings the wrist, taps on a table barely turn it (10-17)
static const float LAG_TOLERANCE = 0.15f;         //two searches agree if their strides are within 15%
static const int MAX_HELD_SECONDS = 3;            //steps of uncertain seconds are kept this long, waiting for walking to be confirmed

//start from a clean state
Steps::Steps() {
  reset();
}

//resets the count and all the variables used to detect steps
void Steps::reset() {

  //clear the stored acceleration
  for (int i = 0; i < HISTORY; i++) {
    ax_history[i] = 0;
    ay_history[i] = 0;
    az_history[i] = 0;
  }
  history_write_index = 0;
  history_sample_count = 0;

  //clear the variables used to decide if the arm is swinging like walking
  samples_since_scan = 0;
  rotation_sum = 0;
  last_lag = 0;
  step_credit = 0;
  held_steps = 0;
  held_seconds = 0;

  //clear the results
  count = 0;
  walking = false;
  cadence = 0;
}

/*
compares the last 3 s of acceleration with the same movement shifted back by lag
samples, on all three axes together. 1.0 means the arm repeats the movement exactly
after lag samples, 0 means there is no relation. at the wrist the arm swing repeats
once per stride, so the best lag is the time of two steps
*/
float Steps::correlation(int lag) {
  const float* axes[3] = {ax_history, ay_history, az_history};

  //sums used to calculate the correlation, added up over the three axes
  float sum_xy = 0;
  float sum_xx = 0;
  float sum_yy = 0;

  for (int axis = 0; axis < 3; axis++) {
    const float* history = axes[axis];

    //averages of the newer window and of the window lag samples earlier
    float newer_sum = 0;
    float older_sum = 0;
    for (int i = 0; i < WINDOW; i++) {
      int newer_index = history_write_index - 1 - i;
      if (newer_index < 0) {
        newer_index = newer_index + HISTORY;
      }
      int older_index = newer_index - lag;
      if (older_index < 0) {
        older_index = older_index + HISTORY;
      }
      newer_sum = newer_sum + history[newer_index];
      older_sum = older_sum + history[older_index];
    }
    const float newer_mean = newer_sum / WINDOW;
    const float older_mean = older_sum / WINDOW;

    //how much both windows vary together, and how much each one varies
    for (int i = 0; i < WINDOW; i++) {
      int newer_index = history_write_index - 1 - i;
      if (newer_index < 0) {
        newer_index = newer_index + HISTORY;
      }
      int older_index = newer_index - lag;
      if (older_index < 0) {
        older_index = older_index + HISTORY;
      }
      const float newer = history[newer_index] - newer_mean;
      const float older = history[older_index] - older_mean;
      sum_xy = sum_xy + newer * older;
      sum_xx = sum_xx + newer * newer;
      sum_yy = sum_yy + older * older;
    }
  }

  //a window that does not move has nothing to compare
  if (sum_xx <= 0 || sum_yy <= 0) {
    return 0;
  }
  return sum_xy / sqrtf(sum_xx * sum_yy);
}

/*
processes one IMU sample, 100 times per second:
stores the acceleration, and once per second searches for the stride.
if the arm swing repeats, the wrist is turning and the stride agrees with the
previous search, the second counts as walking and two steps per stride are added
*/
void Steps::update(float ax,
                   float ay,
                   float az,
                   float gx,
                   float gy,
                   float gz) {

  //store the acceleration of each axis and keep track of how many samples were collected
  ax_history[history_write_index] = ax;
  ay_history[history_write_index] = ay;
  az_history[history_write_index] = az;
  history_write_index = (history_write_index + 1) % HISTORY;
  if (history_sample_count < HISTORY) {
    history_sample_count = history_sample_count + 1;
  }

  //add up how fast the wrist turns, to calculate the average over the second
  rotation_sum = rotation_sum + sqrtf(gx * gx + gy * gy + gz * gz);
  samples_since_scan = samples_since_scan + 1;

  //check if a second has passed and enough samples have been collected to search for the stride
  if (samples_since_scan < SCAN_EVERY) {
    return;
  }
  const float rotation_average = rotation_sum / samples_since_scan;
  samples_since_scan = 0;
  rotation_sum = 0;
  if (history_sample_count < HISTORY) {
    return;
  }

  //find the stride where the arm movement repeats best
  float best_correlation = -1;
  int lag = 0;
  for (int candidate_lag = MIN_LAG; candidate_lag <= MAX_LAG; candidate_lag++) {
    const float score = correlation(candidate_lag);
    if (score > best_correlation) {
      best_correlation = score;
      lag = candidate_lag;
    }
  }

  //one step repeats part of the arm movement too: if twice the lag repeats nearly as well,
  //the lag found was one step, and the stride is twice as long
  if (lag * 2 <= MAX_LAG) {
    const float double_correlation = correlation(lag * 2);
    if (double_correlation >= best_correlation - DOUBLE_MARGIN) {
      lag = lag * 2;
      best_correlation = double_correlation;
    }
  }

  //check if the stride agrees with the one found by the previous search
  const bool stride_agrees =
      last_lag != 0 &&
      fabsf((float)(lag - last_lag)) <= LAG_TOLERANCE * last_lag;
  last_lag = lag;                                    //stores the stride for the next search

  //walking: the movement repeats, the wrist is swinging and the stride is steady
  walking = best_correlation >= MIN_CORRELATION &&
            rotation_average >= MIN_ROTATION_DPS &&
            stride_agrees;

  //if this second is not walking, no steps are added now
  if (!walking) {
    cadence = 0;

    //the wrist is swinging but the rhythm was not clear: hold this second's steps,
    //they are added if walking is confirmed within 3 s, a single uneven step should not lose them
    if (rotation_average >= MIN_ROTATION_DPS && held_seconds < MAX_HELD_SECONDS) {
      held_steps = held_steps + 200.0f / lag;
      held_seconds = held_seconds + 1;
    } else {
      held_steps = 0;                                //no swinging, or held too long: it was not walking
      held_seconds = 0;
    }
    return;
  }

  //two steps per stride: steps per minute = 2 * 100 samples/s * 60 s / lag
  cadence = 12000.0f / lag;

  //add the steps of this second and of the held seconds, keeping the part below one step for the next second
  step_credit = step_credit + 200.0f / lag + held_steps;
  held_steps = 0;
  held_seconds = 0;
  while (step_credit >= 1.0f) {
    count = count + 1;
    step_credit = step_credit - 1.0f;
  }
}
