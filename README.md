# iPhone app

Open `HealthWatch.xcodeproj` in Xcode, select a development team, and run on an iPhone with Bluetooth enabled. The app targets iOS 17 and uses CoreBluetooth, SwiftUI, Charts, and local JSON storage. No cloud service or HealthKit permission is required.

The main screen has a connect bar, today's steps, and the heart rate and SpO2, each with a graph of the last hour. Between readings the last valid value stays on screen in grey, with its time. If the connection drops, the app keeps reconnecting until you tap Disconnect.

Tap the heart rate or SpO2 to open the history: one summary per minute (average, lowest, highest), kept for 30 days, shown by day, week or month and exportable as CSV. Long-press the heart rate to share the last ten minutes of pulse diagnostics.

History also stores up to 10,000 snapshots, one per minute (about seven days of continuous connection); time while disconnected is not reconstructed. Daily step increments are assigned to the iPhone's receipt date. If the watch resets while disconnected, the gap cannot be recovered. SpO2 comes from a textbook formula shifted so a resting wrist reads 97%; it is not calibrated and is labelled as an estimate.

Without full Xcode, `xcrun swiftc -typecheck -swift-version 5 -target arm64-apple-macos14.0 HealthWatch/*.swift` checks everything except the SwiftUI `@State` macro.
