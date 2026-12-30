"""Run after dotnet build, with generated ZMK protobuf modules on PYTHONPATH."""
import os, pty, subprocess, time, tty
from pathlib import Path
import studio_pb2 as studio

def read(fd):
    data = bytearray()
    assert os.read(fd,1) == b'\xab'
    while True:
        b = os.read(fd,1)
        if b == b'\xad':
            return studio.Request.FromString(data)
        assert b
        data.extend(os.read(fd,1) if b == b'\xac' else b)

def send(fd, msg):
    os.write(fd,b'\xab')
    for b in msg.SerializeToString():
        if 171 <= b <= 173:
            os.write(fd,b'\xac')
        os.write(fd,bytes([b]))
    os.write(fd,b'\xad')

def check(index, wrong=False):
    master, slave = pty.openpty()
    tty.setraw(slave)
    client = subprocess.Popen(['dotnet',str(Path(__file__).parent/'bin/Debug/net8.0/ClockTest.dll'),os.ttyname(slave)])
    try:
        req = read(master)
        assert req.custom.HasField('list_custom_subsystems')
        msg = studio.Response()
        rr = msg.request_response
        rr.request_id = 500
        entries = rr.custom.list_custom_subsystems.subsystems
        entries.add(index=3,identifier='other')
        if index is not None:
            entries.add(index=index,identifier='sadie_view')
        send(master,msg)
        rr.request_id = req.request_id
        before = time.time()
        send(master,msg)
        if index is not None:
            call = read(master)
            assert call.request_id == req.request_id+1
            assert call.custom.call.subsystem_index == index
            payload = call.custom.call.payload
            assert payload[7:] == bytes([0,102])+bytes(13)
            assert payload[:7] in [bytes([7,t.tm_hour,t.tm_min,t.tm_sec,t.tm_year-2000,t.tm_mon,t.tm_mday])
                                   for t in map(time.localtime,[before,time.time()])]
            msg = studio.Response()
            msg.request_response.request_id = call.request_id
            msg.request_response.custom.call.subsystem_index = index+int(wrong)
            send(master,msg)
        assert client.wait(timeout=3) == (2 if wrong or index is None else 0)
    finally:
        os.close(master)
        os.close(slave)
        if client.poll() is None:
            client.kill()
            client.wait()

for idx in [0,171,172,173,None]:
    check(idx)
check(0,True)
print('6 USB protocol cases passed')
