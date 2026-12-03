import Foundation                 //library for files, dates and JSON
import Combine                    //library for @Published

//history settings
private let MAX_RECORDS = 10_000                              //oldest records are dropped past this
private let MIN_RECORD_GAP_S: TimeInterval = 60               //one record per minute unless detailed recording is on
private let SAVE_DELAY_NS: UInt64 = 5_000_000_000             //5 s between saves at most

//saved snapshots on the phone, used for daily steps, charts and CSV export
@MainActor
final class HistoryStore: ObservableObject {
  @Published private(set) var records: [WatchSnapshot] = []
  @Published var detailed_recording = false                  //keep every packet, not one per minute
  private let file_url: URL                                  //where the history is saved
  private var save_scheduled = false                         //a save is already waiting

  //load what was saved last time
  init() {
    let directory = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
    try? FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
    file_url = directory.appendingPathComponent("snapshots.json")
    if let data = try? Data(contentsOf: file_url), let saved = try? JSONDecoder().decode([WatchSnapshot].self, from: data) {
      records = saved
    }
  }

  //keep at most one snapshot per minute per watch, unless detailed recording is on
  func add(_ snapshot: WatchSnapshot) {
    //same packet twice
    if records.last?.id == snapshot.id {
      return
    }
    if !detailed_recording, let last = records.last, last.device_id == snapshot.device_id,
       snapshot.received_at.timeIntervalSince(last.received_at) < MIN_RECORD_GAP_S,
       Calendar.current.isDate(snapshot.received_at, inSameDayAs: last.received_at) {
      return
    }
    records.append(snapshot)

    //drop the oldest
    if records.count > MAX_RECORDS {
      records.removeFirst(records.count - MAX_RECORDS)
    }
    schedule_save()
  }

  /*
  snapshots arrive twice per second, and writing up to 10,000 records on each
  one would freeze the screen, so save at most once every 5 s
  */
  private func schedule_save() {
    if save_scheduled {
      return
    }
    save_scheduled = true
    Task { @MainActor in
      try? await Task.sleep(nanoseconds: SAVE_DELAY_NS)
      save_now()
    }
  }

  //write everything to disk now
  func save_now() {
    save_scheduled = false
    if let data = try? JSONEncoder().encode(records) {
      try? data.write(to: file_url, options: .atomic)
    }
  }

  /*
  steps taken today. stored records are one per minute at most, so the latest
  live snapshot is added at the end to bring the total up to date. it is
  counted the same way a stored record is and never counted twice
  */
  func daily_steps(on day: Date = Date(), live: WatchSnapshot? = nil) -> UInt32 {
    var total_steps: UInt32 = 0
    var previous_by_device: [String: WatchSnapshot] = [:]
    var records_to_count = records
    if let live, records.last?.id != live.id {
      records_to_count.append(live)
    }

    //add up the increase between records of the same watch. a watch reboot
    //(uptime or steps going down) adds nothing, it only sets a new starting point
    for record in records_to_count {
      if let previous = previous_by_device[record.device_id],
         record.uptime_ms >= previous.uptime_ms, record.steps >= previous.steps,
         Calendar.current.isDate(record.received_at, inSameDayAs: day) {
        total_steps &+= record.steps - previous.steps
      }
      previous_by_device[record.device_id] = record
    }
    return total_steps
  }

  //write all records to a CSV file for sharing, nil if the write failed
  func export_csv() -> URL? {
    let url = FileManager.default.temporaryDirectory.appendingPathComponent("healthwatch.csv")
    var lines = ["received_at,device_id,sequence,uptime_ms,steps,cadence_spm,heart_rate_bpm,spo2_percent,activity,imu_ready,ppg_ready,contact_detected,ppg_quality,possible_fall"]
    let date_formatter = ISO8601DateFormatter()

    //one line per record, empty heart rate or SpO2 when they were not valid
    for record in records {
      lines.append("\(date_formatter.string(from: record.received_at)),\(record.device_id),\(record.sequence),\(record.uptime_ms),\(record.steps),\(record.cadence),\(record.heart_rate_bpm.map { String($0) } ?? ""),\(record.oxygen_percent.map { String($0) } ?? ""),\(record.activity.title),\(record.imu_present),\(record.ppg_present),\(record.contact_good),\(record.ppg_quality.title),\(record.possible_fall)")
    }

    do {
      try lines.joined(separator: "\n").write(to: url, atomically: true, encoding: .utf8)
      return url
    } catch {
      return nil
    }
  }
}
