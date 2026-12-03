#include "IMU.h"                  //class declaration

#define MPU6050_ADDR 0x68                    //I2C address with AD0 low

//start with zeros until init and the first read
IMU::IMU() {
  sensor_present = false;

  //set the initial value of the readings
  ax = 0;
  ay = 0;
  az = 0;
  gx = 0;
  gy = 0;
  gz = 0;
}

//write one register, true if the sensor answered
bool IMU::write_register(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(MPU6050_ADDR);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

//wake the sensor and set 100 Hz output, +/-4 g, +/-500 dps
//if any write fails, the rest are skipped and the sensor is marked as not present
bool IMU::init() {
  sensor_present = write_register(0x6B, 0x01) &&     //wake up, clock from gyro PLL
                   write_register(0x1A, 0x03) &&     //low-pass filter ~44 Hz
                   write_register(0x19, 0x09) &&     //1 kHz / (9 + 1) = 100 Hz
                   write_register(0x1B, 0x08) &&     //gyro +/-500 dps
                   write_register(0x1C, 0x08);       //accel +/-4 g
  return sensor_present;
}

/*
reads acceleration and rotation in one go
and converts them to g and degrees per second,
returns false if the sensor did not answer
*/
bool IMU::read() {
  //if the sensor is not working, do not try to read it
  if (!sensor_present) {
    return false;
  }

  //ask for all 14 data bytes in one burst so the axes come from the same moment
  Wire.beginTransmission(MPU6050_ADDR);
  Wire.write(0x3B);                          //first data register
  if (Wire.endTransmission(false) != 0) {    //false keeps the bus for the read that follows
    return false;
  }

  //check if all 14 bytes arrived
  if (Wire.requestFrom(MPU6050_ADDR, 14) != 14) {
    return false;
  }

  //each value is two bytes, high byte first
  int16_t raw[7];                            //ax ay az temp gx gy gz
  for (int i = 0; i < 7; i++) {
    const uint8_t high_byte = Wire.read();
    const uint8_t low_byte = Wire.read();
    raw[i] = (int16_t)((high_byte << 8) | low_byte);   //join both bytes, the cast makes it a signed value
  }

  //convert acceleration to g and rotation to degrees per second, skipping temperature
  ax = raw[0] / 8192.0f;                     //8192 LSB per g at +/-4 g
  ay = raw[1] / 8192.0f;
  az = raw[2] / 8192.0f;
  gx = raw[4] / 65.5f;                       //65.5 LSB per dps at +/-500 dps
  gy = raw[5] / 65.5f;
  gz = raw[6] / 65.5f;
  return true;
}
