import Foundation
import Darwin
import IOKit

enum SyncError: String, Error {
    case permission = "システム設定でBluetoothの使用を許可してください"
    case disconnected = "Eyelash Corne の接続待ち"
    case multiple = "接続するEyelash Corneを1台にしてください"
    case busy = "USBを開けません。ZMK Studioを閉じてください"
    case timeout = "応答なし。出力先と接続を確認してください"
    case firmware = "時計対応の左側FWが必要です"
    case invalid = "Studioの応答を確認できません"
    case rejected = "同期失敗。左側FWとStudioのロックを確認してください"
}

// Only inspect serial devices whose USB parent matches this keyboard.
func keyboardPorts() -> [String] {
    var iterator: io_iterator_t = 0
    guard let match = IOServiceMatching("IOSerialBSDClient"),
          IOServiceGetMatchingServices(kIOMainPortDefault, match, &iterator) == KERN_SUCCESS else { return [] }
    defer { IOObjectRelease(iterator) }
    var paths = [String]()
    while true {
        let service = IOIteratorNext(iterator)
        if service == 0 { break }
        defer { IOObjectRelease(service) }
        func property(_ name: String) -> String? {
            IORegistryEntrySearchCFProperty(service, "IOService", name as CFString,
                kCFAllocatorDefault, IOOptionBits(kIORegistryIterateRecursively | kIORegistryIterateParents)) as? String
        }
        if property("USB Product Name") == "Eyelash Corne",
           let path = property("IOCalloutDevice"), path.hasPrefix("/dev/cu.usbmodem") {
            paths.append(path)
        }
    }
    return paths.sorted()
}

typealias Bytes = [UInt8]

// Limited protobuf codec for the length-delimited and uint32 fields in
// zmk.studio and zmk.custom. Index zero is omitted by proto3.
func varint(_ n: Int) -> Bytes {
    n < 128 ? [UInt8(n)] : [UInt8(n & 127) | 128] + varint(n >> 7)
}
func field(_ tag: Int, _ data: Bytes) -> Bytes {
    varint(tag * 8 + 2) + varint(data.count) + data
}
struct Message {
    var numbers = [Int:Int]()
    var blobs = [Int:[Bytes]]()
    func first(_ tag: Int) -> Bytes? { blobs[tag]?.first }
    init(_ bytes: Bytes) throws {
        var i = 0
        func number() throws -> Int {
            var value = 0
            for shift in stride(from: 0, through: 28, by: 7) {
                guard i < bytes.count else { throw SyncError.invalid }
                let b = bytes[i]
                i += 1
                value |= Int(b & 127) << shift
                if b < 128 { return value }
            }
            throw SyncError.invalid
        }
        while i < bytes.count {
            let key = try number()
            guard key >= 8 else { throw SyncError.invalid }
            switch key & 7 {
            case 0: numbers[key >> 3] = try number()
            case 2:
                let size = try number()
                guard size <= bytes.count - i else { throw SyncError.invalid }
                blobs[key >> 3, default: []].append(Array(bytes[i..<(i+size)]))
                i += size
            default: throw SyncError.invalid
            }
        }
    }
}

func requestFrame(id: Int, method: Int, body: Bytes) -> Bytes {
    let data = [UInt8(8)] + varint(id) + field(100, field(method, body))
    var frame: Bytes = [0xab]
    for byte in data {
        if (0xab...0xad).contains(byte) { frame.append(0xac) }
        frame.append(byte)
    }
    frame.append(0xad)
    return frame
}

// Studio can fragment a single frame across several USB reads or BLE indications.
struct ClockExchange {
    let id: Int
    let host: HostStatus
    private var buffer = Bytes(), reading = false, escaped = false
    private var index: Int?
    var overlay: ((Bytes) -> Void)?
    private var overlayIndex: Int?
    private(set) var listening = false
    private var subscribing = false
    private var sequence = 0
    private var image = Bytes()
    private var offset = 0
    private var music = false
    private var sent: Date?
    private(set) var confirmed: Date?
    init(id: Int = Int.random(in: 1...126), host: HostStatus) { self.id = id; self.host = host }
    var first: Bytes { requestFrame(id: id, method: 1, body: []) }

    mutating func receive(_ bytes: Bytes) throws -> Bytes? {
        for byte in bytes {
            if escaped { buffer.append(byte); escaped = false }
            else if byte == 0xab { buffer.removeAll(); reading = true }
            else if !reading { continue }
            else if byte == 0xac { escaped = true }
            else if byte == 0xad {
                reading = false
                let envelope = try Message(buffer)
                if let index = overlayIndex, let notice = envelope.first(2),
                   let custom = try Message(notice).first(100),
                   let raw = try Message(custom).first(1) {
                    let msg = try Message(raw)
                    if (msg.numbers[1] ?? 0) == index, let data = msg.first(2) { overlay?(data) }
                    continue
                }
                guard confirmed == nil, let response = envelope.first(1) else { continue }
                let reply = try Message(response)
                guard reply.numbers[1] == id + sequence else { continue }
                guard let custom = reply.first(100) else {
                    throw index == nil ? SyncError.firmware : SyncError.rejected
                }
                let body = try Message(custom)
                if subscribing {
                    guard let ack = body.first(2) else { throw SyncError.rejected }
                    let msg = try Message(ack)
                    guard (msg.numbers[1] ?? 0) == overlayIndex, let data = msg.first(2)
                        else { throw SyncError.invalid }
                    listening = true
                    confirmed = sent
                    overlay?(data)
                    continue
                }
                if let index {
                    guard let ack = body.first(2), try (Message(ack).numbers[1] ?? 0) == index
                        else { throw SyncError.rejected }
                    if music && sequence == 1 && (try? Message(ack).first(2)) == [1],
                       let track = host.playing { image = track.image }
                    if offset < image.count {
                        let end = min(offset+124, image.count)
                        let chunk: Bytes = [8, UInt8(offset%256), UInt8(offset/256)] + image[offset..<end]
                        offset = end
                        sequence += 1
                        let target: Bytes = index == 0 ? [] : [8] + varint(index)
                        return requestFrame(id: id+sequence, method: 2, body: target + field(2, chunk))
                    }
                    if let idx = overlayIndex {
                        subscribing = true
                        sequence += 1
                        let target: Bytes = idx == 0 ? [] : [8] + varint(idx)
                        return requestFrame(id: id+sequence, method: 2, body: target + field(2,[1]))
                    }
                    confirmed = sent
                    return nil
                }
                guard let list = body.first(1) else { throw SyncError.firmware }
                let entries = try Message(list).blobs[1] ?? []
                if overlay != nil {
                    for entry in entries {
                        let sub = try Message(entry)
                        if sub.first(2) == Bytes("sadie_overlay".utf8) {
                            overlayIndex = sub.numbers[1] ?? 0
                        }
                    }
                }
                for entry in entries {
                    let info = try Message(entry)
                    let legacy = info.first(2) == Bytes("sadie_clock".utf8)
                    let panel = info.first(2) == Bytes("sadie_panel".utf8)
                    let smart = info.first(2) == Bytes("sadie_smart".utf8)
                    let view = info.first(2) == Bytes("sadie_view".utf8)
                    music = view || info.first(2) == Bytes("sadie_music".utf8)
                    guard music || smart || legacy || panel || info.first(2) == Bytes("sadie_host".utf8) else { continue }
                    let idx = info.numbers[1] ?? 0
                    guard idx < 256 else { throw SyncError.invalid }
                    index = idx
                    let date = Date()
                    sent = date
                    var calendar = Calendar(identifier: .gregorian)
                    calendar.timeZone = .autoupdatingCurrent
                    let c = calendar.dateComponents([.year,.month,.day,.hour,.minute,.second], from: date)
                    guard let year = c.year, (2000...2255).contains(year) else { throw SyncError.invalid }
                    var packet: Bytes = [4, UInt8(c.hour!), UInt8(c.minute!), UInt8(c.second!),
                                         UInt8(year-2000), UInt8(c.month!), UInt8(c.day!)] + host.bytes
                    // Keep installed v0.3 firmware usable while both halves are updated.
                    if legacy { packet = [3] + packet[1...7] }
                    sequence = 1
                    if music {
                        packet[0] = 7
                        packet.append(host.profile.rawValue)
                        packet += host.playing?.token ?? [0,0,0,0]
                        if view { packet += host.app.utf8.prefix(64).dropFirst(8) }
                    }
                    if smart { packet[0] = 6; packet += host.smartBytes }
                    if panel {
                        packet[0] = 5
                        packet += host.hostBytes
                    }
                    // Omit protobuf's default index to minimize BLE writes.
                    let target: Bytes = idx == 0 ? [] : [8] + varint(idx)
                    return requestFrame(id: id+1, method: 2, body: target + field(2, packet))
                }
                throw SyncError.firmware
            } else { buffer.append(byte) }
            if buffer.count > 4096 { throw SyncError.invalid }
        }
        return nil
    }
}

// A worker owns the serial descriptor until the next clock sync or OFF.
final class USBWatch {
    let stop = DispatchSemaphore(value: 0)
    var update: ((Bytes) -> Void)?
    var ready: ((Date) -> Void)?
    var lost: (() -> Void)?
}
func synchronize(_ path: String, host: HostStatus, watch: USBWatch? = nil) throws -> Date {
    let fd = Darwin.open(path, O_RDWR | O_NOCTTY | O_NONBLOCK)
    guard fd >= 0 else { throw SyncError.busy }
    defer { Darwin.close(fd) }
    guard Darwin.ioctl(fd, TIOCEXCL) == 0 else { throw SyncError.busy }
    defer { _ = Darwin.ioctl(fd, TIOCNXCL) }
    var original = termios()
    guard tcgetattr(fd, &original) == 0 else { throw SyncError.busy }
    var raw = original
    cfmakeraw(&raw)
    cfsetspeed(&raw, speed_t(B115200))
    guard tcsetattr(fd, TCSANOW, &raw) == 0 else { throw SyncError.busy }
    defer { tcsetattr(fd, TCSANOW, &original) }
    func send(_ frame: Bytes) throws {
        guard frame.withUnsafeBytes({ Darwin.write(fd, $0.baseAddress, $0.count) }) == frame.count
            else { throw SyncError.busy }
    }
    var rpc = ClockExchange(host: host)
    rpc.overlay = watch?.update
    try send(rpc.first)
    var deadline = ProcessInfo.processInfo.systemUptime + 2
    var chunk = Bytes(repeating: 0, count: 256)
    while ProcessInfo.processInfo.systemUptime < deadline {
        var event = pollfd(fd: fd, events: Int16(POLLIN), revents: 0)
        if poll(&event, 1, 100) <= 0 { continue }
        let count = Darwin.read(fd, &chunk, chunk.count)
        guard count > 0 else { throw SyncError.timeout }
        if let frame = try rpc.receive(Array(chunk.prefix(count))) {
            try send(frame)
            deadline = ProcessInfo.processInfo.systemUptime + 2
        }
        if let date = rpc.confirmed {
            if rpc.listening, let watch {
                watch.ready?(date)
                while watch.stop.wait(timeout: .now()) == .timedOut {
                    event.revents = 0
                    let n = poll(&event,1,150)
                    if n == 0 { continue }
                    if n < 0 { watch.lost?(); break }
                    let size = Darwin.read(fd,&chunk,chunk.count)
                    if size <= 0 { watch.lost?(); break }
                    _ = try? rpc.receive(Array(chunk.prefix(size)))
                }
            }
            return date
        }
    }
    throw SyncError.timeout
}
