#include "MAX30102.h"             //class declaration

#define MAX30102_ADDR 0x57                   //fixed I2C address

static const uint8_t LED_CURRENT = 0xC8;          //200 = 40 mA per LED: more light makes the pulse stand out from the sensor noise

//start with zeros until init and the first read
MAX30102::MAX30102() {
  sensor_present = false;

  //set the initial value of the readings
  red = 0;
  ir = 0;
  overflows = 0;
}

//write one register, true if the sensor answered
bool MAX30102::write_register(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(MAX30102_ADDR);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

//read one register, 0 on failure
uint8_t MAX30102::read_register(uint8_t reg) {
  Wire.beginTransmission(MAX30102_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) {    //false keeps the bus for the read that follows
    return 0;
  }

  //check if the byte arrived
  if (Wire.requestFrom(MAX30102_ADDR, 1) != 1) {
    return 0;
  }
  return Wire.read();
}

/*
checks the part ID, resets the sensor
and starts red + IR sampling at 100 Hz, 18-bit
*/
bool MAX30102::init() {
  //check the part ID, if it is not 0x15 this is not a MAX30102 or the bus is not working
  if (read_register(0xFF) != 0x15) {
    return false;
  }

  //reset all registers and wait for the sensor to finish
  write_register(0x09, 0x40);                //reset
  delay(10);

  //configure the sensor, sampling starts with the last write
  //if any write fails, the rest are skipped and the sensor is marked as not present
  sensor_present = write_register(0x04, 0) &&               //FIFO write pointer
                   write_register(0x05, 0) &&               //FIFO overflow counter
                   write_register(0x06, 0) &&               //FIFO read pointer
                   write_register(0x08, 0x00) &&            //no averaging, no rollover
                   write_register(0x0A, 0x67) &&            //16384 nA range so the brighter LED does not saturate, 100 samples/s, 411 us pulse, 18-bit
                   write_register(0x0C, LED_CURRENT) &&     //red LED
                   write_register(0x0D, LED_CURRENT) &&     //IR LED
                   write_register(0x09, 0x03);              //SpO2 mode: red + IR
  return sensor_present;
}

//samples waiting in the 32-entry FIFO
uint8_t MAX30102::available() {
  //if the sensor is not working, there is nothing to read
  if (!sensor_present) {
    return 0;
  }

  //the FIFO filled up while the loop was busy. a full FIFO has write == read, which
  //looks empty, so it would never be read again. clear it and start fresh
  if (read_register(0x05) != 0) {
    write_register(0x04, 0);                 //FIFO write pointer
    write_register(0x05, 0);                 //FIFO overflow counter
    write_register(0x06, 0);                 //FIFO read pointer
    overflows = overflows + 1;              //counts overflow events so the sketch can restart the pulse calculations
    return 0;
  }

  //distance from the read pointer to the write pointer, wrapping at 32
  const uint8_t write_pointer = read_register(0x04);
  const uint8_t read_pointer = read_register(0x06);
  return (write_pointer - read_pointer) & 0x1F;   //& 0x1F keeps the low 5 bits, so a negative difference wraps to the right count
}

//read one sample from the FIFO into red and ir
bool MAX30102::read() {
  Wire.beginTransmission(MAX30102_ADDR);
  Wire.write(0x07);                          //FIFO data register
  if (Wire.endTransmission(false) != 0) {    //false keeps the bus for the read that follows
    return false;
  }

  //check if all 6 bytes arrived
  if (Wire.requestFrom(MAX30102_ADDR, 6) != 6) {
    return false;
  }

  uint8_t sample_bytes[6];                   //3 bytes red, then 3 bytes IR
  for (int i = 0; i < 6; i++) {
    sample_bytes[i] = Wire.read();
  }

  //join each 3 bytes and keep the low 18 bits
  red = (((uint32_t)sample_bytes[0] << 16) | ((uint32_t)sample_bytes[1] << 8) | sample_bytes[2]) & 0x3FFFF;
  ir = (((uint32_t)sample_bytes[3] << 16) | ((uint32_t)sample_bytes[4] << 8) | sample_bytes[5]) & 0x3FFFF;
  return true;
}
