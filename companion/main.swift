import AppKit

final class Companion: NSObject, NSApplicationDelegate {
    let item = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
    let status = NSMenuItem(title: "接続を確認中…", action: nil, keyEquivalent: "")
    let last = NSMenuItem(title: "未同期", action: nil, keyEquivalent: "")
    let manual = NSMenuItem(title: "今すぐ同期", action: #selector(force), keyEquivalent: "s")
    let bluetooth = BluetoothClock()
    let ime = NSMenuItem(title: "", action: nil, keyEquivalent: "")
    let audio = AudioMonitor()
    let appName = NSMenuItem(title: "", action: nil, keyEquivalent: "")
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
        menu.addItem(withTitle: "Sadie Companion  0.5.0", action: nil, keyEquivalent: "")
        menu.addItem(status)
        menu.addItem(last)
        menu.addItem(ime)
        menu.addItem(appName)
        menu.addItem(.separator())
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
        timer = Timer.scheduledTimer(withTimeInterval: 5, repeats: true) { [weak self] _ in self?.check() }
        timer?.tolerance = 1
        check()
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
        let ports = keyboardPorts()
        guard ports.count <= 1 else { return waiting(.multiple) }
        let peer = Result { try bluetooth.connected() }
        let route = ports.first ?? (try? peer.get().identifier.uuidString)
        guard let route else {
            if case let .failure(e) = peer { waiting(e as? SyncError ?? .disconnected) }
            return
        }
        guard route != path || Date() >= next else { return }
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
        DispatchQueue.global(qos: .utility).async {
            let result = Result { try synchronize(port, host: current) }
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
        path = nil
        status.title = error.rawValue
        icon(error == .disconnected ? "clock" : "exclamationmark.circle")
    }

    func complete(_ result: Result<Date, Error>, via transport: String) {
        if case .success = result { lastTransport = transport }
        busy = false
        manual.isEnabled = true
        if pending || HostStatus.current() != host {
            pending = false
            force()
            return
        }
        switch result {
        case .success(let date):
            next = date.addingTimeInterval(900)
            status.title = "同期済み  ·  " + transport
            last.title = "前回の同期  " + date.formatted(date: .numeric, time: .standard)
            icon("checkmark.circle")
        case .failure(let error):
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
