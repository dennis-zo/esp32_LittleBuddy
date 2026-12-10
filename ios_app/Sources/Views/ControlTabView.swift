import SwiftUI

struct ControlTabView: View {
    @ObservedObject var ble: BLEController

    @State private var messageText: String = ""
    @State private var brightnessSlider: Double = 100
    @State private var showShutdownConfirm = false

    private let expressionColumns = [
        GridItem(.adaptive(minimum: 74), spacing: 10)
    ]

    var body: some View {
        NavigationStack {
            ScrollView {
                VStack(spacing: 16) {
                    statusHeroCard
                    quickActionsSection
                    focusAndDriveSection
                    screenSwitcherSection
                    messageSenderSection
                    expressionsGridSection
                    displayAndPowerSection
                }
                .padding(.horizontal, 16)
                .padding(.top, 8)
                .padding(.bottom, 28)
            }
            .background(Color.hudBackground.ignoresSafeArea())
            .navigationTitle("החבר הקטן")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .topBarTrailing) {
                    Button {
                        if ble.isConnected {
                            ble.requestStatus()
                        } else if !ble.demoMode {
                            ble.startScan()
                        }
                    } label: {
                        Image(systemName: ble.isConnected ? "arrow.clockwise.circle.fill" : "dot.radiowaves.left.and.right")
                            .foregroundColor(.hudCyan)
                    }
                }
            }
            .onChange(of: ble.state.brightness) { newVal in
                brightnessSlider = Double(newVal)
            }
            .onAppear {
                brightnessSlider = Double(ble.state.brightness)
            }
            .alert("לכבות את החבר הקטן?", isPresented: $showShutdownConfirm) {
                Button("ביטול", role: .cancel) {}
                Button("כיבוי", role: .destructive) {
                    ble.sendPowerOff()
                }
            } message: {
                Text("המכשיר יציג מסך לילה טוב ויכבה את עצמו. להדלקה מחדש יהיה צורך ללחוץ על הכפתור במכשיר.")
            }
        }
    }

    // MARK: - Hero Status Card

    private var statusHeroCard: some View {
        HStack(spacing: 14) {
            BuddyFaceView(expression: ble.state.expression, isConnected: ble.canControl)

            VStack(alignment: .leading, spacing: 8) {
                HStack(spacing: 6) {
                    Circle()
                        .fill(ble.isConnected ? Color.green : (ble.demoMode ? Color.hudAmber : Color.red))
                        .frame(width: 9, height: 9)
                    Text(ble.isConnected ? ble.connectedDeviceName : ble.statusText)
                        .font(.subheadline.weight(.semibold))
                        .foregroundColor(.white)
                        .lineLimit(1)
                }

                HStack(spacing: 12) {
                    Label(
                        "\(ble.state.battery)%",
                        systemImage: ble.state.isCharging ? "battery.100.bolt" : "battery.75"
                    )
                    .font(.caption.weight(.bold))
                    .foregroundColor(ble.state.isCharging ? .green : .hudMint)

                    Label(ble.state.expression.labelHe, systemImage: "sparkles")
                        .font(.caption.weight(.semibold))
                        .foregroundColor(ble.state.expression.accentColor)
                }

                VStack(alignment: .leading, spacing: 4) {
                    HStack {
                        Text("מצב רוח")
                            .font(.caption2)
                            .foregroundColor(.gray)
                        Spacer()
                        Text("\(ble.state.mood)%")
                            .font(.caption2.monospacedDigit().weight(.bold))
                            .foregroundColor(.hudCyan)
                    }
                    ProgressView(value: Double(ble.state.mood), total: 100)
                        .tint(ble.state.expression.accentColor)
                }

                if !ble.canControl {
                    Button {
                        ble.startScan()
                    } label: {
                        Text(ble.isScanning ? "סורק..." : "התחבר ב-Bluetooth")
                            .font(.caption.weight(.bold))
                            .foregroundColor(.hudBackground)
                            .padding(.horizontal, 12)
                            .padding(.vertical, 6)
                            .background(Color.hudCyan)
                            .clipShape(Capsule())
                    }
                }
            }

            Spacer(minLength: 0)
        }
        .padding(14)
        .background(Color.hudCard)
        .overlay(
            RoundedRectangle(cornerRadius: 20, style: .continuous)
                .stroke(ble.canControl ? Color.hudCyan.opacity(0.35) : Color.hudCardBorder, lineWidth: 1)
        )
        .clipShape(RoundedRectangle(cornerRadius: 20, style: .continuous))
    }

    // MARK: - Quick Interactive Actions

    private var quickActionsSection: some View {
        VStack(alignment: .leading, spacing: 10) {
            sectionHeader("פעולות מהירות", icon: "bolt.heart.fill")

            LazyVGrid(columns: [GridItem(.flexible()), GridItem(.flexible()), GridItem(.flexible())], spacing: 10) {
                actionButton(title: "ליטוף", icon: "hand.wave.fill", color: Color(hex: 0x34D399)) {
                    ble.sendAction("pet")
                }
                actionButton(title: "אהבה", icon: "heart.fill", color: Color(hex: 0xFB7185)) {
                    ble.sendAction("love")
                }
                actionButton(title: "בופ!", icon: "hand.tap.fill", color: Color(hex: 0xFACC15)) {
                    ble.sendAction("boop")
                }
                actionButton(title: "ריקוד", icon: "music.note", color: Color(hex: 0x38BDF8)) {
                    ble.sendAction("dance")
                }
                actionButton(title: "להעיר", icon: "sun.max.fill", color: Color(hex: 0xFFB800)) {
                    ble.sendAction("wake")
                }
                actionButton(title: "לישון", icon: "moon.zzz.fill", color: Color(hex: 0x818CF8)) {
                    ble.sendAction("sleep")
                }
            }
        }
        .disabled(!ble.canControl)
        .opacity(ble.canControl ? 1.0 : 0.45)
    }

    private func actionButton(title: String, icon: String, color: Color, action: @escaping () -> Void) -> some View {
        Button(action: action) {
            VStack(spacing: 6) {
                Image(systemName: icon)
                    .font(.title3)
                    .foregroundColor(color)
                Text(title)
                    .font(.caption.weight(.semibold))
                    .foregroundColor(.white)
            }
            .frame(maxWidth: .infinity)
            .padding(.vertical, 12)
            .background(Color.hudCard)
            .overlay(
                RoundedRectangle(cornerRadius: 14, style: .continuous)
                    .stroke(color.opacity(0.35), lineWidth: 1)
            )
            .clipShape(RoundedRectangle(cornerRadius: 14, style: .continuous))
        }
        .buttonStyle(.plain)
    }

    // MARK: - Focus Pomodoro & Car Mode

    private var focusAndDriveSection: some View {
        VStack(alignment: .leading, spacing: 10) {
            sectionHeader("ריכוז ונהיגה", icon: "timer")

            VStack(spacing: 12) {
                HStack {
                    Label("טיימר פומודורו 🍅", systemImage: "eyeglasses")
                        .font(.subheadline.weight(.semibold))
                        .foregroundColor(.white)
                    Spacer()
                    if ble.state.pomoRemainingSec > 0 {
                        let m = ble.state.pomoRemainingSec / 60
                        let s = ble.state.pomoRemainingSec % 60
                        Text(String(format: "%02d:%02d", m, s))
                            .font(.subheadline.monospacedDigit().weight(.bold))
                            .foregroundColor(.hudAmber)
                    }
                }

                HStack(spacing: 8) {
                    ForEach([5, 15, 25, 45], id: \.self) { mins in
                        Button {
                            ble.sendPomodoro(minutes: mins)
                        } label: {
                            Text("\(mins) דק׳")
                                .font(.caption.weight(.bold))
                                .foregroundColor(.hudBackground)
                                .frame(maxWidth: .infinity)
                                .padding(.vertical, 8)
                                .background(Color.hudAmber)
                                .clipShape(RoundedRectangle(cornerRadius: 10))
                        }
                        .buttonStyle(.plain)
                    }
                    if ble.state.pomoRemainingSec > 0 {
                        Button {
                            ble.sendPomodoro(minutes: 0)
                        } label: {
                            Text("עצור")
                                .font(.caption.weight(.bold))
                                .foregroundColor(.white)
                                .padding(.horizontal, 12)
                                .padding(.vertical, 8)
                                .background(Color.red.opacity(0.45))
                                .clipShape(RoundedRectangle(cornerRadius: 10))
                        }
                        .buttonStyle(.plain)
                    }
                }

                Divider().background(Color.hudCardBorder)

                Toggle(isOn: Binding(
                    get: { ble.state.driveActive },
                    set: { ble.sendDriveMode($0) }
                )) {
                    VStack(alignment: .leading, spacing: 2) {
                        Label("מצב רכב / נהיגה 🚗", systemImage: "car.fill")
                            .font(.subheadline.weight(.semibold))
                            .foregroundColor(.white)
                        Text("מופעל גם אוטומטית כשמהירות ה-GPS מעל 25 קמ״ש")
                            .font(.caption2)
                            .foregroundColor(.gray)
                    }
                }
                .tint(.hudAmber)
            }
            .padding(14)
            .background(Color.hudCard)
            .overlay(RoundedRectangle(cornerRadius: 16).stroke(Color.hudCardBorder, lineWidth: 1))
            .clipShape(RoundedRectangle(cornerRadius: 16))
        }
        .disabled(!ble.canControl)
        .opacity(ble.canControl ? 1.0 : 0.45)
    }

    // MARK: - 5-Screen Switcher

    private var screenSwitcherSection: some View {
        VStack(alignment: .leading, spacing: 10) {
            sectionHeader("מסכים במכשיר", icon: "rectangle.grid.2x2.fill")

            ScrollView(.horizontal, showsIndicators: false) {
                HStack(spacing: 10) {
                    ForEach(BuddyTab.allCases) { tab in
                        let selected = (ble.state.currentTab == tab)
                        Button {
                            ble.sendTab(tab)
                        } label: {
                            HStack(spacing: 6) {
                                Image(systemName: tab.icon)
                                    .font(.caption)
                                Text(tab.title)
                                    .font(.caption.weight(.bold))
                            }
                            .foregroundColor(selected ? .hudBackground : .white)
                            .padding(.horizontal, 14)
                            .padding(.vertical, 10)
                            .background(selected ? Color.hudCyan : Color.hudCard)
                            .overlay(
                                Capsule()
                                    .stroke(selected ? Color.hudCyan : Color.hudCardBorder, lineWidth: 1)
                            )
                            .clipShape(Capsule())
                        }
                        .buttonStyle(.plain)
                    }
                }
            }
        }
        .disabled(!ble.canControl)
        .opacity(ble.canControl ? 1.0 : 0.45)
    }

    // MARK: - Message Sender

    private var messageSenderSection: some View {
        VStack(alignment: .leading, spacing: 10) {
            sectionHeader("שליחת הודעה למסך", icon: "bubble.left.and.text.bubble.right.fill")

            VStack(spacing: 10) {
                HStack(spacing: 8) {
                    TextField("כתוב הודעה בעברית או אנגלית...", text: $messageText)
                        .textFieldStyle(.plain)
                        .padding(10)
                        .background(Color.hudBackground)
                        .clipShape(RoundedRectangle(cornerRadius: 10))
                        .foregroundColor(.white)

                    Button {
                        ble.sendMessage(title: "iPhone", body: messageText)
                        messageText = ""
                    } label: {
                        Image(systemName: "paperplane.fill")
                            .font(.headline)
                            .foregroundColor(.hudBackground)
                            .padding(11)
                            .background(Color.hudCyan)
                            .clipShape(RoundedRectangle(cornerRadius: 10))
                    }
                    .disabled(messageText.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
                }

                ScrollView(.horizontal, showsIndicators: false) {
                    HStack(spacing: 8) {
                        ForEach(["היי חבר קטן!", "זמן לקפה", "אוהב אותך!", "בוא נצא!"], id: \.self) { preset in
                            Button {
                                ble.sendMessage(title: "iPhone", body: preset)
                            } label: {
                                Text(preset)
                                    .font(.caption2.weight(.semibold))
                                    .foregroundColor(.hudMint)
                                    .padding(.horizontal, 10)
                                    .padding(.vertical, 6)
                                    .background(Color.hudBackground)
                                    .overlay(Capsule().stroke(Color.hudMint.opacity(0.3), lineWidth: 1))
                                    .clipShape(Capsule())
                            }
                            .buttonStyle(.plain)
                        }
                    }
                }
            }
            .padding(12)
            .background(Color.hudCard)
            .overlay(RoundedRectangle(cornerRadius: 16).stroke(Color.hudCardBorder, lineWidth: 1))
            .clipShape(RoundedRectangle(cornerRadius: 16))
        }
        .disabled(!ble.canControl)
        .opacity(ble.canControl ? 1.0 : 0.45)
    }

    // MARK: - Expressions Grid

    private var expressionsGridSection: some View {
        VStack(alignment: .leading, spacing: 10) {
            sectionHeader("הבעות פנים", icon: "face.smiling.fill")

            LazyVGrid(columns: expressionColumns, spacing: 10) {
                ForEach(BuddyExpression.allCases) { expr in
                    let isActive = ble.state.expression == expr
                    Button {
                        ble.sendExpression(expr)
                    } label: {
                        VStack(spacing: 4) {
                            Text(expr.emoji)
                                .font(.title2)
                            Text(expr.labelHe)
                                .font(.caption2.weight(.semibold))
                                .foregroundColor(isActive ? .white : .gray)
                        }
                        .frame(maxWidth: .infinity)
                        .padding(.vertical, 10)
                        .background(isActive ? expr.accentColor.opacity(0.22) : Color.hudCard)
                        .overlay(
                            RoundedRectangle(cornerRadius: 12, style: .continuous)
                                .stroke(isActive ? expr.accentColor : Color.hudCardBorder, lineWidth: isActive ? 1.5 : 1)
                        )
                        .clipShape(RoundedRectangle(cornerRadius: 12, style: .continuous))
                    }
                    .buttonStyle(.plain)
                }
            }
        }
        .disabled(!ble.canControl)
        .opacity(ble.canControl ? 1.0 : 0.45)
    }

    // MARK: - Display & Power

    private var displayAndPowerSection: some View {
        VStack(alignment: .leading, spacing: 10) {
            sectionHeader("מסך וכיבוי", icon: "sun.max.circle.fill")

            VStack(spacing: 14) {
                HStack {
                    Image(systemName: "sun.min.fill").foregroundColor(.gray)
                    Slider(value: $brightnessSlider, in: 10...100, step: 5) { editing in
                        if !editing {
                            ble.sendBrightness(Int(brightnessSlider))
                        }
                    }
                    .tint(.hudCyan)
                    Image(systemName: "sun.max.fill").foregroundColor(.hudAmber)
                    Text("\(Int(brightnessSlider))%")
                        .font(.caption.monospacedDigit().weight(.bold))
                        .foregroundColor(.white)
                        .frame(width: 38)
                }

                Divider().background(Color.hudCardBorder)

                Button(role: .destructive) {
                    showShutdownConfirm = true
                } label: {
                    HStack {
                        Image(systemName: "power")
                        Text("כיבוי מרחוק (לילה טוב)")
                            .fontWeight(.semibold)
                    }
                    .frame(maxWidth: .infinity)
                    .padding(.vertical, 10)
                    .background(Color.red.opacity(0.16))
                    .foregroundColor(Color(hex: 0xFB7185))
                    .overlay(RoundedRectangle(cornerRadius: 12).stroke(Color.red.opacity(0.35), lineWidth: 1))
                    .clipShape(RoundedRectangle(cornerRadius: 12))
                }
                .buttonStyle(.plain)
            }
            .padding(14)
            .background(Color.hudCard)
            .overlay(RoundedRectangle(cornerRadius: 16).stroke(Color.hudCardBorder, lineWidth: 1))
            .clipShape(RoundedRectangle(cornerRadius: 16))
        }
        .disabled(!ble.canControl)
        .opacity(ble.canControl ? 1.0 : 0.45)
    }

    private func sectionHeader(_ title: String, icon: String) -> some View {
        Label(title, systemImage: icon)
            .font(.headline)
            .foregroundColor(.hudMint)
    }
}
