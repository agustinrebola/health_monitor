#ifndef HEARTRATE_H
#define HEARTRATE_H

#include <stdint.h>               //library for the fixed size integer types

//heart rate from how often the IR pulse waveform repeats
class HeartRate{
  private:
    static const int HISTORY = 400;          //number of samples stored in the history, 4 s at 100 Hz

    //variables used to filter the IR signal
    float IR_baseline;                       //keeps track of the slow baseline of the IR signal
    float drift_filter1;                     //first filter used to remove slow changes caused by the wrist
    float drift_filter2;                     //second filter used to remove slow changes caused by the wrist
    float pulse_signal;                      //contains the filtered pulse signal
    float pulse_signal_energy;               //keeps track of the average of the pulse signal squared

    //variables used to store the previous samples of the pulse signal
    float pulse_signal_history[HISTORY];     //ring buffer with the last 4 s of the pulse signal
    int history_write_index;                 //position where the next sample is stored
    int history_sample_count;                //number of samples stored in the history so far

    //variables used to determine if the heart rate is valid
    int samples_since_scan;                  //samples since the last search for the period
    int last_lag;                            //period found by the previous scan
    int stable_scans;                        //number of scans in a row that agree on the period
    int scans_since_valid;                   //number of scans since a heart rate was accepted

    float correlation(int lag);

  public:
    float bpm;                              //calculated heart rate, only meaningful when valid
    bool valid;                              //keeps track if the heart rate is valid
    bool contact;                            //keeps track if the sensor is against the skin
    float amplitude;                         //size of the pulse signal in ADC counts

    HeartRate();

    void reset();
    void update(uint32_t ir);
};

#endif
