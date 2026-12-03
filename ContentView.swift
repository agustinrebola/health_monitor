import SwiftUI                    //library for the screens
import Charts                     //library for the heart rate chart

//one point on the heart rate chart
private struct HeartPoint: Identifiable {
  let id: Date                            //time doubles as the ID
  let bpm: Int
}

//four tabs: dashboard, activity, heart and device
struct ContentView: View {
  @EnvironmentObject private var bluetooth: BluetoothManager
  @EnvironmentObject private var history: HistoryStore
  @State private var export_url: URL?                        //set once the CSV is ready to share

  var body: some View {
    TabView {
      dashboard.tabItem { Label("Dashboard", systemImage: "heart.text.square") }
      activity.tabItem { Label("Activity", systemImage: "figure.walk") }
      physiology.tabItem { Label("Heart", systemImage: "heart.fill") }
      device.tabItem { Label("Device", systemImage: "applewatch") }
    }
  }

  //dashboard: the latest value of everything
  private var dashboard: some View {
    NavigationStack {
      List {
        if bluetooth.snapshot?.possible_fall == true {
          Text("Possible fall detected (experimental). Check the wearer.")
            .foregroundStyle(.red)
        }
        LabeledContent("Connection", value: bluetooth.status)
        LabeledContent("Heart rate", value: bluetooth.snapshot?.heart_rate_bpm.map { "\($0) bpm" } ?? "Unavailable")
        LabeledContent("SpO₂", value: bluetooth.snapshot?.oxygen_percent.map { "\($0)% (estimate)" } ?? "Unavailable")
        LabeledContent("Steps today", value: "\(history.daily_steps(live: bluetooth.snapshot))")
        LabeledContent("Activity", value: bluetooth.snapshot?.activity.title ?? "Unknown")
        LabeledContent("Cadence", value: bluetooth.snapshot.map { "\($0.cadence) steps/min" } ?? "—")
        LabeledContent("Optical contact", value: bluetooth.snapshot?.contact_good == true ? "Detected" : "Unconfirmed")
        LabeledContent("PPG quality", value: bluetooth.snapshot?.ppg_quality.title ?? "Unknown")
        LabeledContent("Last update", value: bluetooth.snapshot?.received_at.formatted(date: .abbreviated, time: .standard) ?? "Never")
      }.navigationTitle("HealthWatch")
    }
  }

  //activity: today's steps and the last 100 saved records, newest first
  private var activity: some View {
    NavigationStack {
      List {
        LabeledContent("Steps today", value: "\(history.daily_steps(live: bluetooth.snapshot))")
        Section("Recent activity") {
          ForEach(history.records.suffix(100).reversed()) { record in
            HStack {
              Text(record.received_at, style: .time)
              Spacer()
              Text(record.activity.title)
              Text("\(record.steps)").monospacedDigit()
            }
          }
        }
      }.navigationTitle("Activity")
    }
  }

  //heart: current rate and a chart of the last 300 records that had a valid rate
  private var physiology: some View {
    NavigationStack {
      List {
        LabeledContent("Current heart rate", value: bluetooth.snapshot?.heart_rate_bpm.map { "\($0) bpm" } ?? "Unavailable")
        Section("Recent valid heart rate") {
          Chart(history.records.suffix(300).compactMap { record -> HeartPoint? in
            //skip records without a valid rate
            guard let heart_rate_bpm = record.heart_rate_bpm else {
              return nil
            }
            return HeartPoint(id: record.received_at, bpm: Int(heart_rate_bpm))
          }) { point in
            LineMark(x: .value("Time", point.id), y: .value("BPM", point.bpm))
          }.frame(height: 180)
        }
        LabeledContent("Current SpO₂", value: bluetooth.snapshot?.oxygen_percent.map { "\($0)%" } ?? "Unavailable")
        Text("SpO₂ uses a textbook formula and has not been calibrated against a medical oximeter. Treat it as an estimate, not a medical reading.")
          .font(.footnote)
      }.navigationTitle("Physiology")
    }
  }

  //device: scan and connect, sensor status, recording and CSV export
  private var device: some View {
    NavigationStack {
      List {
        LabeledContent("Status", value: bluetooth.status)
        Button("Scan for HealthWatch") { bluetooth.scan() }
        ForEach(bluetooth.devices, id: \.identifier) { device in
          Button(device.name ?? device.identifier.uuidString) { bluetooth.connect(device) }
        }
        if bluetooth.watch_connected {
          Button("Disconnect") { bluetooth.disconnect() }
        }

        //sensor status from the last packet
        Section("Diagnostics") {
          LabeledContent("IMU", value: bluetooth.snapshot?.imu_present == true ? "Ready" : "Unavailable")
          LabeledContent("MAX30102", value: bluetooth.snapshot?.ppg_present == true ? "Ready" : "Unavailable")
          LabeledContent("Invalid BLE packets", value: "\(bluetooth.invalid_packets)")
          LabeledContent("Protocol", value: "1")
        }

        //recording and export
        Toggle("Detailed recording", isOn: $history.detailed_recording)
        Text("Stores every received snapshot for a short test. Turn off afterward to restore minute history.")
          .font(.footnote)
        Button("Prepare CSV export") { export_url = history.export_csv() }
        if let export_url {
          ShareLink("Share CSV", item: export_url)
        }
      }.navigationTitle("Device")
    }
  }
}
