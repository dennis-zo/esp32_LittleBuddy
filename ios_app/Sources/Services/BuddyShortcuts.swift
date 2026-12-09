import Foundation
import AppIntents

@available(iOS 16.0, *)
enum BuddyActionOption: String, AppEnum {
    case pet
    case love
    case boop
    case dance
    case wake
    case sleep

    static var typeDisplayRepresentation = TypeDisplayRepresentation(name: "פעולה לחבר הקטן")

    static var caseDisplayRepresentations: [BuddyActionOption: DisplayRepresentation] = [
        .pet:   "ליטוף",
        .love:  "אהבה",
        .boop:  "בופ",
        .dance: "ריקוד",
        .wake:  "הערה",
        .sleep: "שינה"
    ]
}

@available(iOS 16.0, *)
struct TriggerBuddyActionIntent: AppIntent {
    static var title: LocalizedStringResource = "הפעל פעולה בחבר הקטן"
    static var description = IntentDescription("שולח פעולה לחבר הקטן דרך Bluetooth (מתאים לאוטומציות בקיצורי דרך).")
    static var openAppWhenRun: Bool = false

    @Parameter(title: "פעולה")
    var action: BuddyActionOption

    @MainActor
    func perform() async throws -> some IntentResult {
        BLEController.shared?.sendAction(action.rawValue)
        return .result()
    }
}

@available(iOS 16.0, *)
struct SendBuddyMessageIntent: AppIntent {
    static var title: LocalizedStringResource = "שלח הודעה למסך החבר הקטן"
    static var description = IntentDescription("מציג הודעת התראה על המסך של החבר הקטן.")
    static var openAppWhenRun: Bool = false

    @Parameter(title: "כותרת", default: "iPhone")
    var titleText: String

    @Parameter(title: "הודעה")
    var bodyText: String

    @MainActor
    func perform() async throws -> some IntentResult {
        BLEController.shared?.sendMessage(title: titleText, body: bodyText)
        return .result()
    }
}

@available(iOS 17.0, *)
struct BuddyShortcutsProvider: AppShortcutsProvider {
    static var appShortcuts: [AppShortcut] {
        AppShortcut(
            intent: TriggerBuddyActionIntent(),
            phrases: [
                "הפעל פעולה ב-\(.applicationName)",
                "תרקוד ב-\(.applicationName)"
            ],
            shortTitle: "פעולה לחבר הקטן",
            systemImageName: "sparkles"
        )
        AppShortcut(
            intent: SendBuddyMessageIntent(),
            phrases: [
                "שלח הודעה ל-\(.applicationName)"
            ],
            shortTitle: "שלח הודעה לחבר הקטן",
            systemImageName: "bubble.left.fill"
        )
    }
}
