import SwiftUI

struct DeviceTabView: View {
    @ObservedObject var ble: BLEController

    var body: some View {
        NavigationStack {
            ScrollView {
                VStack(spacing: 16) {
                    connectionCard
                    telemetryCard
                    discoveredDevicesCard
                    preferencesCard
                }
                .padding(.horizontal, 16)
                .padding(.top, 8)
                .padding(.bottom, 28)
            }
            .background(Color.hudBackground.ignoresSafeArea())
            .navigationTitle("חיבור והגדרות")
            .navigationBarTitleDisplayMode(.inline)
        }
    }

    private var connectionCard: some View {
        VStack(alignment: .leading, spacing: 12) {
            Label("חיבור Bluetooth (BLE)", systemImage: "antenna.radiowaves.left.and.right")
                .font(.headline)
                .foregroundColor(.hudMint)

            VStack(spacing: 12) {
                HStack {
                    VStack(alignment: .leading, spacing: 4) {
                        Text(ble.isConnected ? "מחובר אל \(ble.connectedDeviceName)" : ble.statusText)
                            .font(.subheadline.weight(.bold))
                            .foregroundColor(.white)
                        Text("פרוטוקול: SmallFrand-HUD Nordic UART")
                            .font(.caption)
                            .foregroundColor(.gray)
                    }
                    Spacer()
                    Circle()
                        .fill(ble.isConnected ? Color.green : (ble.isScanning ? Color.hudAmber : Color.red))
                        .frame(width: 12, height: 12)
                }

                HStack(spacing: 10) {
                    if ble.isConnected {
                        Button {
                            ble.disconnect(disableAutoReconnect: true)
                        } label: {
                            Text("נתק")
                                .font(.subheadline.weight(.bold))
                                .frame(maxWidth: .infinity)
                                .padding(.vertical, 10)
                                .background(Color.red.opacity(0.2))
                                .foregroundColor(Color(hex: 0xFB7185))
                                .clipShape(RoundedRectangle(cornerRadius: 12))
                        }
                        .buttonStyle(.plain)
                    } else {
                        Button {
                            if ble.isScanning {
                                ble.stopScan()
                            } else {
                                ble.startScan()
                            }
                        } label: {
                            Text(ble.isScanning ? "עצור סריקה" : "סרוק והתחבר")
                                .font(.subheadline.weight(.bold))
                                .frame(maxWidth: .infinity)
                                .padding(.vertical, 10)
                                .background(Color.hudCyan)
                                .foregroundColor(.hudBackground)
                                .clipShape(RoundedRectangle(cornerRadius: 12))
                        }
                        .buttonStyle(.plain)
                        .disabled(ble.demoMode)
                    }
                }
            }
            .padding(14)
            .background(Color.hudCard)
            .overlay(RoundedRectangle(cornerRadius: 16).stroke(Color.hudCardBorder, lineWidth: 1))
            .clipShape(RoundedRectangle(cornerRadius: 16))
        }
    }

    private var telemetryCard: some View {
        VStack(alignment: .leading, spacing: 10) {
            Label("טלמטריה חיה מהמכשיר", systemImage: "cpu.fill")
                .font(.headline)
                .foregroundColor(.hudMint)

            VStack(spacing: 10) {
                infoRow("סוללה", value: "\(ble.state.battery)%\(ble.state.isCharging ? " (בטעינה ⚡️)" : "")")
                Divider().background(Color.hudCardBorder)
                infoRow("מצב רוח", value: "\(ble.state.mood)% • \(ble.state.expression.labelHe)")
                Divider().background(Color.hudCardBorder)
                infoRow("מסך פעיל", value: ble.state.currentTab.title)
                Divider().background(Color.hudCardBorder)
                infoRow("בהירות מסך", value: "\(ble.state.brightness)%")
                Divider().background(Color.hudCardBorder)
                infoRow("רשת Wi-Fi", value: ble.state.wifiConnected ? (ble.state.wifiSSID.isEmpty ? "מחובר" : ble.state.wifiSSID) : "לא מחובר")
            }
            .padding(14)
            .background(Color.hudCard)
            .overlay(RoundedRectangle(cornerRadius: 16).stroke(Color.hudCardBorder, lineWidth: 1))
            .clipShape(RoundedRectangle(cornerRadius: 16))
        }
    }

    private var discoveredDevicesCard: some View {
        VStack(alignment: .leading, spacing: 10) {
            Label("מכשירים שנמצאו", systemImage: "dot.radiowaves.right")
                .font(.headline)
                .foregroundColor(.hudMint)

            if ble.discoveredDevices.isEmpty {
                Text("לחץ על ״סרוק והתחבר״ כשהחבר הקטן דולק בקרבת האייפון.")
                    .font(.caption)
                    .foregroundColor(.gray)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(14)
                    .background(Color.hudCard)
                    .overlay(RoundedRectangle(cornerRadius: 16).stroke(Color.hudCardBorder, lineWidth: 1))
                    .clipShape(RoundedRectangle(cornerRadius: 16))
            } else {
                VStack(spacing: 8) {
                    ForEach(ble.discoveredDevices) { device in
                        Button {
                            ble.connect(to: device)
                        } label: {
                            HStack {
                                Image(systemName: "bolt.horizontal.circle.fill")
                                    .foregroundColor(.hudCyan)
                                VStack(alignment: .leading) {
                                    Text(device.name)
                                        .font(.subheadline.weight(.semibold))
                                        .foregroundColor(.white)
                                    Text("קליטה: \(device.rssi) dBm")
                                        .font(.caption2)
                                        .foregroundColor(.gray)
                                }
                                Spacer()
                                Text("התחבר")
                                    .font(.caption.weight(.bold))
                                    .foregroundColor(.hudCyan)
                            }
                            .padding(12)
                            .background(Color.hudCard)
                            .overlay(RoundedRectangle(cornerRadius: 14).stroke(Color.hudCyan.opacity(0.35), lineWidth: 1))
                            .clipShape(RoundedRectangle(cornerRadius: 14))
                        }
                        .buttonStyle(.plain)
                    }
                }
            }
        }
    }

    private var preferencesCard: some View {
        VStack(alignment: .leading, spacing: 10) {
            Label("העדפות", systemImage: "gearshape.fill")
                .font(.headline)
                .foregroundColor(.hudMint)

            VStack(spacing: 10) {
                Toggle("חיבור אוטומטי ל-SmallFrand-HUD", isOn: $ble.autoReconnect)
                    .tint(.hudCyan)
                    .foregroundColor(.white)

                Divider().background(Color.hudCardBorder)

                Toggle(isOn: $ble.demoMode) {
                    VStack(alignment: .leading, spacing: 2) {
                        Text("מצב הדגמה (בלי מכשיר)")
                            .foregroundColor(.white)
                        Text("מאפשר לנסות את כל הכפתורים והתגובות גם כשהחבר הקטן כבוי")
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
    }

    private func infoRow(_ label: String, value: String) -> some View {
        HStack {
            Text(label)
                .font(.subheadline)
                .foregroundColor(.gray)
            Spacer()
            Text(value)
                .font(.subheadline.weight(.semibold))
                .foregroundColor(.white)
        }
    }
}
