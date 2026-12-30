import SystemConfiguration
import AudioToolbox
import AppKit
import CoreAudio

struct HostStatus: Equatable {
    static let muted: UInt8 = 101
    static let unavailable: UInt8 = 102
    let ime: UInt8
    let audio: UInt8
    let app: String
    var hostname: String = ""

    var profile: SmartApp = .other
    var playing: Playing?
    var smartBytes: Bytes {
        guard let track = playing else { return [profile.rawValue] + Bytes(repeating: 0, count: 15) }
        let name = Playing.line(track.title, 8)
        return [profile.rawValue] + (name[0] == 0 ? Playing.line("Music", 8) : name)
            + Playing.line(track.artist, 7)
    }

    var hostBytes: Bytes {
        let value = Bytes(hostname.utf8.prefix(16)).map { (32...126).contains($0) ? $0 : 45 }
        return value + Bytes(repeating: 0, count: 16-value.count)
    }

    var audioLabel: String {
        audio == Self.muted ? "MUTE" : audio == Self.unavailable ? "—" : "\(audio)%"
    }
    var bytes: Bytes {
        let text = Bytes(app.utf8.prefix(8))
        return [ime, audio] + text + Bytes(repeating: 0, count: 8-text.count)
    }
    static func shortName(_ name: String?, _ id: String?) -> String {
        let aliases = [
            "com.apple.finder":"Finder", "com.apple.Safari":"Safari",
            "com.apple.Music":"Music", "com.apple.mail":"Mail", "com.apple.Preview":"Preview",
            "com.apple.MobileSMS":"Messages", "com.apple.iCal":"Calendar",
            "com.apple.Notes":"Notes", "com.apple.Terminal":"Terminal",
            "com.apple.systempreferences":"Settings", "com.apple.TextEdit":"TextEdit",
            "com.apple.Photos":"Photos", "com.apple.reminders":"Remind",
            "com.google.Chrome":"Chrome", "com.microsoft.VSCode":"VS Code",
            "com.microsoft.Excel":"Excel", "com.microsoft.Word":"Word",
            "com.microsoft.Powerpoint":"PPT", "com.adobe.Photoshop":"Ps",
            "com.adobe.illustrator":"Ai", "com.openai.codex":"Codex",
            "com.tinyspeck.slackmacgap":"Slack"
        ]
        if let id, let alias = aliases[id] { return alias }
        for candidate in [name, id?.split(separator: ".").last.map(String.init)] {
            if let candidate, !candidate.isEmpty,
               candidate.utf8.allSatisfy({ (32...126).contains($0) }) {
                return String(candidate.prefix(64))
            }
        }
        return ""
    }
    static func current() -> HostStatus {
        let app = NSWorkspace.shared.frontmostApplication
        return HostStatus(ime: InputMode.current().rawValue, audio: AudioMonitor.level(),
                          app: shortName(app?.localizedName, app?.bundleIdentifier),
                          hostname: (SCDynamicStoreCopyLocalHostName(nil) as String?) ?? "",
                          profile: SmartApp.identify(app?.bundleIdentifier), playing: Playing.current)
    }
}

final class AudioMonitor {
    private static let system = AudioObjectID(kAudioObjectSystemObject)
    private static let output = AudioObjectPropertyAddress(
        mSelector: kAudioHardwarePropertyDefaultOutputDevice,
        mScope: kAudioObjectPropertyScopeGlobal, mElement: kAudioObjectPropertyElementMain)
    private static let properties = [kAudioDevicePropertyMute,
        kAudioHardwareServiceDeviceProperty_VirtualMainVolume, kAudioDevicePropertyVolumeScalar]
        .flatMap { selector in
            [UInt32(0),1,2].map { AudioObjectPropertyAddress(mSelector: selector,
                mScope: kAudioDevicePropertyScopeOutput, mElement: $0) }
        }

    // All queried properties are 32-bit values (AudioDeviceID, UInt32 or Float32).
    private static func read(_ object: AudioObjectID, _ key: AudioObjectPropertyAddress) -> UInt32? {
        var address = key, value: UInt32 = 0, size: UInt32 = 4
        guard object != kAudioObjectUnknown, AudioObjectHasProperty(object, &address),
              AudioObjectGetPropertyData(object, &address, 0, nil, &size, &value) == noErr,
              size == 4 else { return nil }
        return value
    }
    private static var device: AudioDeviceID { read(system, output) ?? 0 }
    static func level() -> UInt8 { level(for: device) }
    static func level(for id: AudioDeviceID) -> UInt8 {
        if let mute = read(id, properties[0]) {
            if mute != 0 { return HostStatus.muted }
        } else {
            let channels = properties[1...2].compactMap { read(id, $0) }
            if !channels.isEmpty && channels.allSatisfy({ $0 != 0 }) { return HostStatus.muted }
        }
        for i in [3,6,7] {
            let keys = properties[i...(i == 7 ? 8 : i)]
            let values = keys.compactMap { read(id,$0).map(Float.init(bitPattern:)) }
                             .filter { $0.isFinite && (0...1).contains($0) }
            if let value = values.max() { return UInt8((100*value).rounded()) }
        }
        return HostStatus.unavailable
    }

    private var watched: AudioDeviceID = 0
    var changed: (() -> Void)?
    private lazy var listener: AudioObjectPropertyListenerBlock = { [weak self] _, _ in
        self?.attach()
        self?.changed?()
    }
    func start() {
        var key = Self.output
        AudioObjectAddPropertyListenerBlock(Self.system, &key, .main, listener)
        attach()
    }
    private func attach() {
        let next = Self.device
        guard watched != next else { return }
        for var address in Self.properties {
            if watched != 0 { AudioObjectRemovePropertyListenerBlock(watched, &address, .main, listener) }
            if next != 0 && AudioObjectHasProperty(next, &address) {
                AudioObjectAddPropertyListenerBlock(next, &address, .main, listener)
            }
        }
        watched = next
    }
}

// IDs shared with cycle/smart.h. Only bundle identifiers select shortcuts.
enum SmartApp: UInt8 {
    case other = 0, finder, safari, music, photoshop, code, preview, chrome, excel = 9, powerpoint, codex
    static func identify(_ id: String?) -> Self {
        switch id {
        case "com.apple.finder": return .finder
        case "com.apple.Safari": return .safari
        case "com.apple.Music": return .music
        case "com.adobe.Photoshop": return .photoshop
        case "com.microsoft.VSCode": return .code
        case "com.apple.Preview": return .preview
        case "com.google.Chrome": return .chrome
        case "com.microsoft.Excel": return .excel
        case "com.microsoft.Powerpoint": return .powerpoint
        case "com.openai.codex": return .codex
        default: return .other
        }
    }
}

struct Playing: Equatable {
    static var current: Playing?
    let title: String
    let artist: String

    static func update(_ info: [AnyHashable: Any]) {
        guard let state = info["Player State"] as? String else { return }
        guard state == "Playing" else {
            current = nil
            return
        }
        guard let title = info["Name"] as? String, !title.isEmpty else { return }
        current = Playing(title: title, artist: info["Artist"] as? String ?? "")
    }

    static func line(_ value: String, _ width: Int) -> Bytes {
        let latin = value.applyingTransform(.toLatin, reverse: false) ?? value
        let ascii = latin.folding(options: .diacriticInsensitive, locale: nil)
            .utf8.filter { (32...126).contains($0) }
        let text = Bytes(ascii.prefix(width))
        return text + Bytes(repeating: 0, count: width-text.count)
    }
}

import CoreText

extension Playing {
    // A session-local cache key. Zero is reserved for pause/stop.
    var token: Bytes {
        let id = UInt32(truncatingIfNeeded: [title, artist].hashValue) | 1
        return (0..<4).map { UInt8(truncatingIfNeeded: id >> ($0*8)) }
    }

    // CoreText supplies Japanese fallback glyphs. Each column is 16 bits, top first.
    static func bitmap(_ text: String, bold: Bool) -> Bytes {
        let font = CTFontCreateWithName((bold ? "Helvetica-Bold" : "Helvetica") as CFString,
                                        bold ? 14 : 13, nil)
        let attrs: [NSAttributedString.Key: Any] = [
            .font: font, .foregroundColor: CGColor(gray: 1, alpha: 1)
        ]
        let line = CTLineCreateWithAttributedString(NSAttributedString(string: String(text.prefix(256)), attributes: attrs))
        let width = min(1024, max(1, Int(ceil(CTLineGetTypographicBounds(line, nil,nil,nil))) + 2))
        guard let ctx = CGContext(data: nil, width: width, height: 16, bitsPerComponent: 8,
                                  bytesPerRow: width, space: CGColorSpaceCreateDeviceGray(),
                                  bitmapInfo: CGImageAlphaInfo.none.rawValue),
              let data = ctx.data?.assumingMemoryBound(to: UInt8.self) else { return [0,0] }
        ctx.textPosition = CGPoint(x: 1, y: 3)
        CTLineDraw(line, ctx)
        var bytes = Bytes(repeating: 0, count: width*2)
        for x in 0..<width {
            for y in 0..<16 where data[y*width+x] >= 95 {
                bytes[x*2+y/8] |= 1 << (y%8)
            }
        }
        return bytes
    }
    var image: Bytes {
        let a = Self.bitmap(title, bold: true), b = Self.bitmap(artist, bold: false)
        return [UInt8(a.count/2%256), UInt8(a.count/512), UInt8(b.count/2%256), UInt8(b.count/512)] + a + b
    }
}
