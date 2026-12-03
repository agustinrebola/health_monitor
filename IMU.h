#ifndef IMU_H
#define IMU_H

#include <Arduino.h>              //library for the Arduino types
#include <Wire.h>                 //library to use I2C

//MPU6050 accelerometer and gyroscope over I2C
class IMU{
  private:
    bool sensor_present;                     //sensor answered at init

    bool write_register(uint8_t reg, uint8_t value);

  public:
    float ax;                               //acceleration along the x axis in g
    float ay;                               //acceleration along the y axis in g
    float az;                               //acceleration along the z axis in g
    float gx;                               //rotation around the x axis in degrees per second
    float gy;                               //rotation around the y axis in degrees per second
    float gz;                               //rotation around the z axis in degrees per second

    IMU();

    bool init();
    bool read();
};

#endif
