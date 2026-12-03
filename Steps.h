#ifndef STEPS_H
#define STEPS_H

#include <stdint.h>               //library for the fixed size integer types

//step counter on acceleration magnitude with cadence confirmation
class Steps{
  private:
    //variables used to filter the acceleration
    float gravity_baseline;                          //slow average of the magnitude, about 1 g because of gravity
    float filtered_acceleration;                     //smoothed acceleration with gravity removed
    float previous_filtered_acceleration;            //filtered acceleration one sample ago
    float older_filtered_acceleration;               //filtered acceleration two samples ago
    float noise_level;                               //slow average of how much the arm is moving
    float threshold;                                 //height a peak must exceed to be a step

    //variables used to keep track of the timing of the steps
    uint32_t last_peak_ms;                           //time of the last accepted peak, 0 means none yet
    uint32_t last_motion_ms;                         //time of the last consistent peak
    uint32_t previous_interval_ms;                   //time between the last two peaks
    uint8_t candidate_count;                         //consistent peaks seen so far

  public:
    uint32_t count;                                  //steps since boot
    bool walking;                                   //keeps track if walking is confirmed
    float cadence;                                   //steps per minute while walking

    Steps();

    void reset();
    void update(float ax, float ay, float az, uint32_t current_time_ms);
};

#endif
