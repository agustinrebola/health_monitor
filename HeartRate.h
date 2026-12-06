#ifndef HEARTRATE_H
#define HEARTRATE_H

#include <stdint.h>               //library for the fixed size integer types

//heart rate from the time between beats, holding the last value through movement
class HeartRate{
  private:
    static const int AVERAGE_SAMPLES = 10;   //samples in the rolling average, 0.1 s: recovers quickly after movement, the 4 Hz ripple is only weakened
    static const int BEAT_HALF_WIDTH = 20;   //a beat must be the lowest point within 0.2 s on each side
    static const int BEAT_WINDOW = 41;       //samples looked at for one beat: 0.2 s before, the beat, 0.2 s after
    static const int GAP_COUNT = 5;          //number of gaps between beats used for the median
    static const int CHANGE_GAPS = 3;        //ignored gaps in a row that agree, needed to accept a new rate

    //variables used to filter the IR signal
    float IR_baseline;                       //keeps track of the slow baseline of the IR signal
    float drift_filter1;                     //first filter used to remove slow changes caused by the wrist
    float drift_filter2;                     //second filter used to remove slow changes caused by the wrist
    float pulse_signal;                      //contains the filtered pulse signal
    float pulse_signal_energy;               //keeps track of the average of the pulse signal squared

    //variables used for the rolling average of the pulse signal
    float average_history[AVERAGE_SAMPLES];  //last 0.1 s of the pulse signal
    int average_write_index;                 //position where the next sample is stored
    float averaged_pulse_signal;             //average of the last 0.1 s, this is what gets analysed

    //variables used to find the beats
    float beat_window[BEAT_WINDOW];          //last 0.41 s of the averaged pulse signal
    int window_write_index;                  //position where the next sample is stored
    int32_t sample_number;                   //samples since reset, used as the time of each beat
    int32_t last_beat_sample;                //sample number of the last beat, -1 when there is none to measure from
    int32_t samples_since_gap;               //samples since a new gap between beats was added

    //gaps between beats, the heart rate comes from their median
    int beat_gaps[GAP_COUNT];                //last gaps between beats, in samples
    int gap_write_index;                     //position where the next gap is stored
    int gap_count;                           //number of gaps stored so far

    //gaps ignored because they were too far from the heart rate shown
    int ignored_gaps[CHANGE_GAPS];           //last ignored gaps that agree with each other
    int ignored_count;                       //number of ignored gaps in a row that agree

    bool find_beat();
    void store_gap(int gap);
    float median_gap();
    void forget_beats();

  public:
    //values sent to the phone for troubleshooting
    uint8_t diagnostic_reason;               //0 settling, 1 no contact, 2 weak, 3 clipped, 6 confirming, 7 accepted, 8 moving
    float diagnostic_beat_strength;          //strength of the last beat: its depth divided by the pulse size
    int diagnostic_gap;                      //last gap between beats in samples
    float baseline() const { return IR_baseline; }

    //results
    float bpm;                               //calculated heart rate, only meaningful when valid
    bool valid;                              //keeps track if the heart rate is valid
    bool contact;                            //keeps track if the sensor is against the skin
    float amplitude;                         //size of the pulse signal in ADC counts

    HeartRate();

    void reset();
    void update(uint32_t ir,
                bool wrist_moving);
};

#endif
