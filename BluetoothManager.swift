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
  @Published private(set) var held_heart_rate: GraphPoint?   //latest valid heart rate, kept on screen while waiting
  @Published private(set) var held_oxygen: GraphPoint?       //latest valid SpO2, kept on screen while waiting
  var history: HistoryStore?                                 //where good packets are saved
  @Published private(set) var diagnostic_rows: [String] = [] //latest ten minutes of diagnostics, one CSV row per packet

  //the kept diagnostic rows as CSV text with a header line, for sharing
  var diagnostic_csv: String {
    return "received_at,device_id,uptime_ms,reason,last_gap,hr_valid,ir_baseline,amplitude,beat_strength\n" + diagnostic_rows.joined(separator: "\n")
  }

  //decodes the separate diagnostic packet (it is not a watch snapshot) and keeps it as a CSV row
  private func record_diagnostics(_ data: Data, device_id: UUID) {
    let bytes = [UInt8](data)

    //only a 20-byte packet of format version 1 with a known reason code can be decoded
    guard bytes.count == 20, bytes[0] == 1, bytes[1] <= 8 else {
      return
    }

    //four bytes, low byte first, as one 32-bit number
    func read_value(_ index: Int) -> UInt32 {
      return UInt32(bytes[index]) |
             (UInt32(bytes[index + 1]) << 8) |
             (UInt32(bytes[index + 2]) << 16) |
             (UInt32(bytes[index + 3]) << 24)
    }

    //the three measurements are floats, sent as their four raw bytes
    let baseline = Float(bitPattern: read_value(8))
    let amplitude = Float(bitPattern: read_value(12))
    let beat_strength = Float(bitPattern: read_value(16))
    guard baseline.isFinite, amplitude.isFinite, beat_strength.isFinite else {
      return
    }

    //one CSV row per packet, with the reason code written as a word
    let reasons = ["settling", "no_contact", "weak_signal", "empty_or_clipped", "placement_change", "no_beats", "confirming", "accepted", "moving"]
    diagnostic_rows.append("\(Date().ISO8601Format()),\(device_id.uuidString),\(read_value(4)),\(reasons[Int(bytes[1])]),\(bytes[2]),\(bytes[3]),\(baseline),\(amplitude),\(beat_strength)")

    //keep only the last 600 rows, ten minutes at one packet per second
    if diagnostic_rows.count > 600 {
      diagnostic_rows.removeFirst(diagnostic_rows.count - 600)
    }
  }

  private var central: CBCentralManager!                     //the phone's bluetooth
  private var peripheral: CBPeripheral?                      //the watch we connect to
  private var manual_disconnect = false                      //the user tapped Disconnect, so do not reconnect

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

  //stop looking for devices when the connection picker closes
  func stop_scan() {
    central.stopScan()
  }

  //stop scanning and connect to the chosen watch
  func connect(_ device: CBPeripheral) {
    central.stopScan()

    //if a reconnect to another watch is still waiting, drop it
    if let peripheral, peripheral !== device {
      central.cancelPeripheralConnection(peripheral)
    }

    manual_disconnect = false
    peripheral = device
    status = "Connecting"
    central.connect(device, options: nil)
  }

  //drop the connection to the watch, if there is one, and stop reconnecting
  func disconnect() {
    manual_disconnect = true
    if let peripheral {
      central.cancelPeripheralConnection(peripheral)
    }
  }

  /*
  asks iOS to connect again. the request has no time limit: iOS keeps it
  waiting and connects as soon as the watch advertises again
  */
  private func reconnect(_ device: CBPeripheral) {
    status = "Reconnecting"
    central.connect(device, options: nil)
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
    //ignore events from a watch we already gave up on
    guard peripheral === device else {
      return
    }

    watch_connected = true
    status = "Discovering service"
    device.delegate = self
    device.discoverServices([CBUUID(nsuuid: WatchProtocol.service)])
  }

  //could not connect
  func centralManager(_ central: CBCentralManager, didFailToConnect device: CBPeripheral, error: Error?) {
    //ignore events from a watch we already gave up on
    guard peripheral === device else {
      return
    }

    watch_connected = false

    //keep trying unless the user disconnected on purpose
    if !manual_disconnect && central.state == .poweredOn {
      reconnect(device)
    } else {
      status = error?.localizedDescription ?? "Connection failed"
    }
  }

  //lost the watch: clear the live values
  func centralManager(_ central: CBCentralManager, didDisconnectPeripheral device: CBPeripheral, error: Error?) {
    //ignore events from a watch we already gave up on
    guard peripheral === device else {
      return
    }

    watch_connected = false
    snapshot = nil

    //keep trying unless the user disconnected on purpose
    if !manual_disconnect && central.state == .poweredOn {
      reconnect(device)
    } else {
      status = error?.localizedDescription ?? "Disconnected"
    }
  }

  //service found: look for the snapshot characteristic
  func peripheral(_ peripheral: CBPeripheral, didDiscoverServices error: Error?) {
    if let error {
      status = error.localizedDescription
      return
    }
    for service in peripheral.services ?? [] where service.uuid == CBUUID(nsuuid: WatchProtocol.service) {
      peripheral.discoverCharacteristics([CBUUID(nsuuid: WatchProtocol.snapshot), CBUUID(nsuuid: WatchProtocol.diagnostics)], for: service)
    }
  }

  //characteristic found: subscribe, and read once so the screen fills right away
  func peripheral(_ peripheral: CBPeripheral, didDiscoverCharacteristicsFor service: CBService, error: Error?) {
    if let error {
      status = error.localizedDescription
      return
    }
    for characteristic in service.characteristics ?? [] {
      //the diagnostics packet: subscribe and read it once, then go on to the next characteristic
      if characteristic.uuid == CBUUID(nsuuid: WatchProtocol.diagnostics) {
        peripheral.setNotifyValue(true, for: characteristic)
        peripheral.readValue(for: characteristic)
        continue
      }

      //skip anything that is not the snapshot
      guard characteristic.uuid == CBUUID(nsuuid: WatchProtocol.snapshot) else {
        continue
      }
      peripheral.setNotifyValue(true, for: characteristic)
      peripheral.readValue(for: characteristic)
      status = "Connected"
    }
  }

  //new packet, once per second: decode it and save it
  func peripheral(_ peripheral: CBPeripheral, didUpdateValueFor characteristic: CBCharacteristic, error: Error?) {
    //a failed read or an empty value counts as an invalid packet
    guard error == nil, let data = characteristic.value else {
      invalid_packets = invalid_packets + 1
      return
    }

    //the diagnostics packet has its own decoder
    if characteristic.uuid == CBUUID(nsuuid: WatchProtocol.diagnostics) {
      record_diagnostics(data, device_id: peripheral.identifier)
      return
    }

    //only the snapshot carries the watch readings
    guard characteristic.uuid == CBUUID(nsuuid: WatchProtocol.snapshot) else {
      return
    }

    //a packet that does not decode counts as invalid
    guard let value = WatchSnapshot.decode(data, device_id: peripheral.identifier.uuidString) else {
      invalid_packets = invalid_packets + 1
      return
    }

    //the new snapshot redraws the screens, and is saved in the history
    snapshot = value
    history?.add(value)

    //remember the latest valid readings so the screen can keep showing them
    if let bpm = value.heart_rate_bpm {
      held_heart_rate = GraphPoint(time: value.received_at, value: Int(bpm))
    }
    if let percent = value.oxygen_percent {
      held_oxygen = GraphPoint(time: value.received_at, value: Int(percent))
    }
  }
}
