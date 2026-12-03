import CoreBluetooth              //library to use bluetooth low energy
import Foundation                 //library for the basic types
import Combine                    //library for @Published

//finds the watch, connects, and turns each notification into a snapshot
@MainActor
final class BluetoothManager: NSObject, ObservableObject {
  @Published private(set) var devices: [CBPeripheral] = []   //watches found by the scan
  @Published private(set) var snapshot: WatchSnapshot?       //latest packet
  @Published private(set) var status = "Bluetooth starting"  //text shown in the app
  @Published private(set) var watch_connected = false        //a watch is connected
  @Published private(set) var invalid_packets = 0            //packets that failed to decode
  var history: HistoryStore?                                 //where good packets are saved

  private var central: CBCentralManager!                     //the phone's bluetooth
  private var peripheral: CBPeripheral?                      //the watch we connect to

  //start the phone's bluetooth, it calls back when it is ready
  override init() {
    super.init()
    central = CBCentralManager(delegate: self, queue: .main)
  }

  //look for watches advertising our service
  func scan() {
    guard central.state == .poweredOn else {
      status = "Bluetooth unavailable"
      return
    }
    devices = []
    status = "Scanning"
    central.scanForPeripherals(withServices: [CBUUID(nsuuid: WatchProtocol.service)], options: nil)
  }

  //stop scanning and connect to the chosen watch
  func connect(_ device: CBPeripheral) {
    central.stopScan()
    peripheral = device
    status = "Connecting"
    central.connect(device, options: nil)
  }

  //drop the connection to the watch, if there is one
  func disconnect() {
    if let peripheral {
      central.cancelPeripheralConnection(peripheral)
    }
  }
}

//bluetooth events, in the order they happen
extension BluetoothManager: CBCentralManagerDelegate, CBPeripheralDelegate {

  //bluetooth turned on or off, or permission changed
  func centralManagerDidUpdateState(_ central: CBCentralManager) {
    if central.state == .poweredOn {
      status = "Ready to scan"
    } else {
      status = "Bluetooth unavailable or permission denied"
    }
  }

  //scan found a watch, list it once
  func centralManager(_ central: CBCentralManager, didDiscover device: CBPeripheral,
                      advertisementData: [String : Any], rssi: NSNumber) {
    if !devices.contains(where: { $0.identifier == device.identifier }) {
      devices.append(device)
    }
  }

  //connected: look for our service
  func centralManager(_ central: CBCentralManager, didConnect device: CBPeripheral) {
    watch_connected = true
    status = "Discovering service"
    device.delegate = self
    device.discoverServices([CBUUID(nsuuid: WatchProtocol.service)])
  }

  //could not connect
  func centralManager(_ central: CBCentralManager, didFailToConnect device: CBPeripheral, error: Error?) {
    watch_connected = false
    status = error?.localizedDescription ?? "Connection failed"
  }

  //lost the watch: clear the live values
  func centralManager(_ central: CBCentralManager, didDisconnectPeripheral device: CBPeripheral, error: Error?) {
    watch_connected = false
    snapshot = nil
    status = error?.localizedDescription ?? "Disconnected"
  }

  //service found: look for the snapshot characteristic
  func peripheral(_ peripheral: CBPeripheral, didDiscoverServices error: Error?) {
    if let error {
      status = error.localizedDescription
      return
    }
    for service in peripheral.services ?? [] where service.uuid == CBUUID(nsuuid: WatchProtocol.service) {
      peripheral.discoverCharacteristics([CBUUID(nsuuid: WatchProtocol.snapshot)], for: service)
    }
  }

  //characteristic found: subscribe, and read once so the screen fills right away
  func peripheral(_ peripheral: CBPeripheral, didDiscoverCharacteristicsFor service: CBService, error: Error?) {
    if let error {
      status = error.localizedDescription
      return
    }
    for characteristic in service.characteristics ?? [] where characteristic.uuid == CBUUID(nsuuid: WatchProtocol.snapshot) {
      peripheral.setNotifyValue(true, for: characteristic)
      peripheral.readValue(for: characteristic)
      status = "Connected"
    }
  }

  //new packet, twice per second: decode it and save it
  func peripheral(_ peripheral: CBPeripheral, didUpdateValueFor characteristic: CBCharacteristic, error: Error?) {
    guard error == nil, let data = characteristic.value else {
      invalid_packets += 1
      return
    }
    guard let value = WatchSnapshot.decode(data, device_id: peripheral.identifier.uuidString) else {
      invalid_packets += 1
      return
    }
    snapshot = value
    history?.add(value)
  }
}
