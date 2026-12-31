import AppKit

final class Companion: NSObject, NSApplicationDelegate {
    let item = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
    let status = NSMenuItem(title: "接続を確認中…", action: nil, keyEquivalent: "")
    let last = NSMenuItem(title: "未同期", action: nil, keyEquivalent: "")
    let manual = NSMenuItem(title: "今すぐ同期", action: #selector(force), keyEquivalent: "s")
    let bluetooth = BluetoothClock()
    let overlay = Overlay()
    private let usbQueue = DispatchQueue(label:"Sadie.USB")
    private var monitor: USBWatch?
    private func received(_ data:Bytes) {
        overlay.update(data,app:host?.app ?? "",smart:host?.profile.rawValue ?? 0)
    }
    private func closeMonitor() {
        monitor?.stop.signal()
        monitor=nil
        bluetooth.releaseWatch()
    }
    private func configureOverlay() {
        if overlay.enabled {
            bluetooth.overlay = { [weak self] data in self?.received(data) }
        } else {
            bluetooth.overlay=nil
            closeMonitor()
        }
    }
    let ime = NSMenuItem(title: "", action: nil, keyEquivalent: "")
    let audio = AudioMonitor()
    let appName = NSMenuItem(title: "", action: nil, keyEquivalent: "")
    let song = NSMenuItem(title: "", action: nil, keyEquivalent: "")
    var host: HostStatus?
    var pending = false
    var debounce: Timer?
    var busy = false
    var lastTransport = ""
    var path: String?
    var next = Date.distantPast
    var timer: Timer?

    func applicationDidFinishLaunching(_ notification: Notification) {
        let menu = NSMenu()
        menu.addItem(withTitle: "Sadie Companion  0.9.3", action: nil, keyEquivalent: "")
        menu.addItem(status)
        menu.addItem(last)
        menu.addItem(ime)
        menu.addItem(appName)
        menu.addItem(song)
        DistributedNotificationCenter.default().addObserver(self, selector: #selector(playback(_:)),
            name: Notification.Name("com.apple.Music.playerInfo"), object: nil)
        menu.addItem(.separator())
        let guide=menu.addItem(withTitle:"オーバーレイ",action:nil,keyEquivalent:"")
        guide.submenu=overlay.menu
        overlay.indicate = { [weak self] label,color in
            self?.item.button?.attributedTitle=NSAttributedString(string:label.isEmpty ? "" : " "+label,
                attributes:[.foregroundColor:color,.font:NSFont.systemFont(ofSize:12,weight:.semibold)])
        }
        configureOverlay()
        overlay.changed = { [weak self] in self?.configureOverlay();self?.force() }
        bluetooth.lost = { [weak self] in self?.overlay.reset();self?.next = .distantPast }
        manual.target = self
        menu.addItem(manual)
        menu.addItem(withTitle: "終了", action: #selector(NSApplication.terminate(_:)), keyEquivalent: "q")
        item.menu = menu
        icon("clock")
        NSWorkspace.shared.notificationCenter.addObserver(self, selector: #selector(force),
            name: NSWorkspace.didWakeNotification, object: nil)
        for name in [NSNotification.Name.NSSystemTimeZoneDidChange, .NSSystemClockDidChange] {
            NotificationCenter.default.addObserver(self, selector: #selector(force), name: name, object: nil)
        }
        DistributedNotificationCenter.default().addObserver(self, selector: #selector(inputChanged(_:)),
            name: InputMode.notification, object: nil)
        audio.changed = { [weak self] in self?.scheduleUpdate() }
        audio.start()
        NSWorkspace.shared.notificationCenter.addObserver(self, selector: #selector(inputChanged(_:)),
            name: NSWorkspace.didActivateApplicationNotification, object: nil)
        bluetooth.changed = { [weak self] in self?.check() }
        timer = Timer.scheduledTimer(withTimeInterval: 5, repeats: true) { [weak self] _ in self?.probeMusic(); self?.check() }
        timer?.tolerance = 1
        check()
        probeMusic()
    }
    var musicEvent = 0
    var probing = false
    var lastProbe = Date.distantPast
    // Read only an already-running Music app. Notifications take precedence.
    func probeMusic() {
        guard !probing, Date().timeIntervalSince(lastProbe) > 15 else { return }
        guard !NSRunningApplication.runningApplications(withBundleIdentifier: "com.apple.Music").isEmpty else {
            if Playing.current != nil { Playing.current = nil; scheduleUpdate() }
            return
        }
        probing = true
        lastProbe = Date()
        let revision = musicEvent
        DispatchQueue.global(qos: .utility).async {
            let script = NSAppleScript(source: """
                if application id "com.apple.Music" is running then
                    tell application id "com.apple.Music"
                        if player state is playing then return {name of current track, artist of current track}
                    end tell
                end if
                return {}
                """)
            var err: NSDictionary?
            let value = script?.executeAndReturnError(&err)
            let title = value?.atIndex(1)?.stringValue
            let track = title.map { Playing(title: $0, artist: value?.atIndex(2)?.stringValue ?? "") }
            let valid = err == nil && value != nil
            DispatchQueue.main.async {
                self.probing = false
                if valid && revision == self.musicEvent && Playing.current != track {
                    Playing.current = track
                    self.scheduleUpdate()
                }
            }
        }
    }
    @objc func playback(_ note: Notification) {
        DispatchQueue.main.async {
            self.musicEvent += 1
            Playing.update(note.userInfo ?? [:])
            self.scheduleUpdate()
        }
    }
    func icon(_ symbol: String) {
        item.button?.image = NSImage(systemSymbolName: symbol, accessibilityDescription: "Sadie Companion")
        item.button?.toolTip = status.title
    }
    @objc func inputChanged(_ note: Notification) {
        DispatchQueue.main.async { self.scheduleUpdate() }
    }
    func scheduleUpdate() {
        debounce?.invalidate()
        debounce = Timer.scheduledTimer(withTimeInterval: 0.15, repeats: false) { _ in
            if HostStatus.current() != self.host { self.force() }
        }
    }

    @objc func force() {
        if busy { pending = true; return }
        next = .distantPast
        check()
    }
    func check() {
        guard !busy else { return }
        let current = HostStatus.current()
        if current != host { next = .distantPast }
        host = current
        ime.title = "入力  " + (InputMode(rawValue: current.ime)?.label ?? "—") + "    音量  " + current.audioLabel
        appName.title = current.hostname + "  ·  " + current.app
        song.isHidden = current.playing == nil
        song.title = current.playing.map { "♫ " + $0.title + "  " + $0.artist } ?? ""
        let ports = keyboardPorts()
        guard ports.count <= 1 else { return waiting(.multiple) }
        let peer = Result { try bluetooth.connected() }
        let route = ports.first ?? (try? peer.get().identifier.uuidString)
        guard let route else {
            if case let .failure(e) = peer { waiting(e as? SyncError ?? .disconnected) }
            return
        }
        guard route != path || Date() >= next else { return }
        if route != path { closeMonitor(); overlay.reset() }
        monitor?.stop.signal()
        monitor=nil
        path = route
        busy = true
        manual.isEnabled = false
        status.title = "Macと同期中…"
        icon("arrow.triangle.2.circlepath")
        if case let .success(peripheral) = peer, ports.isEmpty || lastTransport == "Bluetooth" {
            bluetooth.sync(peripheral, host: current) { result in
                if case .failure = result, let port = ports.first {
                    self.syncUSB(port, current, fallback: false)
                } else {
                    self.complete(result, via: "Bluetooth")
                }
            }
        } else if let port = ports.first {
            syncUSB(port, current, fallback: true)
        }
    }

    func syncUSB(_ port: String, _ current: HostStatus, fallback: Bool) {
        bluetooth.releaseWatch()
        let watch=USBWatch()
        monitor=watch
        if overlay.enabled {
            watch.update = { [weak self,weak watch] data in
                DispatchQueue.main.async {
                    guard let self, let watch, self.monitor === watch else { return }
                    self.received(data)
                }
            }
        }
        watch.lost = { [weak self,weak watch] in
            DispatchQueue.main.async {
                guard let self, let watch, self.monitor === watch else { return }
                self.overlay.reset()
                self.next = .distantPast
            }
        }
        usbQueue.async {
            var reported=false
            watch.ready = { date in
                reported=true
                DispatchQueue.main.async { self.complete(.success(date),via:"USB") }
            }
            let result = Result { try synchronize(port, host: current, watch:watch) }
            if reported { return }
            DispatchQueue.main.async {
                if case .failure = result, fallback, let peripheral = try? self.bluetooth.connected() {
                    self.bluetooth.sync(peripheral, host: current) { self.complete($0, via: "Bluetooth") }
                } else {
                    self.complete(result, via: "USB")
                }
            }
        }
    }

    func waiting(_ error: SyncError) {
        closeMonitor()
        overlay.reset()
        path = nil
        status.title = error.rawValue
        icon(error == .disconnected ? "clock" : "exclamationmark.circle")
    }

    func complete(_ result: Result<Date, Error>, via transport: String) {
        if case .success = result { lastTransport = transport }
        if !overlay.enabled { closeMonitor() }
        busy = false
        manual.isEnabled = true
        if pending || HostStatus.current() != host {
            pending = false
            force()
            return
        }
        switch result {
        case .success(let date):
            next = date.addingTimeInterval(!overlay.enabled && host?.profile == SmartApp.other && host?.playing == nil ? 900 : 30)
            status.title = "同期済み  ·  " + transport
            last.title = "前回の同期  " + date.formatted(date: .numeric, time: .standard)
            icon("checkmark.circle")
        case .failure(let error):
            overlay.reset()
            next = Date().addingTimeInterval(30)
            status.title = (error as? SyncError)?.rawValue ?? "同期失敗"
            icon("exclamationmark.circle")
        }
    }
}

let app = NSApplication.shared
let companion = Companion()
app.delegate = companion
app.setActivationPolicy(.accessory)
app.run()
