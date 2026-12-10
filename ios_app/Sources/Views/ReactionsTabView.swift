import SwiftUI

struct ReactionsTabView: View {
    @ObservedObject var ble: BLEController
    @ObservedObject var reactions: ReactionEngine
    @ObservedObject var locationStreamer: LocationStreamer

    var body: some View {
        NavigationStack {
            ScrollView {
                VStack(spacing: 16) {
                    iphoneToBuddyCard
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

    // MARK: - iPhone Activity -> Little Buddy Reactions (AMS + ANCS)

    private var iphoneToBuddyCard: some View {
        VStack(alignment: .leading, spacing: 10) {
            Label("תגובות החבר לפעילות באייפון", systemImage: "music.note.tv.fill")
                .font(.headline)
                .foregroundColor(.hudMint)

            VStack(alignment: .leading, spacing: 12) {
                HStack(spacing: 8) {
                    statusPill(
                        title: ble.state.amsReady ? "מוזיקה (AMS) פעיל" : "מוזיקה ממתינה לצימוד",
                        active: ble.state.amsReady,
                        color: Color(hex: 0xA855F7)
                    )
                    statusPill(
                        title: ble.state.ancsReady ? "התראות (ANCS) פעיל" : "התראות ממתינות לצימוד",
                        active: ble.state.ancsReady,
                        color: Color(hex: 0x25D366)
                    )
                }

                if !ble.state.amsReady && !ble.state.ancsReady && !ble.demoMode {
                    Text("טיפ: ברגע שמתחברים ל-SmallFrand-HUD, אשר את חלון ה-Bluetooth Pairing + \"שתף התראות מערכת\" באייפון — ואז ריקוד במוזיקה והתראות WhatsApp יעבדו גם כשהמסך נעול!")
                        .font(.caption2)
                        .foregroundColor(.gray)
                }

                Divider().background(Color.hudCardBorder)

                Toggle(isOn: Binding(
                    get: { ble.state.reactToMusic },
                    set: { ble.sendReactionConfig(music: $0, notif: ble.state.reactToNotif, call: ble.state.reactToCall, health: ble.state.reactToHealth) }
                )) {
                    Label("ריקוד אוטומטי כשמנגנים מוזיקה", systemImage: "music.note")
                        .foregroundColor(.white)
                }
                .tint(Color(hex: 0xA855F7))

                Divider().background(Color.hudCardBorder)

                Toggle(isOn: Binding(
                    get: { ble.state.reactToNotif },
                    set: { ble.sendReactionConfig(music: ble.state.reactToMusic, notif: $0, call: ble.state.reactToCall, health: ble.state.reactToHealth) }
                )) {
                    Label("הודעות WhatsApp / SMS / יומן", systemImage: "message.fill")
                        .foregroundColor(.white)
                }
                .tint(Color(hex: 0x25D366))

                Divider().background(Color.hudCardBorder)

                Toggle(isOn: Binding(
                    get: { ble.state.reactToCall },
                    set: { ble.sendReactionConfig(music: ble.state.reactToMusic, notif: ble.state.reactToNotif, call: $0, health: ble.state.reactToHealth) }
                )) {
                    Label("התראה בשיחות נכנסות ושלא נענו", systemImage: "phone.fill")
                        .foregroundColor(.white)
                }
                .tint(Color(hex: 0x10B981))

                Divider().background(Color.hudCardBorder)

                Toggle(isOn: Binding(
                    get: { ble.state.reactToHealth },
                    set: { ble.sendReactionConfig(music: ble.state.reactToMusic, notif: ble.state.reactToNotif, call: ble.state.reactToCall, health: $0) }
                )) {
                    Label("תזכורת שתיית מים (כל שעה ביום)", systemImage: "drop.fill")
                        .foregroundColor(.white)
                }
                .tint(Color(hex: 0x38BDF8))

                Divider().background(Color.hudCardBorder)

                HStack(spacing: 8) {
                    Button {
                        ble.sendTestReaction(ble.state.musicPlaying ? "music_off" : "music_on")
                    } label: {
                        Text(ble.state.musicPlaying ? "⏹ עצור" : "🎵 ריקוד")
                            .font(.caption2.weight(.bold))
                            .foregroundColor(.white)
                            .frame(maxWidth: .infinity)
                            .padding(.vertical, 8)
                            .background(Color(hex: 0xA855F7).opacity(0.28))
                            .overlay(RoundedRectangle(cornerRadius: 10).stroke(Color(hex: 0xA855F7), lineWidth: 1))
                            .clipShape(RoundedRectangle(cornerRadius: 10))
                    }
                    .buttonStyle(.plain)

                    Button {
                        ble.sendTestReaction("whatsapp")
                    } label: {
                        Text("💬 WhatsApp")
                            .font(.caption2.weight(.bold))
                            .foregroundColor(.white)
                            .frame(maxWidth: .infinity)
                            .padding(.vertical, 8)
                            .background(Color(hex: 0x25D366).opacity(0.24))
                            .overlay(RoundedRectangle(cornerRadius: 10).stroke(Color(hex: 0x25D366), lineWidth: 1))
                            .clipShape(RoundedRectangle(cornerRadius: 10))
                    }
                    .buttonStyle(.plain)

                    Button {
                        ble.sendTestReaction("calendar")
                    } label: {
                        Text("📅 יומן")
                            .font(.caption2.weight(.bold))
                            .foregroundColor(.white)
                            .frame(maxWidth: .infinity)
                            .padding(.vertical, 8)
                            .background(Color(hex: 0x38BDF8).opacity(0.24))
                            .overlay(RoundedRectangle(cornerRadius: 10).stroke(Color(hex: 0x38BDF8), lineWidth: 1))
                            .clipShape(RoundedRectangle(cornerRadius: 10))
                    }
                    .buttonStyle(.plain)

                    Button {
                        ble.sendTestReaction("water")
                    } label: {
                        Text("💧 מים")
                            .font(.caption2.weight(.bold))
                            .foregroundColor(.white)
                            .frame(maxWidth: .infinity)
                            .padding(.vertical, 8)
                            .background(Color(hex: 0x06B6D4).opacity(0.24))
                            .overlay(RoundedRectangle(cornerRadius: 10).stroke(Color(hex: 0x06B6D4), lineWidth: 1))
                            .clipShape(RoundedRectangle(cornerRadius: 10))
                    }
                    .buttonStyle(.plain)
                }
            }
            .font(.subheadline)
            .padding(14)
            .background(Color.hudCard)
            .overlay(RoundedRectangle(cornerRadius: 16).stroke(Color.hudCyan.opacity(0.3), lineWidth: 1))
            .clipShape(RoundedRectangle(cornerRadius: 16))
        }
        .disabled(!ble.canControl)
        .opacity(ble.canControl ? 1.0 : 0.55)
    }

    private func statusPill(title: String, active: Bool, color: Color) -> some View {
        HStack(spacing: 5) {
            Circle()
                .fill(active ? color : Color.gray.opacity(0.5))
                .frame(width: 7, height: 7)
            Text(title)
                .font(.caption2.weight(.semibold))
                .foregroundColor(active ? .white : .gray)
                .lineLimit(1)
        }
        .padding(.horizontal, 8)
        .padding(.vertical, 5)
        .background(active ? color.opacity(0.18) : Color.hudBackground)
        .overlay(Capsule().stroke(active ? color.opacity(0.6) : Color.hudCardBorder, lineWidth: 1))
        .clipShape(Capsule())
    }

    // MARK: - Little Buddy -> iPhone Reactions

    private var globalReactionsCard: some View {
        VStack(alignment: .leading, spacing: 12) {
            Label("איך האייפון יגיב לפעולות החבר?", systemImage: "iphone.radiowaves.left.and.right")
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
                Divider().background(Color.hudCardBorder)
                Toggle("התראת \"אל תשכח אותי!\" בניתוק", isOn: $reactions.settings.dontForgetMeEnabled).tint(.hudAmber)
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
