"""Use generated ZMK protobufs as an independent peer for the Swift client."""
import os, pty, select, subprocess, time
import studio_pb2 as studio


def read(fd):
    data = bytearray()
    escaped = False
    while True:
        assert select.select([fd], [], [], 3)[0], "no request"
        b = os.read(fd, 1)[0]
        if escaped:
            escaped = False
        elif b == 0xab:
            data.clear()
            continue
        elif b == 0xac:
            escaped = True
            continue
        elif b == 0xad:
            return studio.Request.FromString(data)
        data.append(b)


def reply(fd, response):
    packet = bytearray([0xab])
    for b in response.SerializeToString():
        if b in (0xab, 0xac, 0xad):
            packet.append(0xac)
        packet.append(b)
    packet.append(0xad)
    os.write(fd, packet[:3])
    os.write(fd, packet[3:])


def check(index, expected, version=5):
    master, slave = pty.openpty()
    try:
        with subprocess.Popen(["build/clock-test/client", os.ttyname(slave)],
                              stdout=subprocess.PIPE, text=True) as client:
            request = read(master)
            assert request.custom.HasField("list_custom_subsystems")
            response = studio.Response()
            rr = response.request_response
            rr.request_id = request.request_id
            entries = rr.custom.list_custom_subsystems.subsystems
            entries.add(index=3, identifier="unrelated")
            if index is not None:
                entries.add(index=index, identifier={3:"sadie_clock",4:"sadie_host",5:"sadie_panel"}[version])
            reply(master, response)
            if index is not None:
                request = read(master)
                call = request.custom.call
                assert call.subsystem_index == index and len(call.payload) == {3:8,4:17,5:33}[version]
                v,h,m,s,y,month,day,ime = call.payload[:8]
                if version >= 4: assert call.payload[8:17] == bytes([65]) + b"VS Code\0"
                if version == 5: assert call.payload[17:] == b"Demo-MacBook-1\0\0"
                assert v == version and ime == 2 and h < 24 and m < 60 and s < 60
                now = time.localtime()
                assert (2000+y,month,day) == now[:3]
                diff = (h-now.tm_hour)*3600 + (m-now.tm_min)*60 + s-now.tm_sec
                assert diff % 86400 in (0, 86399, 86398)
                response = studio.Response()
                rr = response.request_response
                rr.request_id = request.request_id
                rr.custom.call.subsystem_index = index
                reply(master, response)
            result = client.communicate(timeout=4)[0].strip()
            assert expected in result, result
            print(index, result)
    finally:
        os.close(master)
        os.close(slave)


check(0, "ACK")
check(171, "ACK")
check(0, "ACK", version=3)
check(0, "ACK", version=4)
check(None, "FW")
