import SwiftUI                    //library for the screens
import Charts                     //library for the graphs

//a connect bar at the top, then today's steps, then heart rate and SpO2 with their last hour
struct ContentView: View {
  @EnvironmentObject private var bluetooth: BluetoothManager
  @EnvironmentObject private var history: HistoryStore
  @State private var choosing_watch = false                 //the list of watches to connect to is open
  @State private var showing_history = false                //the history screen is open

  //explain why a pulse reading is unavailable using the flags sent by the watch
  private var heart_rate_status: String {
    if !bluetooth.watch_connected {
      return "Connect to the watch"
    }
    guard let snapshot = bluetooth.snapshot else {
      return "Waiting for watch data"
    }
    if !snapshot.ppg_present {
      return "Pulse sensor not detected"
    }
    if snapshot.heart_rate_bpm != nil {
      return "Live"
    }
    if !snapshot.contact_good {
      return "Waiting for skin contact"
    }
    return "Waiting for a clear pulse"
  }

  //the watch sent a valid heart rate in its latest packet
  private var heart_rate_live: Bool {
    return bluetooth.snapshot?.heart_rate_bpm != nil
  }

  //the watch sent a valid SpO2 in its latest packet
  private var oxygen_live: Bool {
    return bluetooth.snapshot?.oxygen_percent != nil
  }

  //SpO2 is only estimated while the heart rate is valid, so it waits for the same things
  private var oxygen_status: String {
    if oxygen_live {
      return "Live · estimate only"
    }
    if heart_rate_live {
      return "Waiting for a steady SpO2 estimate"
    }
    return heart_rate_status
  }

  var body: some View {
    ScrollView {
      VStack(spacing: 16) {
        //thin bar across the top: connect or disconnect the watch
        Button {
          if bluetooth.watch_connected {
            bluetooth.disconnect()
          } else {
            bluetooth.scan()
            choosing_watch = true
          }
        } label: {
          HStack(spacing: 10) {
            Image(systemName: bluetooth.watch_connected ? "checkmark.circle.fill" : "antenna.radiowaves.left.and.right")
              .font(.headline)
            Text(bluetooth.watch_connected ? "Disconnect" : "Connect")
              .font(.headline)
            Spacer()
            Text(bluetooth.status)
              .font(.caption)
              .lineLimit(1)
          }
          .padding(.horizontal, 16)
          .frame(maxWidth: .infinity, minHeight: 48)
          .foregroundStyle(.white)
          .background(bluetooth.watch_connected ? Color.green : Color.blue)
          .clipShape(RoundedRectangle(cornerRadius: 12))
        }
        .buttonStyle(.plain)

        //steps counted today
        VStack(spacing: 10) {
          Image(systemName: "figure.walk")
            .font(.title)
            .foregroundStyle(.blue)
          Text("\(history.daily_steps(live: bluetooth.snapshot))")
            .font(.system(size: 44, weight: .semibold, design: .rounded))
            .monospacedDigit()
            .lineLimit(1)
            .minimumScaleFactor(0.5)
          Text("Steps today")
            .font(.subheadline)
        }
        .padding(.vertical, 20)
        .frame(maxWidth: .infinity)
        .background(Color.blue.opacity(0.10))
        .clipShape(RoundedRectangle(cornerRadius: 12))
        .accessibilityElement(children: .combine)

        //current heart rate and the graph of the last hour
        VStack(spacing: 10) {
          HStack(alignment: .firstTextBaseline, spacing: 8) {
            Image(systemName: "heart.fill")
              .font(.title)
              .foregroundStyle(.red)
            Text(bluetooth.held_heart_rate.map { String($0.value) } ?? "—")
              .font(.system(size: 44, weight: .semibold, design: .rounded))
              .monospacedDigit()
              .lineLimit(1)
              .foregroundStyle(heart_rate_live ? .primary : .secondary)
            Text("bpm")
              .font(.headline)
              .foregroundStyle(.secondary)
          }
          ReadingStatus(live: heart_rate_live, held: bluetooth.held_heart_rate, status: heart_rate_status)
          LastHourChart(
            points: history.last_hour_heart_rate(),
            label: "bpm",
            color: .red,
            empty_text: "No heart rate in the last hour",
            percent_axis: false)
            .frame(height: 180)
        }
        .padding(16)
        .frame(maxWidth: .infinity)
        .background(Color.red.opacity(0.10))
        .clipShape(RoundedRectangle(cornerRadius: 12))
        .onTapGesture {
          showing_history = true                             //tap opens the saved history
        }
        .contextMenu {
          ShareLink("Share pulse diagnostics", item: bluetooth.diagnostic_csv)
            .disabled(bluetooth.diagnostic_rows.isEmpty)
        }

        //current blood oxygen and the graph of the last hour
        VStack(spacing: 10) {
          HStack(alignment: .firstTextBaseline, spacing: 8) {
            Image(systemName: "lungs.fill")
              .font(.title)
              .foregroundStyle(.teal)
            Text(bluetooth.held_oxygen.map { String($0.value) } ?? "—")
              .font(.system(size: 44, weight: .semibold, design: .rounded))
              .monospacedDigit()
              .lineLimit(1)
              .foregroundStyle(oxygen_live ? .primary : .secondary)
            Text("% SpO2")
              .font(.headline)
              .foregroundStyle(.secondary)
          }
          ReadingStatus(live: oxygen_live, held: bluetooth.held_oxygen, status: oxygen_status)
          LastHourChart(
            points: history.last_hour_oxygen(),
            label: "SpO2",
            color: .teal,
            empty_text: "No SpO2 in the last hour",
            percent_axis: true)
            .frame(height: 180)
        }
        .padding(16)
        .frame(maxWidth: .infinity)
        .background(Color.teal.opacity(0.10))
        .clipShape(RoundedRectangle(cornerRadius: 12))
        .onTapGesture {
          showing_history = true                             //tap opens the saved history
        }
        .accessibilityElement(children: .combine)

        Text("Tap heart rate or SpO2 to see the history")
          .font(.caption)
          .foregroundStyle(.secondary)
      }
      .padding(16)
    }
    .sheet(isPresented: $showing_history) {
      HistoryView()
        .environmentObject(history)
    }
    .sheet(isPresented: $choosing_watch, onDismiss: {
      bluetooth.stop_scan()
    }) {
      //choose the intended watch when several devices are nearby
      NavigationStack {
        List {
          Text(bluetooth.status)
          ForEach(bluetooth.devices, id: \.identifier) { device in
            Button(device.name ?? "HealthWatch") {
              bluetooth.connect(device)
              choosing_watch = false
            }
          }
          Button("Scan again") {
            bluetooth.scan()
          }
        }
        .navigationTitle("Connect")
        .toolbar {
          ToolbarItem(placement: .cancellationAction) {
            Button("Cancel") {
              choosing_watch = false
            }
          }
        }
      }
    }
  }
}

//line graph of one measurement over the last hour
struct LastHourChart: View {
  let points: [GraphPoint]                //readings to draw
  let label: String                       //name of the value, used by VoiceOver
  let color: Color                        //colour of the line
  let empty_text: String                  //shown when there are no readings yet
  let percent_axis: Bool                  //SpO2: keep the axis at 90-100% so small changes do not look huge

  var body: some View {
    //if there are no readings yet, say so instead of drawing an empty graph
    if points.isEmpty {
      Text(empty_text)
        .font(.caption)
        .foregroundStyle(.secondary)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
    } else {
      let now = Date()
      Chart(points) { point in
        LineMark(
          x: .value("Time", point.time),
          y: .value(label, point.value))
        .foregroundStyle(color)
        .interpolationMethod(.monotone)
      }
      .chartXScale(domain: now.addingTimeInterval(-3600)...now)
      .chartYScale(domain: y_axis_range(points.map { $0.value }, percent: percent_axis))
      .chartXAxis {
        AxisMarks(values: .stride(by: .minute, count: 15)) { _ in
          AxisGridLine()
          AxisValueLabel(format: .dateTime.hour().minute())
        }
      }
    }
  }
}

/*
range of the vertical axis of a graph. heart rate gets 5 bpm of room above
and below the readings. SpO2 always shows up to 100% and down to at least 90%
*/
func y_axis_range(_ values: [Int], percent: Bool) -> ClosedRange<Int> {
  let lowest = values.min() ?? 0
  let highest = values.max() ?? 0
  if percent {
    return min(90, lowest - 1)...100
  }
  return (lowest - 5)...(highest + 5)
}

/*
shows whether the number above is live or held from an earlier reading:
a green dot while the watch sends valid readings, a grey ring with the time of
the last reading while it is waiting, and only the status if there was never a reading
*/
struct ReadingStatus: View {
  let live: Bool                          //the latest packet has a valid reading
  let held: GraphPoint?                   //the last valid reading, if there was one
  let status: String                      //why there is no live reading, or "Live"

  var body: some View {
    HStack(spacing: 6) {
      if live {
        Circle()
          .fill(Color.green)
          .frame(width: 10, height: 10)
        Text(status)
      } else if let held {
        Circle()
          .stroke(Color.secondary, lineWidth: 2)
          .frame(width: 10, height: 10)
        Text("Last at \(held.time.formatted(date: .omitted, time: .shortened)) · \(status)")
      } else {
        Text(status)
      }
    }
    .font(.subheadline)
    .multilineTextAlignment(.center)
  }
}
