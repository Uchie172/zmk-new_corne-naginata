import CoreBluetooth
import Foundation

// The keyboard is already paired as a macOS HID device. Hold an app-level
// connection between syncs only while live overlay notifications are enabled.
final class BluetoothClock: NSObject, CBCentralManagerDelegate, CBPeripheralDelegate {
    private let service = CBUUID(string: "00000000-0196-6107-c967-c5cfb1c2482a")
    private let channel = CBUUID(string: "00000001-0196-6107-c967-c5cfb1c2482a")
    private var manager: CBCentralManager!
    private var device: CBPeripheral?
    private var rpc: ClockExchange!
    private var pending = Data()
    private var timeout: Timer?
    private var completion: ((Result<Date,Error>) -> Void)?
    var overlay: ((Bytes) -> Void)?
    var lost: (() -> Void)?
    private var channelRef: CBCharacteristic?
    func releaseWatch() {
        guard completion == nil else { return }
        channelRef = nil
        if let peer = device {
            peer.delegate = nil
            if manager.state == .poweredOn { manager.cancelPeripheralConnection(peer) }
        }
        device = nil
    }
    var changed: (() -> Void)?

    override init() {
        super.init()
        manager = CBCentralManager(delegate: self, queue: .main)
    }

    func centralManagerDidUpdateState(_ central: CBCentralManager) {
        if central.state != .poweredOn { finish(.failure(SyncError.disconnected)) }
        changed?()
    }

    func connected() throws -> CBPeripheral {
        if manager.state == .unauthorized { throw SyncError.permission }
        guard manager.state == .poweredOn else { throw SyncError.disconnected }
        let peers = manager.retrieveConnectedPeripherals(withServices: [service, CBUUID(string: "1812")])
            .filter { $0.name == "Eyelash Corne" }
        guard peers.count <= 1 else { throw SyncError.multiple }
        guard let peer = peers.first else { throw SyncError.disconnected }
        return peer
    }

    func sync(_ peer: CBPeripheral, host: HostStatus, done: @escaping (Result<Date,Error>) -> Void) {
        if device !== peer { releaseWatch() }
        completion = done
        rpc = ClockExchange(host: host)
        rpc.overlay = overlay
        device = peer
        peer.delegate = self
        timeout = Timer.scheduledTimer(withTimeInterval: 35, repeats: false) { [weak self] _ in
            self?.finish(.failure(SyncError.timeout))
        }
        if let c = channelRef, c.isNotifying, peer.state == .connected {
            pending = Data(rpc.first)
            writeNext(peer,c)
        } else { manager.connect(peer) }
    }

    private func finish(_ result: Result<Date,Error>) {
        guard let done = completion else {
            if device != nil { releaseWatch(); lost?() }
            return
        }
        completion = nil
        timeout?.invalidate()
        pending.removeAll()
        if case .success = result, rpc.listening, overlay != nil {
            done(result)
            return
        }
        releaseWatch()
        done(result)
    }

    func centralManager(_ central: CBCentralManager, didConnect peer: CBPeripheral) {
        guard peer === device else { return }
        peer.discoverServices([service])
    }
    func centralManager(_ central: CBCentralManager, didFailToConnect peer: CBPeripheral, error: Error?) {
        if peer === device { finish(.failure(SyncError.disconnected)) }
    }
    func centralManager(_ central: CBCentralManager, didDisconnectPeripheral peer: CBPeripheral, error: Error?) {
        if peer === device { finish(.failure(SyncError.disconnected)) }
    }
    func peripheral(_ peer: CBPeripheral, didDiscoverServices error: Error?) {
        guard peer === device else { return }
        guard error == nil, let s = peer.services?.first(where: { $0.uuid == service })
            else { return finish(.failure(SyncError.firmware)) }
        peer.discoverCharacteristics([channel], for: s)
    }
    func peripheral(_ peer: CBPeripheral, didDiscoverCharacteristicsFor s: CBService, error: Error?) {
        guard peer === device, s.uuid == service else { return }
        guard error == nil, let c = s.characteristics?.first(where: { $0.uuid == channel })
            else { return finish(.failure(SyncError.firmware)) }
        peer.setNotifyValue(true, for: c)
    }
    func peripheral(_ peer: CBPeripheral, didUpdateNotificationStateFor c: CBCharacteristic, error: Error?) {
        guard peer === device, c.uuid == channel else { return }
        guard error == nil, c.isNotifying else { return finish(.failure(SyncError.rejected)) }
        channelRef = c
        pending = Data(rpc.first)
        writeNext(peer, c)
    }
    private func writeNext(_ peer: CBPeripheral, _ c: CBCharacteristic) {
        guard !pending.isEmpty else { return }
        let n = min(30, pending.count, peer.maximumWriteValueLength(for: .withResponse))
        guard n > 0 else { return finish(.failure(SyncError.invalid)) }
        let part = Data(pending.prefix(n))
        pending.removeFirst(n)
        peer.writeValue(part, for: c, type: .withResponse)
    }
    func peripheral(_ peer: CBPeripheral, didWriteValueFor c: CBCharacteristic, error: Error?) {
        guard peer === device, c.uuid == channel else { return }
        guard error == nil else { return finish(.failure(SyncError.rejected)) }
        writeNext(peer, c)
    }
    func peripheral(_ peer: CBPeripheral, didUpdateValueFor c: CBCharacteristic, error: Error?) {
        guard peer === device, c.uuid == channel else { return }
        guard error == nil, let bytes = c.value else { return finish(.failure(SyncError.invalid)) }
        do {
            if let frame = try rpc.receive(Bytes(bytes)) {
                pending = Data(frame)
                writeNext(peer, c)
            }
            if completion != nil, let date = rpc.confirmed { finish(.success(date)) }
        } catch { finish(.failure(error)) }
    }
}
