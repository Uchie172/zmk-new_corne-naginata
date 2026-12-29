import Carbon
import Foundation

enum InputMode: UInt8 {
    case unknown = 0, latin, hiragana, katakana
    var label: String { ["—", "A", "あ", "ア"][Int(rawValue)] }

    static func identify(mode: String, source: String, ascii: Bool) -> InputMode {
        // Prefer the selected mode over the parent input method (Apple,
        // Google Japanese Input and ATOK expose different source IDs).
        for id in [mode, source] {
            let name = id.lowercased()
            if name.contains("katakana") || name.contains("カタカナ") { return .katakana }
            if name.contains("hiragana") || name.contains("ひらがな") { return .hiragana }
            if ["roman", "alphanumeric", "eisu", "英数", "latin"].contains(where: name.contains) {
                return .latin
            }
            if name.hasSuffix(".japanese") { return .hiragana }
        }
        return ascii ? .latin : .unknown
    }

    static func current() -> InputMode {
        precondition(Thread.isMainThread)
        guard let source = TISCopyCurrentKeyboardInputSource()?.takeRetainedValue() else { return .unknown }
        func property(_ key: CFString) -> AnyObject? {
            guard let ptr = TISGetInputSourceProperty(source, key) else { return nil }
            return Unmanaged<AnyObject>.fromOpaque(ptr).takeUnretainedValue()
        }
        return identify(mode: property(kTISPropertyInputModeID) as? String ?? "",
                        source: property(kTISPropertyInputSourceID) as? String ?? "",
                        ascii: property(kTISPropertyInputSourceIsASCIICapable) as? Bool ?? false)
    }

    static var notification: Notification.Name {
        Notification.Name(kTISNotifySelectedKeyboardInputSourceChanged as String)
    }
}
