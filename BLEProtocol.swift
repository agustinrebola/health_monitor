import Foundation                 //library for Data, Date and UUID

//bluetooth IDs, must match SERVICE_UUID, SNAPSHOT_UUID and DIAGNOSTIC_UUID in the firmware
enum WatchProtocol {
  static let diagnostics = UUID(uuidString: "f0a1c003-0cb6-4f90-9c6c-4af42ca31f01")!
  static let service = UUID(uuidString: "f0a1c001-0cb6-4f90-9c6c-4af42ca31f01")!
  static let snapshot = UUID(uuidString: "f0a1c002-0cb6-4f90-9c6c-4af42ca31f01")!
}

//packet byte 2, the firmware only sends stationary (1) and walking (2)
enum Activity: UInt8, Codable {
  case unknown = 0, stationary, walking, running, general_movement

  //name shown in the app
  var title: String {
    switch self {
    case .unknown: return "Unknown"
    case .stationary: return "Stationary"
    case .walking: return "Walking"
    case .running: return "Running"
    case .general_movement: return "General movement"
    }
  }
}

//packet byte 3: 0 no contact, 2 pulse seen, 3 rate valid
enum PPGQuality: UInt8, Codable {
  case no_contact = 0, invalid, degraded, good

  //name shown in the app
  var title: String {
    switch self {
    case .no_contact: return "No contact"
    case .invalid: return "Invalid"
    case .degraded: return "Degraded"
    case .good: return "Good"
    }
  }
}

//one decoded 20-byte packet from the watch
struct WatchSnapshot: Codable, Identifiable {
  var id: String { "\(device_id)-\(uptime_ms)-\(sequence)" }   //unique per watch, boot and packet
  let device_id: String                   //iPhone's ID for the watch
  let received_at: Date                   //phone time when the packet arrived
  let sequence: UInt32                    //packet counter
  let uptime_ms: UInt32                   //watch time since boot
  let steps: UInt32                       //steps since the watch booted
  let cadence: UInt16                     //steps per minute
  let heart_rate_bpm: UInt8?              //nil when the rate is not valid
  let oxygen_percent: UInt8?              //SpO2, nil when not valid, uncalibrated estimate
  let imu_present: Bool                   //IMU answered at boot
  let ppg_present: Bool                   //pulse sensor answered at boot
  let contact_good: Bool                  //pulse sensor is against skin
  let possible_fall: Bool                 //the firmware never sets it
  let ppg_quality: PPGQuality
  let activity: Activity

  //the saved history file uses the old names, so keep reading and writing those
  enum CodingKeys: String, CodingKey {
    case device_id = "deviceID"
    case received_at = "receivedAt"
    case sequence
    case uptime_ms = "uptimeMs"
    case steps
    case cadence
    case heart_rate_bpm = "heartRate"
    case oxygen_percent = "oxygen"
    case imu_present = "imuReady"
    case ppg_present = "ppgReady"
    case contact_good = "contactGood"
    case possible_fall = "possibleFall"
    case ppg_quality = "ppgQuality"
    case activity
  }

  /*
  turns the raw bytes into a snapshot, nil if the packet is not ours
    0 version  1 flags  2 activity  3 quality  4-7 sequence  8-11 uptime ms
    12-15 steps  16-17 cadence  18 heart rate  19 SpO2
  */
  static func decode(_ data: Data, device_id: String, at date: Date = Date()) -> Self? {
    let bytes = [UInt8](data)
    guard bytes.count == 20, bytes[0] == 1, let activity = Activity(rawValue: bytes[2]),
          let quality = PPGQuality(rawValue: bytes[3]) else {
      return nil
    }

    //numbers are little-endian, low byte first
    func read_uint16(_ index: Int) -> UInt16 {
      return UInt16(bytes[index]) | UInt16(bytes[index + 1]) << 8
    }
    func read_uint32(_ index: Int) -> UInt32 {
      return UInt32(bytes[index]) | UInt32(bytes[index + 1]) << 8 | UInt32(bytes[index + 2]) << 16 | UInt32(bytes[index + 3]) << 24
    }

    //flag bits: 1 IMU, 2 pulse sensor, 4 rate valid, 8 contact, 16 SpO2, 32 fall
    let flags = bytes[1]

    //heart rate and oxygen are only there when their flag is set
    var heart_rate_bpm: UInt8? = nil
    if flags & 4 != 0 {
      heart_rate_bpm = bytes[18]
    }
    var oxygen_percent: UInt8? = nil
    if flags & 16 != 0 {
      oxygen_percent = bytes[19]
    }

    return Self(device_id: device_id, received_at: date, sequence: read_uint32(4), uptime_ms: read_uint32(8),
                steps: read_uint32(12), cadence: read_uint16(16), heart_rate_bpm: heart_rate_bpm,
                oxygen_percent: oxygen_percent, imu_present: flags & 1 != 0,
                ppg_present: flags & 2 != 0, contact_good: flags & 8 != 0,
                possible_fall: flags & 32 != 0,
                ppg_quality: quality, activity: activity)
  }
}
