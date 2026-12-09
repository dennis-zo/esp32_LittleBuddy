import SwiftUI

struct ReactionsTabView: View {
    @ObservedObject var ble: BLEController
    @ObservedObject var reactions: ReactionEngine
    @ObservedObject var locationStreamer: LocationStreamer

    var body: some View {
        NavigationStack {
            ScrollView {
                VStack(spacing: 16) {
                    globalReactionsCard
                    gpsStreamCard
                    perEventRulesCard
                    liveEventsFeedCard
                }
                .padding(.horizontal, 16)
                .padding(.top, 8)
                .padding(.bottom, 28)
            }
            .background(Color.hudBackground.ignoresSafeArea())
            .navigationTitle("תגובות ואירועים")
            .navigationBarTitleDisplayMode(.inline)
        }
    }

    private var globalReactionsCard: some View {
        VStack(alignment: .leading, spacing: 12) {
            Label("איך האייפון יגיב לפעולות?", systemImage: "iphone.radiowaves.left.and.right")
                .font(.headline)
                .foregroundColor(.hudMint)

            VStack(spacing: 10) {
                Toggle(isOn: $reactions.settings.hapticsEnabled) {
                    Label("רטט (Haptics)", systemImage: "waveform")
                        .foregroundColor(.white)
                }
                .tint(.hudCyan)

                Divider().background(Color.hudCardBorder)

                Toggle(isOn: $reactions.settings.soundsEnabled) {
                    Label("אפקטים קוליים", systemImage: "speaker.wave.2.fill")
                        .foregroundColor(.white)
                }
                .tint(.hudCyan)

                Divider().background(Color.hudCardBorder)

                Toggle(isOn: $reactions.settings.notificationsEnabled) {
                    Label("התראות מקומיות באייפון", systemImage: "bell.badge.fill")
                        .foregroundColor(.white)
                }
                .tint(.hudCyan)
            }
            .padding(14)
            .background(Color.hudCard)
            .overlay(RoundedRectangle(cornerRadius: 16).stroke(Color.hudCardBorder, lineWidth: 1))
            .clipShape(RoundedRectangle(cornerRadius: 16))
        }
    }

    private var gpsStreamCard: some View {
        VStack(alignment: .leading, spacing: 10) {
            Label("שידור GPS וסוללה למכ״ם", systemImage: "location.north.circle.fill")
                .font(.headline)
                .foregroundColor(.hudMint)

            VStack(alignment: .leading, spacing: 8) {
                Toggle(isOn: $locationStreamer.isStreaming) {
                    VStack(alignment: .leading, spacing: 2) {
                        Text("שדר מיקום חי לחבר הקטן")
                            .font(.subheadline.weight(.semibold))
                            .foregroundColor(.white)
                        Text("מעדכן את מכ״ם הטיסות ומזג האוויר לפי האייפון")
                            .font(.caption)
                            .foregroundColor(.gray)
                    }
                }
                .tint(.hudMint)

                Text("סטטוס GPS: \(locationStreamer.lastCoordinateText)")
                    .font(.caption.monospacedDigit())
                    .foregroundColor(.hudCyan)
            }
            .padding(14)
            .background(Color.hudCard)
            .overlay(RoundedRectangle(cornerRadius: 16).stroke(Color.hudCardBorder, lineWidth: 1))
            .clipShape(RoundedRectangle(cornerRadius: 16))
        }
    }

    private var perEventRulesCard: some View {
        VStack(alignment: .leading, spacing: 10) {
            Label("אירועים מהחבר הקטן", systemImage: "slider.horizontal.3")
                .font(.headline)
                .foregroundColor(.hudMint)

            VStack(spacing: 10) {
                Toggle("ליטוף ואהבה", isOn: $reactions.settings.reactToPet).tint(.hudCyan)
                Divider().background(Color.hudCardBorder)
                Toggle("נגיעות במסך", isOn: $reactions.settings.reactToTap).tint(.hudCyan)
                Divider().background(Color.hudCardBorder)
                Toggle("ניעור (חיישן תנועה)", isOn: $reactions.settings.reactToShake).tint(.hudCyan)
                Divider().background(Color.hudCardBorder)
                Toggle("השכבה והרמה", isOn: $reactions.settings.reactToPosture).tint(.hudCyan)
                Divider().background(Color.hudCardBorder)
                Toggle("חיבור / ניתוק טעינה", isOn: $reactions.settings.reactToCharging).tint(.hudCyan)
                Divider().background(Color.hudCardBorder)
                Toggle("התראת סוללה נמוכה", isOn: $reactions.settings.reactToLowBattery).tint(.hudCyan)
            }
            .foregroundColor(.white)
            .font(.subheadline)
            .padding(14)
            .background(Color.hudCard)
            .overlay(RoundedRectangle(cornerRadius: 16).stroke(Color.hudCardBorder, lineWidth: 1))
            .clipShape(RoundedRectangle(cornerRadius: 16))
        }
    }

    private var liveEventsFeedCard: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack {
                Label("יומן אירועים חי", systemImage: "list.bullet.rectangle.portrait.fill")
                    .font(.headline)
                    .foregroundColor(.hudMint)
                Spacer()
                if !ble.eventLog.isEmpty {
                    Button("נקה") {
                        ble.clearEventLog()
                    }
                    .font(.caption.weight(.bold))
                    .foregroundColor(.hudCyan)
                }
            }

            // Quick test buttons
            HStack(spacing: 8) {
                testEventButton("בדוק ליטוף", event: "love")
                testEventButton("בדוק ניעור", event: "shake")
                testEventButton("בדוק טעינה", event: "charging")
            }

            if ble.eventLog.isEmpty {
                VStack(spacing: 8) {
                    Image(systemName: "sparkles")
                        .font(.title2)
                        .foregroundColor(.gray)
                    Text("עדיין אין אירועים")
                        .font(.subheadline.weight(.semibold))
                        .foregroundColor(.gray)
                    Text("גע בחבר הקטן, נער אותו או לחץ על אחד מכפתורי הבדיקה למעלה.")
                        .font(.caption)
                        .foregroundColor(.gray.opacity(0.8))
                        .multilineTextAlignment(.center)
                }
                .frame(maxWidth: .infinity)
                .padding(24)
                .background(Color.hudCard)
                .overlay(RoundedRectangle(cornerRadius: 16).stroke(Color.hudCardBorder, lineWidth: 1))
                .clipShape(RoundedRectangle(cornerRadius: 16))
            } else {
                VStack(spacing: 8) {
                    ForEach(ble.eventLog) { item in
                        HStack(spacing: 12) {
                            Image(systemName: item.icon)
                                .font(.title3)
                                .foregroundColor(item.color)
                                .frame(width: 34, height: 34)
                                .background(item.color.opacity(0.16))
                                .clipShape(Circle())

                            VStack(alignment: .leading, spacing: 2) {
                                Text(item.title)
                                    .font(.subheadline.weight(.semibold))
                                    .foregroundColor(.white)
                                Text(item.subtitle)
                                    .font(.caption)
                                    .foregroundColor(.gray)
                            }

                            Spacer()

                            Text(item.timestamp, style: .time)
                                .font(.caption2.monospacedDigit())
                                .foregroundColor(.gray)
                        }
                        .padding(12)
                        .background(Color.hudCard)
                        .overlay(RoundedRectangle(cornerRadius: 14).stroke(Color.hudCardBorder, lineWidth: 1))
                        .clipShape(RoundedRectangle(cornerRadius: 14))
                    }
                }
            }
        }
    }

    private func testEventButton(_ label: String, event: String) -> some View {
        Button {
            ble.simulateIncomingEvent(name: event, extra: 1)
        } label: {
            Text(label)
                .font(.caption2.weight(.bold))
                .foregroundColor(.hudCyan)
                .frame(maxWidth: .infinity)
                .padding(.vertical, 8)
                .background(Color.hudCard)
                .overlay(RoundedRectangle(cornerRadius: 10).stroke(Color.hudCyan.opacity(0.35), lineWidth: 1))
                .clipShape(RoundedRectangle(cornerRadius: 10))
        }
        .buttonStyle(.plain)
    }
}
