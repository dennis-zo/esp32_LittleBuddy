import SwiftUI

enum BuddyExpression: String, CaseIterable, Identifiable {
    case normal
    case happy
    case tickled
    case love
    case curious
    case surprised
    case grumpy
    case sad
    case bored
    case sleepy
    case sleeping
    case dizzy
    case waking
    case dancing
    case focused
    case driving
    case water

    var id: String { rawValue }

    var labelHe: String {
        switch self {
        case .normal:    return "רגיל"
        case .happy:     return "שמח"
        case .tickled:   return "מדוגדג"
        case .love:      return "מאוהב"
        case .curious:   return "סקרן"
        case .surprised: return "מופתע"
        case .grumpy:    return "עצבני"
        case .sad:       return "עצוב"
        case .bored:     return "משועמם"
        case .sleepy:    return "עייף"
        case .sleeping:  return "ישן"
        case .dizzy:     return "מסוחרר"
        case .waking:    return "מתעורר"
        case .dancing:   return "רוקד"
        case .focused:   return "מרוכז"
        case .driving:   return "נהיגה"
        case .water:     return "מים"
        }
    }

    var emoji: String {
        switch self {
        case .normal:    return "🙂"
        case .happy:     return "😄"
        case .tickled:   return "😆"
        case .love:      return "🥰"
        case .curious:   return "🧐"
        case .surprised: return "😮"
        case .grumpy:    return "😠"
        case .sad:       return "🥺"
        case .bored:     return "😑"
        case .sleepy:    return "🥱"
        case .sleeping:  return "😴"
        case .dizzy:     return "😵‍💫"
        case .waking:    return "🌤️"
        case .dancing:   return "🕺"
        case .focused:   return "🤓"
        case .driving:   return "😎"
        case .water:     return "💧"
        }
    }

    var accentColor: Color {
        switch self {
        case .happy, .tickled: return Color(hex: 0x34D399)
        case .love:            return Color(hex: 0xFB7185)
        case .curious, .waking:return Color(hex: 0x38BDF8)
        case .surprised:       return Color(hex: 0xFACC15)
        case .grumpy:          return Color(hex: 0xF97316)
        case .sad, .bored:     return Color(hex: 0x94A3B8)
        case .sleepy, .sleeping:return Color(hex: 0x818CF8)
        case .dizzy:           return Color(hex: 0xC084FC)
        case .dancing:         return Color(hex: 0xA855F7)
        case .focused:         return Color(hex: 0xFACC15)
        case .driving:         return Color(hex: 0xF59E0B)
        case .water:           return Color(hex: 0x38BDF8)
        case .normal:          return Color(hex: 0x4AF6E4)
        }
    }
}

enum BuddyTab: Int, CaseIterable, Identifiable {
    case radar = 0
    case watch = 1
    case pet = 2

    var id: Int { rawValue }

    var title: String {
        switch self {
        case .radar: return "מכ״ם"
        case .watch: return "שעון"
        case .pet:   return "חבר קטן"
        }
    }

    var icon: String {
        switch self {
        case .radar: return "airplane.circle.fill"
        case .watch: return "clock.fill"
        case .pet:   return "face.smiling.inverse"
        }
    }
}

struct BuddyState {
    var battery: Int = 100
    var isCharging: Bool = false
    var mood: Int = 65
    var expression: BuddyExpression = .normal
    var currentTab: BuddyTab = .watch
    var brightness: Int = 100
    var wifiConnected: Bool = false
    var wifiSSID: String = ""
    var ancsReady: Bool = false
    var amsReady: Bool = false
    var musicPlaying: Bool = false
    var reactToMusic: Bool = true
    var reactToNotif: Bool = true
    var reactToCall: Bool = true
    var reactToHealth: Bool = true
    var pomoRemainingSec: Int = 0
    var driveActive: Bool = false
}

struct BuddyEventItem: Identifiable {
    let id = UUID()
    let timestamp: Date
    let name: String
    let title: String
    let subtitle: String
    let icon: String
    let color: Color
}

struct ReactionSettings: Codable {
    var hapticsEnabled: Bool = true
    var soundsEnabled: Bool = true
    var notificationsEnabled: Bool = true

    var reactToPet: Bool = true
    var reactToTap: Bool = true
    var reactToShake: Bool = true
    var reactToPosture: Bool = true
    var reactToCharging: Bool = true
    var reactToLowBattery: Bool = true
    var dontForgetMeEnabled: Bool = true
}

extension Color {
    init(hex: UInt32, alpha: Double = 1.0) {
        let r = Double((hex >> 16) & 0xFF) / 255.0
        let g = Double((hex >> 8) & 0xFF) / 255.0
        let b = Double(hex & 0xFF) / 255.0
        self.init(.sRGB, red: r, green: g, blue: b, opacity: alpha)
    }

    static let hudBackground = Color(hex: 0x050811)
    static let hudCard = Color(hex: 0x0B1220)
    static let hudCardBorder = Color(hex: 0x1E293B)
    static let hudCyan = Color(hex: 0x00F0FF)
    static let hudMint = Color(hex: 0x4AF6E4)
    static let hudAmber = Color(hex: 0xFFB800)
}
