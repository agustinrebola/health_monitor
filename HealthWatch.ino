#include <Wire.h>                 //library to use I2C
#include "src/IMU.h"              //library to use gyro & accelerometer
#include "src/MAX30102.h"         //library to use heart rate sensor
#include "src/Steps.h"            //library to calculate steps from accelerometer
#include "src/HeartRate.h"        //library to calculate heart rate from MAX30102
#include "src/SpO2.h"             //library to calculate blood oxygen from MAX30102
#include "src/Bluetooth.h"        //library to send data to phone

//how often each job runs
static const uint32_t IMU_PERIOD_US = 10000;      //100 Hz IMU readout
static const uint32_t BLE_PERIOD_MS = 1000;       //1 Hz phone update, with the most common readings of that second
static const uint32_t PPG_RETRY_MS = 2000;        //if the pulse sensor did not answer, try to start it again every 2 s

//limits used to decide if the wrist is moving, the pulse is not measured while it moves
static const float MOTION_ACCELERATION_G = 0.15f; //acceleration this far from 1 g means the arm is moving
static const float MOTION_ROTATION_DPS = 40.0f;   //rotation faster than this means the wrist is turning
static const uint32_t MOTION_HOLD_MS = 1500;      //the filters need about 1.5 s to settle after a movement
static const bool PAUSE_WHEN_MOVING = false;      //false: keep measuring while the wrist moves, true: hold the readings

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
uint32_t next_ppg_retry_ms = 0;          //time of the next attempt to start the pulse sensor
uint32_t last_motion_time_ms = 0;        //time when the wrist was last seen moving

//count how many times each reading was seen during the current second
uint16_t heart_rate_counts[256];         //index is the heart rate in bpm, one count per pulse sample
uint16_t oxygen_counts[101];             //index is the SpO2 in percent, one count per pulse sample

//the once per second values sent to the phone
uint8_t heart_rate_bpm = 0;              //heart rate seen most often during the last second
bool heart_rate_valid = false;           //keeps track if there was any valid heart rate in the last second
uint8_t oxygen_percent = 0;              //SpO2 seen most often during the last second
bool oxygen_valid = false;               //keeps track if there was any valid SpO2 in the last second

/*
finds the reading that was counted most often during the last second,
and clears the counts so the next second starts from zero.
returns false if nothing was counted. on a tie, the lower reading wins
*/
bool most_common_reading(uint16_t counts[],
                         int size,
                         uint8_t& reading) {
  int best_index = -1;                   //no reading found yet
  uint16_t best_count = 0;

  //look at every possible reading and remember the one with the highest count
  for (int i = 0; i < size; i++) {
    if (counts[i] > best_count) {
      best_count = counts[i];
      best_index = i;
    }
    counts[i] = 0;                       //clears the count for the next second
  }

  //if nothing was counted there is no reading for this second
  if (best_index < 0) {
    return false;
  }
  reading = best_index;
  return true;
}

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

    //read the sensor, and only if it answered give the acceleration and rotation to the step counter
    if (imu.read()) {
      steps.update(
        imu.ax,
        imu.ay,
        imu.az,
        imu.gx,
        imu.gy,
        imu.gz);

      //size of the acceleration and of the rotation, from their three axes
      const float acceleration_magnitude = sqrtf(imu.ax * imu.ax + imu.ay * imu.ay + imu.az * imu.az);
      const float rotation_magnitude = sqrtf(imu.gx * imu.gx + imu.gy * imu.gy + imu.gz * imu.gz);

      //if the arm accelerates or the wrist turns, remember when it happened
      if (fabsf(acceleration_magnitude - 1.0f) > MOTION_ACCELERATION_G ||
          rotation_magnitude > MOTION_ROTATION_DPS) {
        last_motion_time_ms = millis();
      }
    }
  }

  //the wrist counts as moving until the filters have settled after the last movement,
  //but only if pausing during movement is turned on
  const bool wrist_moving = PAUSE_WHEN_MOVING && imu_present && millis() - last_motion_time_ms < MOTION_HOLD_MS;

  //the pulse sensor sometimes does not answer at power up: keep trying to start it
  if (!ppg_present && (int32_t)(millis() - next_ppg_retry_ms) >= 0) {
    next_ppg_retry_ms = millis() + PPG_RETRY_MS;
    ppg_present = ppg.init();
    heart.reset();                                      //no samples arrived until now, start the calculations clean
    oxygen.reset();
  }

  //read every pulse sample waiting in the sensor FIFO
  const uint32_t overflows_before = ppg.overflows;     //stores the overflow count to check later if one happened
  while (ppg.available() && ppg.read()) {
    heart.update(ppg.ir, wrist_moving);                 //heart rate uses the IR signal, held while the wrist moves
    oxygen.update(ppg.red, ppg.ir, heart.valid, wrist_moving);  //oxygen only while the pulse is clear, held while the wrist moves

    //count the current readings, rounded to whole numbers by adding 0.5 before cutting the decimals
    if (heart.valid) {
      const uint8_t rounded_bpm = (uint8_t)(heart.bpm + 0.5f);
      heart_rate_counts[rounded_bpm] = heart_rate_counts[rounded_bpm] + 1;
    }
    if (oxygen.valid) {
      uint8_t rounded_percent = (uint8_t)(oxygen.percent + 0.5f);
      if (rounded_percent > 100) {
        rounded_percent = 100;           //keeps the index inside the counts array
      }
      oxygen_counts[rounded_percent] = oxygen_counts[rounded_percent] + 1;
    }
  }

  //an overflow lost samples, so the waveform has a hole: start heart rate and oxygen over
  if (ppg.overflows != overflows_before) {
    heart.reset();
    oxygen.reset();
  }

  const uint32_t current_time_ms = millis();

  //once a second, pick the most common readings of that second and send them to the phone
  if ((int32_t)(current_time_ms - next_ble_time_ms) >= 0) {
    next_ble_time_ms = current_time_ms + BLE_PERIOD_MS;
    heart_rate_valid = most_common_reading(heart_rate_counts, 256, heart_rate_bpm);
    oxygen_valid = most_common_reading(oxygen_counts, 101, oxygen_percent);
    ble.send(
      steps.count,
      (uint16_t)steps.cadence,
      steps.walking,
      heart_rate_bpm,
      heart_rate_valid,
      heart.contact,
      oxygen_percent,
      oxygen_valid,
      imu_present,
      ppg_present);
    ble.send_diagnostics(heart);
    ble.keep_advertising();                           //makes sure the phone can always find the watch
  }

  //give background and idle tasks time to run between sensor checks
  delay(1);
}
