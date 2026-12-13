import SwiftUI                    //library for the app and its screens

//app entry: one history store and one bluetooth manager shared by every screen
@main
struct HealthWatchApp: App {
  @StateObject private var history = HistoryStore()          //saved snapshots
  @StateObject private var bluetooth = BluetoothManager()    //connection to the watch
  @Environment(\.scenePhase) private var scene_phase         //app in front, inactive or in background

  var body: some Scene {
    WindowGroup {
      ContentView()
        .environmentObject(history)
        .environmentObject(bluetooth)
        .onAppear { bluetooth.history = history }            //every good packet goes into history
    }
    .onChange(of: scene_phase) { _, phase in
      //history is saved every 5 s at most, so save now before the app may be suspended
      if phase == .background || phase == .inactive {
        history.save_now()
      }
    }
  }
}
