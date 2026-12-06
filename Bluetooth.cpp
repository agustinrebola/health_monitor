#include "Bluetooth.h"            //class declaration
#include <string.h>               //copies float bytes into the diagnostic packet

//IDs of the service and the characteristic, they must match WatchProtocol in the iPhone app
#define SERVICE_UUID  "f0a1c001-0cb6-4f90-9c6c-4af42ca31f01"
#define SNAPSHOT_UUID "f0a1c002-0cb6-4f90-9c6c-4af42ca31f01"
#define DIAGNOSTIC_UUID "f0a1c003-0cb6-4f90-9c6c-4af42ca31f01"

//split the 32 bit value into 4 bytes to send it through bluetooth, low byte first
static void create_32_bit_value(uint8_t* destination, uint32_t value) {
  destination[0] = value;                    //bits 0-7, the higher bits do not fit in a byte and are dropped
  destination[1] = value >> 8;               //bits 8-15
  destination[2] = value >> 16;              //bits 16-23
  destination[3] = value >> 24;              //bits 24-31
}

//nothing is created until init
Bluetooth::Bluetooth() : callbacks(*this) {
  phone_connected = false;
  sequence_number = 0;
  snapshot = nullptr;
  diagnostics = nullptr;
  silent_checks = 0;
}

//a phone connected
void Bluetooth::ServerCallbacks::onConnect(NimBLEServer* server, NimBLEConnInfo& info) {
  owner.phone_connected = true;
}

//the phone left
void Bluetooth::ServerCallbacks::onDisconnect(NimBLEServer* server, NimBLEConnInfo& info, int reason) {
  owner.phone_connected = false;             //advertising restarts because it is enabled during init
}

//initialize the bluetooth, create the service and characteristic, and advertise
void Bluetooth::init(const char* name) {
  NimBLEDevice::init(name);                  //starts bluetooth with the device name

  //create the server and tell it which functions to call on connect and disconnect
  NimBLEServer* server = NimBLEDevice::createServer();
  server->setCallbacks(&callbacks);
  server->advertiseOnDisconnect(true);      //let the phone find the watch again after a disconnect

  //the phone reads the snapshot or gets notified when it changes
  NimBLEService* service = server->createService(SERVICE_UUID);
  //combine the flags so the phone can read the value and receive notifications
  snapshot = service->createCharacteristic(
    SNAPSHOT_UUID,
    NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  //the diagnostic channel supports reads and notifications using the same property flags
  diagnostics = service->createCharacteristic(
    DIAGNOSTIC_UUID,
    NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  service->start();

  //advertise the name and service so the phone can find the watch
  NimBLEAdvertising* advertising = NimBLEDevice::getAdvertising();
  //put the name in the scan response so the service UUID fits in the advertising packet
  advertising->enableScanResponse(true);
  advertising->setName(name);
  advertising->addServiceUUID(SERVICE_UUID);
  advertising->start();
}

/*
builds the 20-byte packet and sends the information to the phone:
  0 version  1 flags  2 activity  3 quality  4-7 sequence  8-11 uptime ms
  12-15 steps  16-17 cadence  18 heart rate  19 SpO2
*/
void Bluetooth::send(uint32_t steps,
                     uint16_t cadence,
                     bool walking,
                     uint8_t heart_rate_bpm,
                     bool heart_rate_valid,
                     bool contact,
                     uint8_t spo2_percent,
                     bool spo2_valid,
                     bool imu_present,
                     bool ppg_present) {
  uint8_t packet[20] = {};                   //all bytes start at 0
  packet[0] = 1;                             //protocol version

  //one bit per flag: each flag that is true sets its own bit in byte 1
  packet[1] = 0;
  if (imu_present)        packet[1] |= 1;    //IMU is present
  if (ppg_present)        packet[1] |= 2;    //PPG is present
  if (heart_rate_valid)   packet[1] |= 4;    //heart rate is valid
  if (contact)            packet[1] |= 8;    //contact with skin detected
  if (spo2_valid)         packet[1] |= 16;   //blood oxygen is valid

  //activity: 2 walking, 1 stationary
  if (walking) {
    packet[2] = 2;
  } else {
    packet[2] = 1;
  }

  //pulse quality: 0 no contact, 2 pulse seen, 3 heart rate valid
  if (!contact) {
    packet[3] = 0;
  } else if (heart_rate_valid) {
    packet[3] = 3;
  } else {
    packet[3] = 2;
  }

  //the sequence number goes in the packet first, then it is increased for the next packet
  create_32_bit_value(packet + 4, sequence_number);
  sequence_number = sequence_number + 1;

  create_32_bit_value(packet + 8, millis());   //time since boot in ms
  create_32_bit_value(packet + 12, steps);     //steps since boot

  //cadence as a 16 bit value, low byte first
  packet[16] = cadence;
  packet[17] = cadence >> 8;

  //heart rate in bpm and oxygen in percent, 0 if not valid
  if (heart_rate_valid) {
    packet[18] = heart_rate_bpm;
  } else {
    packet[18] = 0;
  }
  if (spo2_valid) {
    packet[19] = spo2_percent;
  } else {
    packet[19] = 0;
  }

  //store the packet so a phone can read it, and push it if a phone is listening
  snapshot->setValue(packet, sizeof(packet));
  if (phone_connected) {
    snapshot->notify();
  }
}

//keeps track if a phone is connected right now
bool Bluetooth::is_connected() {
  return phone_connected;
}

/*
called once per second. advertising was seen to stop with no phone connected,
and then nothing can find the watch. if that lasts two checks in a row (so it is
not just a connection being set up), advertising is started again
*/
void Bluetooth::keep_advertising() {
  NimBLEAdvertising* advertising = NimBLEDevice::getAdvertising();

  //if a phone is connected or the watch is advertising, everything is fine
  if (phone_connected || advertising->isAdvertising()) {
    silent_checks = 0;
    return;
  }
  silent_checks = silent_checks + 1;

  //if the watch has been silent for two checks, start advertising again
  if (silent_checks >= 2) {
    advertising->start();
    silent_checks = 0;
  }
}

/*
sends a separate 20-byte packet with the heart rate troubleshooting values,
so the snapshot packet the app already decodes stays the same:
  0 version  1 reason  2 last gap  3 valid  4-7 uptime ms
  8-11 IR baseline  12-15 amplitude  16-19 beat strength
*/
void Bluetooth::send_diagnostics(const HeartRate& heart) {
  uint8_t packet[20] = {};                   //all bytes start at 0

  //the small values, one byte each
  packet[0] = 1;                             //diagnostic format version
  packet[1] = heart.diagnostic_reason;       //why there is or is not a heart rate
  packet[2] = heart.diagnostic_gap;          //last gap between beats in samples, at most 150 so it fits
  packet[3] = heart.valid;                   //1 if the heart rate is valid
  create_32_bit_value(packet + 4, millis()); //time since boot in ms

  //the three measurements are floats: ESP32 floats use four IEEE 754 bytes in little-endian order
  const float baseline = heart.baseline();
  memcpy(packet + 8, &baseline, 4);
  memcpy(packet + 12, &heart.amplitude, 4);
  memcpy(packet + 16, &heart.diagnostic_beat_strength, 4);

  //store the packet so a phone can read it, and push it if a phone is listening
  diagnostics->setValue(packet, sizeof(packet));
  if (phone_connected) {
    diagnostics->notify();
  }
}
