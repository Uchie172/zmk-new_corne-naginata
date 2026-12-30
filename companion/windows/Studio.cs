using System.Diagnostics;

static class Studio
{
    // ZMK Studio uses protobuf inside escaped AB ... AD frames.
    static byte[] Var(int n) => n < 128 ? [(byte)n] : [(byte)(128 | (n & 127)), ..Var(n >> 7)];
    static byte[] Field(int tag, byte[] data) => [..Var(tag*8+2), ..Var(data.Length), ..data];

    sealed class Message
    {
        readonly Dictionary<int,int> numbers = new();
        readonly Dictionary<int,List<byte[]>> blobs = new();
        public int Number(int tag) => numbers.GetValueOrDefault(tag);
        public IEnumerable<byte[]> All(int tag) => blobs.GetValueOrDefault(tag) ?? [];
        public byte[] Required(int tag) => All(tag).FirstOrDefault() ??
            throw new InvalidDataException("FWの対応状況とStudioのロックを確認してください");
        public Message(byte[] bytes)
        {
            int i = 0;
            int Read()
            {
                int n = 0;
                for (int shift = 0; shift <= 28 && i < bytes.Length; shift += 7)
                {
                    int b = bytes[i++];
                    if (shift == 28 && b > 7) break;
                    n |= (b & 127) << shift;
                    if (b < 128) return n;
                }
                throw new InvalidDataException();
            }
            while (i < bytes.Length)
            {
                int key = Read(), tag = key >> 3;
                if (tag == 0) throw new InvalidDataException();
                if ((key & 7) == 0) numbers[tag] = Read();
                else if ((key & 7) == 2)
                {
                    int len = Read();
                    if (len > bytes.Length-i) throw new InvalidDataException();
                    if (!blobs.ContainsKey(tag)) blobs[tag] = [];
                    blobs[tag].Add(bytes[i..(i+len)]);
                    i += len;
                }
                else throw new InvalidDataException();
            }
        }
    }

    static Message Exchange(Stream port, int id, int method, byte[] body)
    {
        byte[] request = [8, ..Var(id), ..Field(100, Field(method, body))];
        var frame = new List<byte>{0xab};
        foreach (byte b in request)
        {
            if (b is >= 0xab and <= 0xad) frame.Add(0xac);
            frame.Add(b);
        }
        frame.Add(0xad);
        port.Write(frame.ToArray(), 0, frame.Count);
        port.Flush();
        bool reading = false, escaped = false;
        var timer = Stopwatch.StartNew();
        while (timer.ElapsedMilliseconds < 3000)
        {
            int b;
            try { b = port.ReadByte(); }
            catch (TimeoutException) { continue; }
            if (b < 0) throw new EndOfStreamException();
            if (escaped) escaped = false;
            else if (b == 0xab) { frame.Clear(); reading = true; continue; }
            else if (!reading) continue;
            else if (b == 0xac) { escaped = true; continue; }
            else if (b == 0xad)
            {
                reading = false;
                var response = new Message(frame.ToArray()).All(1).FirstOrDefault();
                if (response == null) continue;
                var reply = new Message(response);
                if (reply.Number(1) != id) continue;
                return new Message(reply.Required(100));
            }
            if (frame.Count >= 4096) throw new InvalidDataException();
            frame.Add((byte)b);
        }
        throw new TimeoutException("応答なし。左側のUSB接続と出力先を確認してください");
    }

    public static DateTime Sync(Stream port)
    {
        int id = Random.Shared.Next(1,127);
        var list = new Message(Exchange(port,id,1,[]).Required(1));
        foreach (var bytes in list.All(1))
        {
            var entry = new Message(bytes);
            if (!entry.Required(2).AsSpan().SequenceEqual("sadie_view"u8)) continue;
            int index = entry.Number(1);
            if (index > 255) throw new InvalidDataException();
            byte[] target = index == 0 ? [] : [8, ..Var(index)];
            TimeZoneInfo.ClearCachedData();
            var now = DateTime.Now;
            if (now.Year is < 2000 or > 2255) throw new InvalidDataException("PCの日付を確認してください");
            // v7 snapshot: IME unset, volume unknown, empty app/profile/music.
            byte[] packet = new byte[22];
            byte[] clock = [7,(byte)now.Hour,(byte)now.Minute,(byte)now.Second,
                (byte)(now.Year-2000),(byte)now.Month,(byte)now.Day,0,102];
            clock.CopyTo(packet,0);
            var ack = new Message(Exchange(port,id+1,2,[..target,..Field(2,packet)]).Required(2));
            if (ack.Number(1) != index) throw new InvalidDataException("同期先が一致しません");
            return now;
        }
        throw new InvalidDataException("sadie_view 対応FWが必要です");
    }
}
