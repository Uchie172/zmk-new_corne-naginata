import Foundation
Playing.update(["Player State":"Playing","Name":"TestSong", "Artist":"Björk"])
precondition(Playing.current?.title == "TestSong")
precondition(SmartApp.identify("com.apple.Safari") == .safari)
precondition(SmartApp.identify("unknown") == .other)
let sample = HostStatus(ime: 2, audio: 65, app: CommandLine.arguments.count>2 ? "Visual Studio Code" : "VS Code", hostname: "Demo-MacBook-1",
                        profile: .code, playing: Playing.current)
let jp = Playing.bitmap("日本語の長い曲名をテスト", bold:true)
precondition(jp.count > 128 && jp.contains { $0 != 0 })
precondition(Playing.bitmap(String(repeating:"長",count:300),bold:false).count == 2048)
Playing.update(["Player State":"Paused"])
precondition(Playing.current == nil)
precondition(HostStatus.shortName("Google Chrome","com.google.Chrome") == "Chrome")
precondition(HostStatus.shortName("メモ","com.apple.Notes") == "Notes")
precondition(HostStatus.shortName("エディタ","example.Editor") == "Editor")
precondition(HostStatus.shortName("123456789",nil) == "123456789")
precondition(HostStatus(ime: 0,audio: 101,app: "").audioLabel == "MUTE")
precondition(HostStatus(ime: 0,audio: 102,app: "").audioLabel == "—")
precondition(sample.bytes.count == 10)
precondition(sample.hostBytes == Bytes("Demo-MacBook-1".utf8) + [0,0])
precondition(HostStatus(ime: 2, audio: 0, app: "", hostname: "123456789012345678").hostBytes.count == 16)

do {
    _ = try synchronize(CommandLine.arguments[1], host: sample)
    print("ACK")
} catch let e as SyncError {
    print(e.rawValue)
}

// Replay split indications, including escapes across boundaries and index zero.
func testFragments() throws {
    for index in [0, 171, 172, 173] {
        let target = [UInt8(8)] + varint(index)
        let entry = field(1, target + field(2, Bytes("sadie_smart".utf8)))
        func response(_ id: Int, _ method: Int, _ data: Bytes) -> Bytes {
            let payload = field(1, [8] + varint(id) + field(100, field(method, data)))
            var out: Bytes = [171]
            for b in payload {
                if (171...173).contains(b) { out.append(172) }
                out.append(b)
            }
            return out + [173]
        }
        for n in 1...20 {
            var exchange = ClockExchange(id: 5, host: sample)
            var packets = [Bytes]()
            for frame in [response(4,1,entry), response(5,1,entry), response(6,2,target)] {
                for i in stride(from: 0, to: frame.count, by: n) {
                    if let next = try exchange.receive(Array(frame[i..<min(i+n,frame.count)])) {
                        packets.append(next)
                    }
                }
            }
            precondition(packets.count == 1 && exchange.confirmed != nil)
            if index == 0 { precondition(packets[0].count <= 46) }
        }
    }
    print("80 fragment cases OK")
}
try testFragments()

precondition(InputMode.identify(mode: "com.apple.inputmethod.Japanese", source: "", ascii: false) == .hiragana)
precondition(InputMode.identify(mode: "com.apple.inputmethod.Roman", source: "", ascii: false) == .latin)
precondition(InputMode.identify(mode: "", source: "com.apple.keylayout.ABC", ascii: true) == .latin)
precondition(InputMode.identify(mode: "", source: "com.google.inputmethod.Japanese.Hiragana", ascii: false) == .hiragana)
precondition(InputMode.identify(mode: "Katakana", source: "", ascii: false) == .katakana)
precondition(InputMode.identify(mode: "", source: "", ascii: false) == .unknown)
