#ifndef IMU_H
#define IMU_H

#include <Arduino.h>            
#include <Wire.h>            

class IMU{
    private:
        bool sensor_present;                     //sensor answered at init

        bool write_register(uint8_t reg, uint8_t value);

    public:
		float ax;                               //acceleration along the x axis in g
		float ay;                               
		float az;                               
		float gx;                               //rotations around eahc axis
		float gy;                               
		float gz;                               

		IMU();

		bool init();
		bool read();
};

#endif
