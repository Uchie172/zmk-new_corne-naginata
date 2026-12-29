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
            "com.tinyspeck.slackmacgap":"Slack", "com.spotify.client":"Spotify"
        ]
        if let id, let alias = aliases[id] { return alias }
        for candidate in [name, id?.split(separator: ".").last.map(String.init)] {
            if let candidate, !candidate.isEmpty,
               candidate.utf8.allSatisfy({ (32...126).contains($0) }) {
                return String(candidate.prefix(8))
            }
        }
        return ""
    }
    static func current() -> HostStatus {
        let app = NSWorkspace.shared.frontmostApplication
        return HostStatus(ime: InputMode.current().rawValue, audio: AudioMonitor.level(),
                          app: shortName(app?.localizedName, app?.bundleIdentifier),
                          hostname: (SCDynamicStoreCopyLocalHostName(nil) as String?) ?? "")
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
