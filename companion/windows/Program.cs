using System.IO.Ports;
using System.Runtime.InteropServices;
using System.Runtime.Versioning;
using Microsoft.Win32;

Console.OutputEncoding = System.Text.Encoding.UTF8;
Console.WriteLine("Sadie Companion  v0.1.0   |   USB Clock   |   Ctrl+C で終了");
if (!OperatingSystem.IsWindows()) return 1;
using var instance = new Mutex(true, @"Local\SadieUSBClock", out bool owner);
if (!owner) { Console.WriteLine("すでに起動しています"); return 1; }
string last = "";
void Status(string text)
{
    if (text != last) Console.WriteLine(text);
    last = text;
}
string? syncedPort = null;
long next = 0;
while (true)
{
    try
    {
        var ports = Keyboard.Ports().Distinct().ToArray();
        if (ports.Length != 1)
        {
            syncedPort = null;
            Status(ports.Length == 0 ? "接続待ち — 左側をUSBデータケーブルで接続してください" : "キーボードを1台だけ接続してください");
        }
        else if (ports[0] != syncedPort || Environment.TickCount64 >= next)
        {
            using var serial = new SerialPort(ports[0],115200) {
                DtrEnable = true, ReadTimeout = 300, WriteTimeout = 1500
            };
            serial.Open();
            serial.DiscardInBuffer();
            var time = Studio.Sync(serial.BaseStream);
            Status($"{ports[0]}  同期成功  {time:yyyy/MM/dd HH:mm:ss}");
            syncedPort = ports[0];
            next = Environment.TickCount64 + 60000;
        }
    }
    catch (Exception e) when (e is IOException or InvalidDataException or TimeoutException
        or UnauthorizedAccessException or InvalidOperationException or ArgumentException)
    {
        syncedPort = null;
        Status("再試行待ち — " + (e is UnauthorizedAccessException ? "ZMK StudioなどCOMポートを使用するアプリを閉じてください" : e.Message));
        Thread.Sleep(3000);
    }
    Thread.Sleep(2000);
}

[SupportedOSPlatform("windows")]
static class Keyboard
{
    [DllImport("cfgmgr32.dll", CharSet=CharSet.Unicode)]
    static extern uint CM_Locate_DevNodeW(out uint device, string id, uint flags);

    public static IEnumerable<string> Ports()
    {
        const string prefix = "VID_1D50&PID_615E";
        using var usb = Registry.LocalMachine.OpenSubKey(@"SYSTEM\CurrentControlSet\Enum\USB");
        if (usb == null) yield break;
        foreach (var model in usb.GetSubKeyNames())
        {
            if (model != prefix && !model.StartsWith(prefix+"&MI_",StringComparison.OrdinalIgnoreCase)) continue;
            using var group = usb.OpenSubKey(model);
            if (group == null) continue;
            foreach (var serial in group.GetSubKeyNames())
            {
                // Registry entries persist after unplugging. Only probe present devices.
                if (CM_Locate_DevNodeW(out _, $@"USB\{model}\{serial}", 0) != 0) continue;
                using var settings = group.OpenSubKey(serial+@"\Device Parameters");
                if (settings?.GetValue("PortName") is string port && port.StartsWith("COM") &&
                    int.TryParse(port.AsSpan(3),out int n) && n > 0) yield return port;
            }
        }
    }
}
