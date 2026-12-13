import Foundation                 //library for files, dates and JSON
import Combine                    //library for @Published

//history settings
private let MAX_RECORDS = 10_000                              //oldest records are dropped past this
private let MIN_RECORD_GAP_S: TimeInterval = 60               //one record per minute unless detailed recording is on
private let SAVE_DELAY_NS: UInt64 = 5_000_000_000             //5 s between saves at most
private let VITALS_KEEP_S: TimeInterval = 30 * 24 * 3600     //heart rate and SpO2 history is kept for 30 days

//one reading for a graph, heart rate in bpm or SpO2 in percent
struct GraphPoint: Identifiable {
  let time: Date                          //phone time when the reading arrived
  let value: Int                          //the reading
  var id: Date { time }                   //one point per moment, so the time identifies it
}

/*
heart rate and SpO2 over one period of time, one minute when it is saved.
it keeps sums and counts instead of averages, so periods can be joined
into hours or days later and the averages stay exact
*/
struct VitalsSummary: Codable, Identifiable {
  let start: Date                         //start of the period
  var bpm_sum = 0                         //sum of the valid heart rate readings
  var bpm_count = 0                       //number of valid heart rate readings
  var bpm_min = 0                         //lowest heart rate, only meaningful when bpm_count > 0
  var bpm_max = 0                         //highest heart rate
  var oxygen_sum = 0                      //sum of the valid SpO2 readings
  var oxygen_count = 0                    //number of valid SpO2 readings
  var oxygen_min = 0                      //lowest SpO2, only meaningful when oxygen_count > 0
  var oxygen_max = 0                      //highest SpO2
  var id: Date { start }                  //one summary per period, so its start identifies it

  //average heart rate of the period, nil if there was no valid reading
  var bpm_average: Double? {
    if bpm_count == 0 {
      return nil
    }
    return Double(bpm_sum) / Double(bpm_count)
  }

  //average SpO2 of the period, nil if there was no valid reading
  var oxygen_average: Double? {
    if oxygen_count == 0 {
      return nil
    }
    return Double(oxygen_sum) / Double(oxygen_count)
  }

  //adds one heart rate reading
  mutating func add_bpm(_ bpm: Int) {
    if bpm_count == 0 || bpm < bpm_min {
      bpm_min = bpm
    }
    if bpm_count == 0 || bpm > bpm_max {
      bpm_max = bpm
    }
    bpm_sum = bpm_sum + bpm
    bpm_count = bpm_count + 1
  }

  //adds one SpO2 reading
  mutating func add_oxygen(_ percent: Int) {
    if oxygen_count == 0 || percent < oxygen_min {
      oxygen_min = percent
    }
    if oxygen_count == 0 || percent > oxygen_max {
      oxygen_max = percent
    }
    oxygen_sum = oxygen_sum + percent
    oxygen_count = oxygen_count + 1
  }

  //adds a whole other period, used to join minutes into longer periods
  mutating func add(_ other: VitalsSummary) {
    if other.bpm_count > 0 {
      if bpm_count == 0 || other.bpm_min < bpm_min {
        bpm_min = other.bpm_min
      }
      if bpm_count == 0 || other.bpm_max > bpm_max {
        bpm_max = other.bpm_max
      }
      bpm_sum = bpm_sum + other.bpm_sum
      bpm_count = bpm_count + other.bpm_count
    }
    if other.oxygen_count > 0 {
      if oxygen_count == 0 || other.oxygen_min < oxygen_min {
        oxygen_min = other.oxygen_min
      }
      if oxygen_count == 0 || other.oxygen_max > oxygen_max {
        oxygen_max = other.oxygen_max
      }
      oxygen_sum = oxygen_sum + other.oxygen_sum
      oxygen_count = oxygen_count + other.oxygen_count
    }
  }
}

//saved snapshots on the phone, used for daily steps, charts and CSV export
@MainActor
final class HistoryStore: ObservableObject {
  @Published private(set) var records: [WatchSnapshot] = []
  @Published var detailed_recording = false                  //keep every packet, not one per minute
  @Published private(set) var vitals: [VitalsSummary] = []   //heart rate and SpO2, one summary per minute, last 30 days
  private let file_url: URL                                  //where the history is saved
  private let vitals_url: URL                                //where the heart rate and SpO2 history is saved
  private var save_scheduled = false                         //a save is already waiting

  //load what was saved last time
  init() {
    let directory = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
    try? FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
    file_url = directory.appendingPathComponent("snapshots.json")
    if let data = try? Data(contentsOf: file_url), let saved = try? JSONDecoder().decode([WatchSnapshot].self, from: data) {
      records = saved
    }
    vitals_url = directory.appendingPathComponent("vitals.json")
    if let data = try? Data(contentsOf: vitals_url), let saved = try? JSONDecoder().decode([VitalsSummary].self, from: data) {
      vitals = saved
    }
  }

  //keep at most one snapshot per minute per watch, unless detailed recording is on
  func add(_ snapshot: WatchSnapshot) {
    //same packet twice
    if records.last?.id == snapshot.id {
      return
    }
    add_vitals(snapshot)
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
  adds the heart rate and SpO2 of one packet to the summary of its minute,
  starting a new minute when needed, and drops minutes older than 30 days
  */
  private func add_vitals(_ snapshot: WatchSnapshot) {
    //nothing to keep if neither reading is valid
    if snapshot.heart_rate_bpm == nil && snapshot.oxygen_percent == nil {
      return
    }

    //find the start of the minute this packet belongs to
    let seconds = snapshot.received_at.timeIntervalSinceReferenceDate
    let minute_start = Date(timeIntervalSinceReferenceDate: (seconds / 60).rounded(.down) * 60)

    //if this minute is not the latest one, start a new summary for it
    if vitals.last?.start != minute_start {
      vitals.append(VitalsSummary(start: minute_start))
    }

    //add the valid readings to the latest minute
    let last_index = vitals.count - 1
    if let bpm = snapshot.heart_rate_bpm {
      vitals[last_index].add_bpm(Int(bpm))
    }
    if let percent = snapshot.oxygen_percent {
      vitals[last_index].add_oxygen(Int(percent))
    }

    //drop the minutes older than 30 days
    let oldest_time = snapshot.received_at.addingTimeInterval(-VITALS_KEEP_S)
    if let first = vitals.first, first.start < oldest_time {
      vitals.removeAll { $0.start < oldest_time }
    }
    schedule_save()
  }

  /*
  joins the saved minutes between from and to into periods of period_s seconds,
  for example hours for a week graph. periods without readings are left out
  */
  func vitals_summaries(from: Date, to: Date, period_s: TimeInterval) -> [VitalsSummary] {
    var summaries: [VitalsSummary] = []
    for minute in vitals where minute.start >= from && minute.start <= to {
      //find the start of the period this minute belongs to
      let seconds = minute.start.timeIntervalSinceReferenceDate
      let period_start = Date(timeIntervalSinceReferenceDate: (seconds / period_s).rounded(.down) * period_s)

      //if this period is not the latest one, start a new summary for it
      if summaries.last?.start != period_start {
        summaries.append(VitalsSummary(start: period_start))
      }
      summaries[summaries.count - 1].add(minute)
    }
    return summaries
  }

  //last hour of heart rate for the main screen, one point per minute
  func last_hour_heart_rate(now: Date = Date()) -> [GraphPoint] {
    var points: [GraphPoint] = []
    for minute in vitals where minute.start >= now.addingTimeInterval(-3600) {
      if let average = minute.bpm_average {
        points.append(GraphPoint(time: minute.start, value: Int(average.rounded())))
      }
    }
    return points
  }

  //last hour of SpO2 for the main screen, one point per minute
  func last_hour_oxygen(now: Date = Date()) -> [GraphPoint] {
    var points: [GraphPoint] = []
    for minute in vitals where minute.start >= now.addingTimeInterval(-3600) {
      if let average = minute.oxygen_average {
        points.append(GraphPoint(time: minute.start, value: Int(average.rounded())))
      }
    }
    return points
  }

  //heart rate and SpO2 history as CSV text, one line per minute, for sharing
  func vitals_csv() -> String {
    var lines = ["minute_start,bpm_average,bpm_min,bpm_max,spo2_average,spo2_min,spo2_max"]
    let date_formatter = ISO8601DateFormatter()
    for minute in vitals {
      var bpm_columns = ",,"
      if let average = minute.bpm_average {
        bpm_columns = String(format: "%.1f,%d,%d", average, minute.bpm_min, minute.bpm_max)
      }
      var oxygen_columns = ",,"
      if let average = minute.oxygen_average {
        oxygen_columns = String(format: "%.1f,%d,%d", average, minute.oxygen_min, minute.oxygen_max)
      }
      lines.append("\(date_formatter.string(from: minute.start)),\(bpm_columns),\(oxygen_columns)")
    }
    return lines.joined(separator: "\n")
  }

  /*
  snapshots arrive once per second, and writing up to 10,000 records on each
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
    if let data = try? JSONEncoder().encode(vitals) {
      try? data.write(to: vitals_url, options: .atomic)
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
