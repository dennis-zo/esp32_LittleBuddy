import SwiftUI

struct ContentView: View {
    @ObservedObject var ble: BLEController
    @ObservedObject var reactions: ReactionEngine
    @ObservedObject var locationStreamer: LocationStreamer

    var body: some View {
        TabView {
            ControlTabView(ble: ble)
                .tabItem {
                    Label("שליטה", systemImage: "gamecontroller.fill")
                }

            ReactionsTabView(ble: ble, reactions: reactions, locationStreamer: locationStreamer)
                .tabItem {
                    Label("תגובות", systemImage: "sparkles")
                }

            DeviceTabView(ble: ble)
                .tabItem {
                    Label("חיבור", systemImage: "antenna.radiowaves.left.and.right")
                }
        }
        .tint(.hudCyan)
        .preferredColorScheme(.dark)
        .environment(\.layoutDirection, .rightToLeft)
    }
}
