#include "Bluetooth.h" 
#include <string.h>    

//IDs to match WatchProtocol the app
#define SERVICE_UUID  "f0a1c001-0cb6-4f90-9c6c-4af42ca31f01"
#define SNAPSHOT_UUID "f0a1c002-0cb6-4f90-9c6c-4af42ca31f01"
#define DIAGNOSTIC_UUID "f0a1c003-0cb6-4f90-9c6c-4af42ca31f01"

//create 32bit value from a 4-byte array, low byte first
static void create_32_bit_value(uint8_t* destination, uint32_t value) {
    destination[0] = value;                    //bits 0-7, the higher bits do not fit in a byte and are dropped
    destination[1] = value >> 8;               //bits 8-15
    destination[2] = value >> 16;              //bits 16-23
    destination[3] = value >> 24;              //bits 24-31
}

//nothing is created until init
Bluetooth::Bluetooth() : callbacks(*this) {
    phone_connected = false;                //keeps track if a phone is connected
    sequence_number = 0;                    //counts the packets sent, can be used to detect lost packets
    snapshot = nullptr;                     //
    diagnostics = nullptr;
    silent_checks = 0;
}

//phone connects
void Bluetooth::ServerCallbacks::onConnect(NimBLEServer* server, NimBLEConnInfo& info) {
    owner.phone_connected = true;
}

//the phone left
void Bluetooth::ServerCallbacks::onDisconnect(NimBLEServer* server, NimBLEConnInfo& info, int reason) {
    owner.phone_connected = false;             //advertising restarts because it is enabled during init
}

//initialize the bt; create the service and characteristic, and advertise
void Bluetooth::init(const char* name) {
  NimBLEDevice::init(name);                  //starts bt with the device name

  //creates server and tell it which functions to call on connect and disconnect
  NimBLEServer* server = NimBLEDevice::createServer();
  server->setCallbacks(&callbacks);
  server->advertiseOnDisconnect(true);      //let the phone find the health monitor again after a disconnect
  
  //the phone reads snapshot or gets notified when it changes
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
builds the 20-byte packet and sends the information to the phone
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
    packet[0] = 1;                             //not used anymore, but was used for troubleshooting

    //one bit per flag: each flag that is true sets its own bit in byte 1
    packet[1] = 0;
    if(imu_present == true){
      packet[1] |= 1;  
    }          
    if(ppg_present == true){        
      packet[1] |= 2;    
    }
    if(heart_rate_valid == true){   
        packet[1] |= 4;    
    }
    if(contact == true){            
      packet[1] |= 8;    
    }
    if (spo2_valid == true){         
      packet[1] |= 16;   
    }

    //not used naymore, but the app expects 1 for walking and 2 for not walking
    if (walking == true) {
      packet[2] = 2;
    } else {
      packet[2] = 1;
    }

    //pulse quality: 0 no contact, 2 pulse seen, 3 heart rate valid
    if (contact == false) {                 //no pulse found
      packet[3] = 0;
    } else if (heart_rate_valid == true) {  //pulse found and valid
      packet[3] = 3;
    } else {                                //pulse found but not yet valid
      packet[3] = 2;
    }

    //the sequence number goes in the packet first, then it is increased for the next packet
    create_32_bit_value(packet + 4, sequence_number);
    sequence_number = sequence_number + 1;

    create_32_bit_value(packet + 8, millis());   //time since boot in ms
    create_32_bit_value(packet + 12, steps);     //steps since boot

    //also not used anymore
    packet[16] = cadence;
    packet[17] = cadence >> 8;

    //heart rate in bpm and oxygen in percent, 0 if not valid
    if(heart_rate_valid == true){
        packet[18] = heart_rate_bpm;
    }else{
        packet[18] = 0;
    }
    if(spo2_valid == true){
        packet[19] = spo2_percent;
    }else{
        packet[19] = 0;
    }

    //store the packet so a phone can read it, and push it if a phone is listening
    snapshot->setValue(packet, sizeof(packet));
    if(phone_connected == true){
        snapshot->notify();
    }
}

//keeps track if a phone is connected right now
bool Bluetooth::is_connected() {
    return phone_connected;
}

/*
keeps advertising going even if phone was disconnected
*/
void Bluetooth::keep_advertising() {
    NimBLEAdvertising* advertising = NimBLEDevice::getAdvertising();

    //if a phone is connected or the health monitor is advertising, everything is fine
    if(phone_connected == true || advertising->isAdvertising() == true){
        silent_checks = 0;
        return;
    }
    silent_checks = silent_checks + 1;

    //if the health monitor has been silent for two checks, start advertising again
    if(silent_checks >= 2){
        advertising->start();
        silent_checks = 0;
    }
}


