import Foundation
import SwiftUI
import UIKit
import AudioToolbox
import UserNotifications

final class ReactionEngine: ObservableObject {
    @Published var settings: ReactionSettings {
        didSet { saveSettings() }
    }

    private let settingsKey = "littlebuddy_reaction_settings_v1"

    init() {
        if let data = UserDefaults.standard.data(forKey: settingsKey),
           let decoded = try? JSONDecoder().decode(ReactionSettings.self, from: data) {
            self.settings = decoded
        } else {
            self.settings = ReactionSettings()
        }
    }

    private func saveSettings() {
        if let data = try? JSONEncoder().encode(settings) {
            UserDefaults.standard.set(data, forKey: settingsKey)
        }
    }

    func requestNotificationPermission() {
        UNUserNotificationCenter.current().requestAuthorization(options: [.alert, .sound, .badge]) { _, _ in }
    }

    func handleEvent(name: String, mood: Int, expr: String, extra: Int) -> BuddyEventItem {
        switch name {
        case "pet":
            if settings.reactToPet {
                triggerHaptic(style: .soft)
                playSound(1104)
            }
            return BuddyEventItem(
                timestamp: Date(),
                name: name,
                title: "ליטפת את החבר הקטן!",
                subtitle: "מצב רוח: \(mood)% • \(BuddyExpression(rawValue: expr)?.labelHe ?? expr)",
                icon: "hand.wave.fill",
                color: Color(hex: 0x34D399)
            )

        case "love":
            if settings.reactToPet {
                triggerNotificationHaptic(.success)
                playSound(1025)
                sendLocalNotification(title: "החבר הקטן מאוהב 🥰", body: "מצב הרוח שלו עלה ל-\(mood)%!")
            }
            return BuddyEventItem(
                timestamp: Date(),
                name: name,
                title: "החבר הקטן מאוהב!",
                subtitle: "ליטוף ממושך • מצב רוח \(mood)%",
                icon: "heart.fill",
                color: Color(hex: 0xFB7185)
            )

        case "tap":
            if settings.reactToTap {
                triggerHaptic(style: extra >= 3 ? .heavy : .light)
                playSound(1103)
            }
            let detail = extra >= 3 ? "לחיצה x\(extra) — הוא קצת מתעצבן!" : "נגיעה x\(max(1, extra))"
            return BuddyEventItem(
                timestamp: Date(),
                name: name,
                title: "נגיעה במסך",
                subtitle: "\(detail) • מצב רוח \(mood)%",
                icon: "hand.tap.fill",
                color: Color(hex: 0x38BDF8)
            )

        case "shake":
            if settings.reactToShake {
                triggerNotificationHaptic(.warning)
                DispatchQueue.main.asyncAfter(deadline: .now() + 0.16) { [weak self] in
                    self?.triggerHaptic(style: .heavy)
                }
                playSound(1005)
                let body = extra == 1 ? "הערת אותו בבהלה מהשינה!" : "הוא מסוחרר לגמרי 😵‍💫"
                sendLocalNotification(title: "מישהו ניער את החבר הקטן!", body: body)
            }
            return BuddyEventItem(
                timestamp: Date(),
                name: name,
                title: extra == 1 ? "התעורר בבהלה!" : "נוער ומסוחרר!",
                subtitle: "חיישן תנועה • מצב רוח \(mood)%",
                icon: "iphone.radiowaves.left.and.right",
                color: Color(hex: 0xC084FC)
            )

        case "lay_down":
            if settings.reactToPosture {
                triggerHaptic(style: .light)
            }
            return BuddyEventItem(
                timestamp: Date(),
                name: name,
                title: "הושכב לנוח",
                subtitle: "החבר הקטן שוכב על הצד/הגב",
                icon: "bed.double.fill",
                color: Color(hex: 0x818CF8)
            )

        case "pick_up":
            if settings.reactToPosture {
                triggerHaptic(style: .light)
            }
            return BuddyEventItem(
                timestamp: Date(),
                name: name,
                title: "הורם בחזרה",
                subtitle: "עומד ישר וערני",
                icon: "arrow.up.circle.fill",
                color: Color(hex: 0x4AF6E4)
            )

        case "charging":
            let plugged = (extra == 1)
            if settings.reactToCharging {
                triggerNotificationHaptic(plugged ? .success : .warning)
                playSound(plugged ? 1111 : 1112)
                if plugged {
                    sendLocalNotification(title: "החבר הקטן בטעינה ⚡️", body: "מחובר לחשמל ומטעין סוללה.")
                }
            }
            return BuddyEventItem(
                timestamp: Date(),
                name: name,
                title: plugged ? "חובר לטעינה" : "נותק מטעינה",
                subtitle: plugged ? "מתמלא באנרגיה ⚡️" : "עבר לסוללה",
                icon: plugged ? "bolt.fill" : "battery.75",
                color: plugged ? Color(hex: 0x10B981) : Color(hex: 0xF59E0B)
            )

        case "tab":
            let tabName = BuddyTab(rawValue: extra)?.title ?? "מסך \(extra)"
            return BuddyEventItem(
                timestamp: Date(),
                name: name,
                title: "מעבר מסך במכשיר",
                subtitle: "עבר למסך: \(tabName)",
                icon: "rectangle.on.rectangle",
                color: Color(hex: 0x00F0FF)
            )

        case "low_bat":
            if settings.reactToLowBattery {
                triggerNotificationHaptic(.error)
                playSound(1006)
                sendLocalNotification(title: "סוללה נמוכה בחבר הקטן 🔋", body: "נשארו רק \(extra)% סוללה — כדאי לחבר לטעינה!")
            }
            return BuddyEventItem(
                timestamp: Date(),
                name: name,
                title: "סוללה נמוכה (\(extra)%)",
                subtitle: "מומלץ לחבר לטעינה בקרוב",
                icon: "battery.25",
                color: Color(hex: 0xEF4444)
            )

        case "pomo_done":
            triggerNotificationHaptic(.success)
            playSound(1025)
            sendLocalNotification(title: "כל הכבוד! 🍅🎉", body: "סשן הריכוז עם החבר הקטן הסתיים!")
            return BuddyEventItem(
                timestamp: Date(),
                name: name,
                title: "טיימר ריכוז הסתיים!",
                subtitle: "זמן להפסקה קצרה 🎉",
                icon: "checkmark.seal.fill",
                color: Color(hex: 0xFACC15)
            )

        case "shutdown":
            triggerNotificationHaptic(.warning)
            return BuddyEventItem(
                timestamp: Date(),
                name: name,
                title: "לילה טוב — נכבה",
                subtitle: "החבר הקטן נכנס לכיבוי מסודר",
                icon: "power",
                color: Color(hex: 0xF43F5E)
            )

        default:
            return BuddyEventItem(
                timestamp: Date(),
                name: name,
                title: "אירוע: \(name)",
                subtitle: "מצב רוח \(mood)%",
                icon: "sparkles",
                color: Color(hex: 0x00F0FF)
            )
        }
    }

    func notifyDisconnectIfNeeded() {
        guard settings.dontForgetMeEnabled else { return }
        triggerNotificationHaptic(.warning)
        playSound(1006)
        sendLocalNotification(
            title: "אל תשכח את החבר הקטן! 😟",
            body: "החיבור ל-SmallFrand-HUD התנתק — ודא שהוא איתך."
        )
    }

    func triggerHaptic(style: UIImpactFeedbackGenerator.FeedbackStyle) {
        guard settings.hapticsEnabled else { return }
        DispatchQueue.main.async {
            let gen = UIImpactFeedbackGenerator(style: style)
            gen.prepare()
            gen.impactOccurred()
        }
    }

    func triggerNotificationHaptic(_ type: UINotificationFeedbackGenerator.FeedbackType) {
        guard settings.hapticsEnabled else { return }
        DispatchQueue.main.async {
            let gen = UINotificationFeedbackGenerator()
            gen.prepare()
            gen.notificationOccurred(type)
        }
    }

    private func playSound(_ soundID: SystemSoundID) {
        guard settings.soundsEnabled else { return }
        AudioServicesPlaySystemSound(soundID)
    }

    private func sendLocalNotification(title: String, body: String) {
        guard settings.notificationsEnabled else { return }
        let content = UNMutableNotificationContent()
        content.title = title
        content.body = body
        content.sound = .default

        let request = UNNotificationRequest(
            identifier: UUID().uuidString,
            content: content,
            trigger: nil
        )
        UNUserNotificationCenter.current().add(request)
    }
}
