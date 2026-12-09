import SwiftUI

@main
struct LittleBuddyApp: App {
    @StateObject private var reactions: ReactionEngine
    @StateObject private var ble: BLEController
    @StateObject private var locationStreamer: LocationStreamer

    init() {
        let reactionEngine = ReactionEngine()
        let bleController = BLEController(reactions: reactionEngine)
        let streamer = LocationStreamer(ble: bleController)

        _reactions = StateObject(wrappedValue: reactionEngine)
        _ble = StateObject(wrappedValue: bleController)
        _locationStreamer = StateObject(wrappedValue: streamer)
    }

    var body: some Scene {
        WindowGroup {
            ContentView(ble: ble, reactions: reactions, locationStreamer: locationStreamer)
                .onAppear {
                    reactions.requestNotificationPermission()
                }
        }
    }
}
