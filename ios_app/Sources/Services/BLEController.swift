import Foundation
import CoreBluetooth
import SwiftUI
import UIKit

struct DiscoveredDevice: Identifiable, Equatable {
    let id: UUID
    let name: String
    let rssi: Int
    let peripheral: CBPeripheral

    static func == (lhs: DiscoveredDevice, rhs: DiscoveredDevice) -> Bool {
        lhs.id == rhs.id && lhs.rssi == rhs.rssi
    }
}

final class BLEController: NSObject, ObservableObject {
    static weak var shared: BLEController?

    static let serviceUUID = CBUUID(string: "6E400001-B5A3-F393-E0A9-E50E24DCCA9E")
    static let rxUUID      = CBUUID(string: "6E400002-B5A3-F393-E0A9-E50E24DCCA9E")
    static let txUUID      = CBUUID(string: "6E400003-B5A3-F393-E0A9-E50E24DCCA9E")

    @Published var bluetoothState: CBManagerState = .unknown
    @Published var isScanning: Bool = false
    @Published var isConnected: Bool = false
    @Published var connectedDeviceName: String = ""
    @Published var statusText: String = "לא מחובר"
    @Published var discoveredDevices: [DiscoveredDevice] = []
    @Published var state = BuddyState()
    @Published var eventLog: [BuddyEventItem] = []
    @Published var autoReconnect: Bool = true
    @Published var demoMode: Bool = false {
        didSet {
            if demoMode {
                disconnect(disableAutoReconnect: false)
                statusText = "מצב הדגמה פעיל"
            } else {
                statusText = isConnected ? "מחובר" : "לא מחובר"
            }
        }
    }

    let reactions: ReactionEngine

    private var centralManager: CBCentralManager!
    private var connectedPeripheral: CBPeripheral?
    private var rxCharacteristic: CBCharacteristic?
    private var txCharacteristic: CBCharacteristic?
    private var reconnectWorkItem: DispatchWorkItem?
    private var batteryTimer: Timer?
    private var isManualDisconnect = false
    private let lastPeripheralKey = "littlebuddy_last_peripheral_uuid"

    init(reactions: ReactionEngine) {
        self.reactions = reactions
        super.init()
        Self.shared = self
        UIDevice.current.isBatteryMonitoringEnabled = true
        self.centralManager = CBCentralManager(delegate: self, queue: .main)

        NotificationCenter.default.addObserver(
            self,
            selector: #selector(handleAppWillEnterForeground),
            name: UIApplication.willEnterForegroundNotification,
            object: nil
        )

        // Periodically report iPhone battery to Little Buddy (for iPhone Low Battery Guardian!)
        batteryTimer = Timer.scheduledTimer(withTimeInterval: 60.0, repeats: true) { [weak self] _ in
            guard let self = self, self.isConnected, !self.demoMode else { return }
            let lvl = UIDevice.current.batteryLevel
            if lvl >= 0 {
                self.sendPhoneBatteryOnly(Int(lvl * 100))
            }
        }
    }

    @objc private func handleAppWillEnterForeground() {
        guard !demoMode, !isConnected, !isManualDisconnect, centralManager.state == .poweredOn else { return }
        startScan()
    }

    var canControl: Bool {
        isConnected || demoMode
    }

    /// Re-attaches immediately if iOS is already connected to the bonded SmallFrand-HUD at the system level!
    @discardableResult
    private func tryAttachAlreadyConnected() -> Bool {
        // 1. Check peripherals iOS is ALREADY connected to with our UART service (bonded ANCS/AMS devices!)
        let connected = centralManager.retrieveConnectedPeripherals(withServices: [Self.serviceUUID])
        if let target = connected.first(where: { ($0.name ?? "").localizedCaseInsensitiveContains("SmallFrand") }) ?? connected.first {
            let name = target.name ?? "SmallFrand-HUD"
            let device = DiscoveredDevice(id: target.identifier, name: name, rssi: -45, peripheral: target)
            if !discoveredDevices.contains(where: { $0.id == device.id }) {
                discoveredDevices.append(device)
            }
            connect(to: device)
            return true
        }

        // 2. Fallback: retrieve last known bonded peripheral by UUID
        if let savedStr = UserDefaults.standard.string(forKey: lastPeripheralKey),
           let uuid = UUID(uuidString: savedStr),
           let known = centralManager.retrievePeripherals(withIdentifiers: [uuid]).first {
            let name = known.name ?? "SmallFrand-HUD"
            let device = DiscoveredDevice(id: known.identifier, name: name, rssi: -55, peripheral: known)
            if !discoveredDevices.contains(where: { $0.id == device.id }) {
                discoveredDevices.append(device)
            }
            if known.state == .connected || known.state == .connecting {
                connect(to: device)
                return true
            }
        }
        return false
    }

    func startScan() {
        guard !demoMode else { return }
        guard centralManager.state == .poweredOn else {
            statusText = "יש להפעיל Bluetooth"
            return
        }
        isManualDisconnect = false
        discoveredDevices.removeAll()

        // First: instantly attach if iOS Bluetooth is already connected to SmallFrand-HUD!
        if tryAttachAlreadyConnected() {
            return
        }

        isScanning = true
        statusText = "מחפש את SmallFrand-HUD..."
        centralManager.scanForPeripherals(
            withServices: [Self.serviceUUID],
            options: [CBCentralManagerScanOptionAllowDuplicatesKey: false]
        )

        DispatchQueue.main.asyncAfter(deadline: .now() + 12) { [weak self] in
            guard let self = self, self.isScanning, !self.isConnected else { return }
            self.stopScan()
            if !self.tryAttachAlreadyConnected() && self.discoveredDevices.isEmpty {
                self.statusText = "לא נמצא מכשיר — נסה שוב"
            }
        }
    }

    func stopScan() {
        centralManager.stopScan()
        isScanning = false
    }

    func connect(to device: DiscoveredDevice) {
        stopScan()
        isManualDisconnect = false
        connectedPeripheral = device.peripheral
        connectedPeripheral?.delegate = self
        statusText = "מתחבר אל \(device.name)..."
        centralManager.connect(device.peripheral, options: nil)
    }

    func disconnect(disableAutoReconnect: Bool = true) {
        if disableAutoReconnect {
            isManualDisconnect = true
        }
        reconnectWorkItem?.cancel()
        if let peripheral = connectedPeripheral {
            centralManager.cancelPeripheralConnection(peripheral)
        }
        cleanupConnection()
    }

    private func cleanupConnection() {
        isConnected = false
        connectedDeviceName = ""
        rxCharacteristic = nil
        txCharacteristic = nil
        if !demoMode {
            statusText = "מנותק"
        }
    }

    // MARK: - Commands to ESP32

    func sendExpression(_ expr: BuddyExpression) {
        reactions.triggerHaptic(style: .light)
        state.expression = expr
        if demoMode { return }
        sendJSON(["cmd": "expr", "val": expr.rawValue])
    }

    func sendAction(_ action: String) {
        reactions.triggerHaptic(style: .medium)
        if demoMode {
            switch action {
            case "pet":
                state.mood = min(100, state.mood + 12)
                state.expression = .tickled
            case "love":
                state.mood = min(100, state.mood + 18)
                state.expression = .love
            case "boop":
                state.expression = .surprised
            case "dance":
                state.mood = min(100, state.mood + 15)
                state.expression = .dancing
            case "wake":
                state.expression = .waking
            case "sleep":
                state.expression = .sleeping
            default:
                break
            }
            return
        }
        sendJSON(["cmd": "act", "val": action])
    }

    func sendReactionConfig(music: Bool, notif: Bool, call: Bool, health: Bool) {
        state.reactToMusic = music
        state.reactToNotif = notif
        state.reactToCall = call
        state.reactToHealth = health
        if demoMode { return }
        sendJSON(["cmd": "cfg", "music": music, "notif": notif, "call": call, "health": health])
    }

    func sendPomodoro(minutes: Int) {
        reactions.triggerHaptic(style: .medium)
        state.pomoRemainingSec = max(0, minutes * 60)
        if minutes > 0 { state.expression = .focused }
        if demoMode { return }
        sendJSON(["cmd": "pomo", "min": minutes])
    }

    func sendDriveMode(_ enabled: Bool) {
        reactions.triggerHaptic(style: .medium)
        state.driveActive = enabled
        if enabled { state.expression = .driving }
        if demoMode { return }
        sendJSON(["cmd": "drive", "val": enabled])
    }

    func sendTestReaction(_ kind: String) {
        reactions.triggerHaptic(style: .medium)
        if demoMode {
            if kind == "music_on" {
                state.musicPlaying = true
                state.expression = .dancing
            } else if kind == "music_off" {
                state.musicPlaying = false
                state.expression = .happy
            } else if kind == "whatsapp" {
                state.expression = .happy
            } else if kind == "call" {
                state.expression = .surprised
            }
            return
        }
        sendJSON(["cmd": "test", "val": kind])
    }

    func sendTab(_ tab: BuddyTab) {
        reactions.triggerHaptic(style: .light)
        state.currentTab = tab
        if demoMode { return }
        sendJSON(["cmd": "tab", "val": tab.rawValue])
    }

    func sendBrightness(_ value: Int) {
        let clamped = max(5, min(100, value))
        state.brightness = clamped
        if demoMode { return }
        sendJSON(["cmd": "bright", "val": clamped])
    }

    func sendMessage(title: String = "iPhone", body: String) {
        let cleanBody = body.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !cleanBody.isEmpty else { return }
        reactions.triggerNotificationHaptic(.success)
        if demoMode {
            let item = BuddyEventItem(
                timestamp: Date(),
                name: "msg_sent",
                title: "הודעה נשלחה (הדגמה)",
                subtitle: cleanBody,
                icon: "paperplane.fill",
                color: .hudCyan
            )
            prependEvent(item)
            return
        }
        sendJSON(["cmd": "msg", "title": title, "body": cleanBody])
    }

    func sendPowerOff() {
        reactions.triggerNotificationHaptic(.warning)
        if demoMode {
            simulateIncomingEvent(name: "shutdown", extra: 1)
            return
        }
        sendJSON(["cmd": "power", "val": "off"])
    }

    func requestStatus() {
        guard !demoMode else { return }
        sendJSON(["cmd": "status"])
    }

    func sendPhoneTelemetry(lat: Double, lon: Double, alt: Double, speedKmh: Double, heading: Double, battery: Int) {
        guard isConnected, !demoMode else { return }
        sendJSON([
            "lat": lat,
            "lon": lon,
            "alt": alt,
            "spd": speedKmh,
            "hdg": heading,
            "bat": battery
        ])
    }

    func sendPhoneBatteryOnly(_ battery: Int) {
        guard isConnected, !demoMode else { return }
        sendJSON(["bat": battery])
    }

    func simulateIncomingEvent(name: String, extra: Int = 1) {
        let item = reactions.handleEvent(name: name, mood: state.mood, expr: state.expression.rawValue, extra: extra)
        prependEvent(item)
    }

    func clearEventLog() {
        eventLog.removeAll()
    }

    private func sendJSON(_ payload: [String: Any]) {
        guard let peripheral = connectedPeripheral,
              let rx = rxCharacteristic,
              isConnected else { return }
        guard let data = try? JSONSerialization.data(withJSONObject: payload, options: []) else { return }
        let writeType: CBCharacteristicWriteType = rx.properties.contains(.writeWithoutResponse) ? .withoutResponse : .withResponse
        peripheral.writeValue(data, for: rx, type: writeType)
    }

    private func handleIncomingPacket(_ data: Data) {
        guard let json = try? JSONSerialization.jsonObject(with: data, options: []) as? [String: Any],
              let type = json["type"] as? String else {
            return
        }

        if type == "state" {
            if let bat = json["bat"] as? Int { state.battery = bat }
            if let chg = json["chg"] as? Bool { state.isCharging = chg }
            if let mood = json["mood"] as? Int { state.mood = mood }
            if let exprStr = json["expr"] as? String, let expr = BuddyExpression(rawValue: exprStr) {
                state.expression = expr
            }
            if let tabIdx = json["tab"] as? Int, let tab = BuddyTab(rawValue: tabIdx) {
                state.currentTab = tab
            }
            if let bright = json["bright"] as? Int { state.brightness = bright }
            if let wifi = json["wifi"] as? Bool { state.wifiConnected = wifi }
            if let ssid = json["ssid"] as? String { state.wifiSSID = ssid }
            if let ancs = json["ancs"] as? Bool { state.ancsReady = ancs }
            if let ams = json["ams"] as? Bool { state.amsReady = ams }
            if let music = json["music"] as? Bool { state.musicPlaying = music }
            if let rm = json["rMusic"] as? Bool { state.reactToMusic = rm }
            if let rn = json["rNotif"] as? Bool { state.reactToNotif = rn }
            if let rc = json["rCall"] as? Bool { state.reactToCall = rc }
            if let rh = json["rHealth"] as? Bool { state.reactToHealth = rh }
            if let pm = json["pomo"] as? Int { state.pomoRemainingSec = pm }
            if let dr = json["drive"] as? Bool { state.driveActive = dr }
        } else if type == "event" {
            let name = json["name"] as? String ?? "unknown"
            let mood = json["mood"] as? Int ?? state.mood
            let expr = json["expr"] as? String ?? state.expression.rawValue
            let extra = json["val"] as? Int ?? 0

            state.mood = mood
            if let parsedExpr = BuddyExpression(rawValue: expr) {
                state.expression = parsedExpr
            }
            if name == "tab", let parsedTab = BuddyTab(rawValue: extra) {
                state.currentTab = parsedTab
            }
            if name == "charging" {
                state.isCharging = (extra == 1)
            }

            let item = reactions.handleEvent(name: name, mood: mood, expr: expr, extra: extra)
            prependEvent(item)
        }
    }

    private func prependEvent(_ item: BuddyEventItem) {
        eventLog.insert(item, at: 0)
        if eventLog.count > 60 {
            eventLog.removeLast(eventLog.count - 60)
        }
    }
}

// MARK: - CBCentralManagerDelegate

extension BLEController: CBCentralManagerDelegate {
    func centralManagerDidUpdateState(_ central: CBCentralManager) {
        bluetoothState = central.state
        switch central.state {
        case .poweredOn:
            statusText = isConnected ? "מחובר" : "Bluetooth מוכן"
            if autoReconnect && !isConnected && !demoMode && !isManualDisconnect {
                startScan()
            }
        case .poweredOff:
            statusText = "Bluetooth כבוי"
            cleanupConnection()
        case .unauthorized:
            statusText = "אין הרשאת Bluetooth"
        case .unsupported:
            statusText = "Bluetooth לא נתמך"
        default:
            statusText = "מאתחל Bluetooth..."
        }
    }

    func centralManager(
        _ central: CBCentralManager,
        didDiscover peripheral: CBPeripheral,
        advertisementData: [String: Any],
        rssi RSSI: NSNumber
    ) {
        let name = peripheral.name ?? (advertisementData[CBAdvertisementDataLocalNameKey] as? String) ?? "SmallFrand-HUD"
        let device = DiscoveredDevice(id: peripheral.identifier, name: name, rssi: RSSI.intValue, peripheral: peripheral)

        if let idx = discoveredDevices.firstIndex(where: { $0.id == device.id }) {
            discoveredDevices[idx] = device
        } else {
            discoveredDevices.append(device)
        }

        // Auto-connect immediately to SmallFrand-HUD
        if !isConnected && !isManualDisconnect && name.localizedCaseInsensitiveContains("SmallFrand") {
            connect(to: device)
        }
    }

    func centralManager(_ central: CBCentralManager, didConnect peripheral: CBPeripheral) {
        isConnected = true
        connectedDeviceName = peripheral.name ?? "SmallFrand-HUD"
        UserDefaults.standard.set(peripheral.identifier.uuidString, forKey: lastPeripheralKey)
        statusText = "מחובר אל \(connectedDeviceName)"
        reactions.triggerNotificationHaptic(.success)
        peripheral.discoverServices([Self.serviceUUID])
    }

    func centralManager(_ central: CBCentralManager, didFailToConnect peripheral: CBPeripheral, error: Error?) {
        cleanupConnection()
        statusText = "החיבור נכשל — מנסה שוב..."
        scheduleReconnect()
    }

    func centralManager(_ central: CBCentralManager, didDisconnectPeripheral peripheral: CBPeripheral, error: Error?) {
        let wasActive = isConnected
        cleanupConnection()
        if wasActive && !isManualDisconnect && !demoMode {
            reactions.notifyDisconnectIfNeeded()
        }
        if !isManualDisconnect && autoReconnect && !demoMode {
            statusText = "נותק — מתחבר מחדש..."
            scheduleReconnect()
        }
    }

    private func scheduleReconnect() {
        reconnectWorkItem?.cancel()
        let work = DispatchWorkItem { [weak self] in
            guard let self = self, !self.isConnected, !self.demoMode, !self.isManualDisconnect else { return }
            self.startScan()
        }
        reconnectWorkItem = work
        DispatchQueue.main.asyncAfter(deadline: .now() + 2.5, execute: work)
    }
}

// MARK: - CBPeripheralDelegate

extension BLEController: CBPeripheralDelegate {
    func peripheral(_ peripheral: CBPeripheral, didDiscoverServices error: Error?) {
        guard let services = peripheral.services else { return }
        for service in services where service.uuid == Self.serviceUUID {
            peripheral.discoverCharacteristics([Self.rxUUID, Self.txUUID], for: service)
        }
    }

    func peripheral(_ peripheral: CBPeripheral, didDiscoverCharacteristicsFor service: CBService, error: Error?) {
        guard let chars = service.characteristics else { return }
        for c in chars {
            if c.uuid == Self.rxUUID {
                rxCharacteristic = c
            } else if c.uuid == Self.txUUID {
                txCharacteristic = c
                peripheral.setNotifyValue(true, for: c)
            }
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.35) { [weak self] in
            guard let self = self else { return }
            self.requestStatus()
            let lvl = UIDevice.current.batteryLevel
            if lvl >= 0 {
                self.sendPhoneBatteryOnly(Int(lvl * 100))
            }
        }
    }

    func peripheral(_ peripheral: CBPeripheral, didUpdateValueFor characteristic: CBCharacteristic, error: Error?) {
        guard characteristic.uuid == Self.txUUID, let data = characteristic.value else { return }
        handleIncomingPacket(data)
    }
}
