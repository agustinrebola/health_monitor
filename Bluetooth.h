#ifndef BLUETOOTH_H
#define BLUETOOTH_H

#include <Arduino.h>              //library for the Arduino types and millis
#include <NimBLEDevice.h>         //library to use bluetooth low energy
#include "HeartRate.h"           //pulse diagnostics sent separately from the snapshot

/*
one BLE service with one 20-byte notify characteristic, using NimBLE-Arduino.
the packet layout is what the iPhone app expects
*/
class Bluetooth{
  private:
    //NimBLE calls these when a phone connects or leaves
    class ServerCallbacks : public NimBLEServerCallbacks {
      private:
        Bluetooth& owner;                    //where to store the connection state
      public:
        ServerCallbacks(Bluetooth& bluetooth) : owner(bluetooth) {}
        void onConnect(NimBLEServer* server, NimBLEConnInfo& info) override;
        void onDisconnect(NimBLEServer* server, NimBLEConnInfo& info, int reason) override;
    };

    //variables used to keep track of the connection and the packets
    bool phone_connected;                    //keeps track if a phone is connected
    uint32_t sequence_number;                //counts the packets sent
    NimBLECharacteristic* snapshot;          //the characteristic the phone reads
    NimBLECharacteristic* diagnostics;       //signal quality measurements for troubleshooting
    ServerCallbacks callbacks;              //keeps track of when the phone connects or disconnects
    int silent_checks;                       //checks in a row with no phone connected and no advertising

  public:
    Bluetooth();

    void init(const char* name);
    void send(uint32_t steps,
              uint16_t cadence,
              bool walking,
              uint8_t heart_rate_bpm,
              bool heart_rate_valid,
              bool contact,
              uint8_t spo2_percent,
              bool spo2_valid,
              bool imu_present,
              bool ppg_present);

    bool is_connected();
    void keep_advertising();
    void send_diagnostics(const HeartRate& heart);
};

#endif
