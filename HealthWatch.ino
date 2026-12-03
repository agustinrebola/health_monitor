#include <Wire.h>                 //library to use I2C
#include "src/IMU.h"              //library to use gyro & accelerometer
#include "src/MAX30102.h"         //library to use heart rate sensor
#include "src/Steps.h"            //library to calculate steps from accelerometer
#include "src/HeartRate.h"        //library to calculate heart rate from MAX30102
#include "src/SpO2.h"             //library to calculate blood oxygen from MAX30102
#include "src/Bluetooth.h"        //library to send data to phone

//how often each job runs
static const uint32_t IMU_PERIOD_US = 10000;      //100 Hz IMU readout
static const uint32_t BLE_PERIOD_MS = 500;        //2 Hz phone update

IMU imu;                //inertial measurement unit is gyro and accelerometer combined
MAX30102 ppg;           //photoplethysmography sensor is the heart rate sensor
Steps steps;            //counts steps from the accelerometer data
HeartRate heart;        //calculates heart rate from the pulse data
SpO2 oxygen;            //estimates blood oxygen from the red and IR pulse data
Bluetooth ble;          //sends data to the phone via bluetooth

//keep track if each of the sensors is connected and working
bool imu_present = false;                //keeps track if the IMU initialized successfully
bool ppg_present = false;                //keeps track if the PPG initialized successfully

//keep track of when each job is due next
uint32_t next_imu_time_us = 0;
uint32_t next_ble_time_ms = 0;

/*
runs once at power up:
starts the I2C bus, checks that both sensors answer,
and starts bluetooth so the phone can find the watch
*/
void setup() {
  Wire.begin(21, 22);                   //initializes the I2C connection, SDA on pin 21, SCL on pin 22
  Wire.setClock(400000);                //sets the I2C frequency to 400 kHz so reads are quick

  //initialize both sensors and check if they are working
  imu_present = imu.init();             //initializes the IMU and checks if it is working
  ppg_present = ppg.init();             //initializes the PPG and checks if it is working

  //initialize the bluetooth and set the first reading time
  ble.init("HealthWatch");
  next_imu_time_us = micros();
}

/*
main program loop that does 3 things:
reads the IMU and PPG sensors at the expected rates,
updates the step counter, heart rate and blood oxygen calculations,
and sends data to the phone via bluetooth at the specified interval
*/
void loop() {
  //if enough time has passed for the IMU to read, read it and feed the step counter
  const uint32_t current_time_us = micros();
  if ((int32_t)(current_time_us - next_imu_time_us) >= 0) {
    next_imu_time_us = next_imu_time_us + IMU_PERIOD_US;   //the next reading is exactly one period later

    //if the loop fell behind by more than one period, resync the time for the next reading
    if ((int32_t)(current_time_us - next_imu_time_us) >= 0) {
      next_imu_time_us = current_time_us + IMU_PERIOD_US;
    }

    //read the sensor, and only if it answered give the acceleration to the step counter
    if (imu.read()) {
      steps.update(imu.ax, imu.ay, imu.az, millis());
    }
  }

  //read every pulse sample waiting in the sensor FIFO
  const uint32_t overflows_before = ppg.overflows;     //stores the overflow count to check later if one happened
  while (ppg.available() && ppg.read()) {
    heart.update(ppg.ir);                               //heart rate uses the IR signal
    oxygen.update(ppg.red, ppg.ir, heart.valid);        //oxygen only while the pulse is clear
  }

  //an overflow lost samples, so the waveform has a hole: start heart rate and oxygen over
  if (ppg.overflows != overflows_before) {
    heart.reset();
    oxygen.reset();
  }

  const uint32_t current_time_ms = millis();

  //if enough time has passed, send the latest values to the phone
  //heart rate and oxygen are rounded to whole numbers by adding 0.5 before cutting the decimals
  if ((int32_t)(current_time_ms - next_ble_time_ms) >= 0) {
    next_ble_time_ms = current_time_ms + BLE_PERIOD_MS;
    ble.send(
      steps.count,
      (uint16_t)steps.cadence,
      steps.walking,
      (uint8_t)(heart.bpm + 0.5f),
      heart.valid,
      heart.contact,
      (uint8_t)(oxygen.percent + 0.5f),
      oxygen.valid,
      imu_present,
      ppg_present);
  }
}
