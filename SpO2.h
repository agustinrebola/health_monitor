#ifndef SPO2_H
#define SPO2_H

#include <stdint.h>               //library for the fixed size integer types

/*
blood oxygen from how much the pulse shows in red light compared with IR.
uses a textbook formula, not calibrated for this sensor: an estimate only
*/
class SpO2{
  private:
    //variables used to filter the red signal
    float red_baseline;                      //keeps track of the slow baseline of the red signal
    float red_drift_filter1;                 //first filter used to remove slow changes in the red signal
    float red_drift_filter2;                 //second filter used to remove slow changes in the red signal
    float red_pulse_signal;                  //contains the filtered red pulse signal
    float red_pulse_energy;                  //keeps track of the average of the red pulse signal squared

    //variables used to filter the IR signal
    float IR_baseline;                       //keeps track of the slow baseline of the IR signal
    float IR_drift_filter1;                  //first filter used to remove slow changes in the IR signal
    float IR_drift_filter2;                  //second filter used to remove slow changes in the IR signal
    float IR_pulse_signal;                   //contains the filtered IR pulse signal
    float IR_pulse_energy;                   //keeps track of the average of the IR pulse signal squared

    //variables used to decide when to estimate
    int samples_seen;                        //samples since reset
    int samples_since_update;                //samples since the last estimate

    void filter(float signal,
                float& baseline,
                float& drift_filter1,
                float& drift_filter2,
                float& pulse_signal,
                float& pulse_energy);

  public:
    float percent;                          //oxygen saturation, only meaningful when valid
    bool valid;                              //keeps track if an estimate is accepted
    float ratio;                             //red pulse / IR pulse, each relative to its baseline

    SpO2();

    void reset();
    void update(uint32_t red, uint32_t ir, bool pulse_valid);
};

#endif
