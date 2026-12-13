#ifndef STEPS_H
#define STEPS_H
#include <stdint.h>            

//step counter from the rhythm of the arm swing: two steps for every stride
class Steps{
  private:
    static const int HISTORY = 520;                  //samples stored per axis: the 3 s window plus the longest stride

    //last 5.2 s of acceleration on each axis, used to find the stride rhythm
    float ax_history[HISTORY];                       //store all samples in an array the size of HISTORY
    float ay_history[HISTORY];                       
    float az_history[HISTORY];                       
    int history_write_index;                         //index used to traverse the history arrays
    int history_sample_count;                        //number of samples stored so far

    //used to decide is arm is swining and if the movement is walking
    int samples_since_scan;                          //samples since the last search for the stride
    float rotation_sum;                              //sum of the rotation since the last search, in degrees per second
    int last_lag;                                    //stride found by the previous search
    float steps_not_added;                           //steps counted but not yet added to count, below one
    float failed_steps;                              //steps of swinging seconds that failed the rhythm check
    int held_seconds;                                //number of seconds whose steps are held

    float correlation(int lag);

  public:
    uint32_t count;                                  //steps since boot
    bool walking;                                    //keeps track if walking is confirmed
    float cadence;                                   //steps per minute while walking

    Steps();

    void reset();
    void update(float ax,
                float ay,
                float az,
                float gx,
                float gy,
                float gz);
};

#endif
