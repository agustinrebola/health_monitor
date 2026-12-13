import SwiftUI                    //library for the screens
import Charts                     //library for the history graphs

//how far back the history screen looks, and how long each point on the graph is
enum HistoryRange: String, CaseIterable, Identifiable {
  case day = "Day"
  case week = "Week"
  case month = "Month"

  var id: String { rawValue }             //the name of the range identifies it

  //how far back the graph goes
  var length_s: TimeInterval {
    switch self {
    case .day:
      return 24 * 3600
    case .week:
      return 7 * 24 * 3600
    case .month:
      return 30 * 24 * 3600
    }
  }

  //one point per 5 minutes for a day, per hour for a week, per 6 hours for a month
  var period_s: TimeInterval {
    switch self {
    case .day:
      return 5 * 60
    case .week:
      return 3600
    case .month:
      return 6 * 3600
    }
  }
}

//saved heart rate and SpO2: a graph and the average, lowest and highest value for the chosen range
struct HistoryView: View {
  @EnvironmentObject private var history: HistoryStore      //the saved heart rate and SpO2
  @Environment(\.dismiss) private var dismiss               //closes this screen
  @State private var range = HistoryRange.day               //the range chosen at the top, a day to start with

  var body: some View {
    let now = Date()
    let summaries = history.vitals_summaries(
      from: now.addingTimeInterval(-range.length_s),
      to: now,
      period_s: range.period_s)

    //join every period of the range into one summary for the numbers under the graphs
    var total = VitalsSummary(start: now)
    for summary in summaries {
      total.add(summary)
    }

    return NavigationStack {
      ScrollView {
        VStack(spacing: 16) {
          Picker("Range", selection: $range) {
            ForEach(HistoryRange.allCases) { option in
              Text(option.rawValue).tag(option)
            }
          }
          .pickerStyle(.segmented)

          //heart rate: average line with the lowest to highest band behind it
          VStack(alignment: .leading, spacing: 10) {
            Label("Heart rate", systemImage: "heart.fill")
              .font(.headline)
              .foregroundStyle(.red)
            HistoryChart(
              summaries: summaries,
              range: range,
              now: now,
              color: .red,
              percent_axis: false,
              average: { $0.bpm_average },
              lowest: { $0.bpm_count > 0 ? $0.bpm_min : nil },
              highest: { $0.bpm_count > 0 ? $0.bpm_max : nil })
              .frame(height: 200)
            HistoryNumbers(
              average: total.bpm_average,
              lowest: total.bpm_count > 0 ? total.bpm_min : nil,
              highest: total.bpm_count > 0 ? total.bpm_max : nil,
              unit: "bpm")
          }
          .padding(16)
          .background(Color.red.opacity(0.10))
          .clipShape(RoundedRectangle(cornerRadius: 12))

          //SpO2: the same graph and numbers
          VStack(alignment: .leading, spacing: 10) {
            Label("SpO2 (estimate)", systemImage: "lungs.fill")
              .font(.headline)
              .foregroundStyle(.teal)
            HistoryChart(
              summaries: summaries,
              range: range,
              now: now,
              color: .teal,
              percent_axis: true,
              average: { $0.oxygen_average },
              lowest: { $0.oxygen_count > 0 ? $0.oxygen_min : nil },
              highest: { $0.oxygen_count > 0 ? $0.oxygen_max : nil })
              .frame(height: 200)
            HistoryNumbers(
              average: total.oxygen_average,
              lowest: total.oxygen_count > 0 ? total.oxygen_min : nil,
              highest: total.oxygen_count > 0 ? total.oxygen_max : nil,
              unit: "%")
          }
          .padding(16)
          .background(Color.teal.opacity(0.10))
          .clipShape(RoundedRectangle(cornerRadius: 12))

          Text("One summary is saved per minute and kept for 30 days.")
            .font(.caption)
            .foregroundStyle(.secondary)
        }
        .padding(16)
      }
      .navigationTitle("History")
      .navigationBarTitleDisplayMode(.inline)
      .toolbar {
        ToolbarItem(placement: .cancellationAction) {
          Button("Done") {
            dismiss()
          }
        }
        ToolbarItem(placement: .primaryAction) {
          ShareLink(item: history.vitals_csv()) {
            Image(systemName: "square.and.arrow.up")
          }
          .disabled(history.vitals.isEmpty)
        }
      }
    }
  }
}

/*
graph of one measurement over the chosen range. the line is broken where
there were no readings for longer than two periods, so gaps stay visible
*/
struct HistoryChart: View {
  let summaries: [VitalsSummary]          //one summary per period
  let range: HistoryRange                 //chosen range
  let now: Date                           //right edge of the graph
  let color: Color                        //colour of the line and band
  let percent_axis: Bool                  //SpO2: keep the axis at 90-100%
  let average: (VitalsSummary) -> Double? //reads the average from a summary
  let lowest: (VitalsSummary) -> Int?     //reads the lowest value
  let highest: (VitalsSummary) -> Int?    //reads the highest value

  //one point of the graph, with the number of the line piece it belongs to
  private struct Point: Identifiable {
    let time: Date                        //middle of the period
    let average: Double                   //average of the period
    let lowest: Int                       //lowest reading of the period
    let highest: Int                      //highest reading of the period
    let piece: Int                        //which piece of line it belongs to, a gap starts a new piece
    var id: Date { time }                 //one point per period, so the time identifies it
  }

  //turns the summaries into points, starting a new line piece after each gap
  private var points: [Point] {
    var result: [Point] = []
    var piece = 0
    var previous_time: Date?
    for summary in summaries {
      guard let value = average(summary), let low = lowest(summary), let high = highest(summary) else {
        continue
      }

      //a gap longer than two periods starts a new piece of line
      if let previous_time, summary.start.timeIntervalSince(previous_time) > 2 * range.period_s {
        piece = piece + 1
      }
      previous_time = summary.start

      //the point sits in the middle of its period
      let middle = summary.start.addingTimeInterval(range.period_s / 2)
      result.append(Point(
        time: middle,
        average: value,
        lowest: low,
        highest: high,
        piece: piece))
    }
    return result
  }

  var body: some View {
    let points = points

    //if there are no readings in this range, say so instead of drawing an empty graph
    if points.isEmpty {
      Text("No readings in this range")
        .font(.caption)
        .foregroundStyle(.secondary)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
    } else {
      Chart(points) { point in
        AreaMark(
          x: .value("Time", point.time),
          yStart: .value("Lowest", point.lowest),
          yEnd: .value("Highest", point.highest),
          series: .value("Piece", point.piece))
        .foregroundStyle(color.opacity(0.2))
        LineMark(
          x: .value("Time", point.time),
          y: .value("Average", point.average),
          series: .value("Piece", point.piece))
        .foregroundStyle(color)
      }
      .chartXScale(domain: now.addingTimeInterval(-range.length_s)...now)
      .chartYScale(domain: y_axis_range(points.map { $0.lowest } + points.map { $0.highest }, percent: percent_axis))
    }
  }
}

//average, lowest and highest value of the whole range, shown under a graph
struct HistoryNumbers: View {
  let average: Double?                    //nil when there were no readings
  let lowest: Int?                        //nil when there were no readings
  let highest: Int?                       //nil when there were no readings
  let unit: String                        //written after each number

  var body: some View {
    HStack {
      number("Average", average.map { String(Int($0.rounded())) })
      number("Lowest", lowest.map { String($0) })
      number("Highest", highest.map { String($0) })
    }
  }

  //one labelled number, a dash when there is no value
  private func number(_ title: String, _ value: String?) -> some View {
    VStack(spacing: 2) {
      Text(title)
        .font(.caption)
        .foregroundStyle(.secondary)
      Text("\(value ?? "—") \(unit)")
        .font(.headline)
        .monospacedDigit()
    }
    .frame(maxWidth: .infinity)
  }
}
