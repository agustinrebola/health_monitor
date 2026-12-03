#ifndef MAX30102_H
#define MAX30102_H

#include <Arduino.h>              //library for the Arduino types
#include <Wire.h>                 //library to use I2C

//MAX30102 pulse sensor over I2C
class MAX30102{
  private:
    bool sensor_present;                     //sensor answered at init

    bool write_register(uint8_t reg, uint8_t value);
    uint8_t read_register(uint8_t reg);

  public:
    uint32_t red;                            //latest red sample in 18-bit ADC counts
    uint32_t ir;                             //latest IR sample in 18-bit ADC counts
    uint32_t overflows;                      //times the FIFO filled up and was cleared

    MAX30102();

    bool init();
    uint8_t available();
    bool read();
};

#endif
