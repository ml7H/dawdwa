using System.Diagnostics;
using System.Runtime.InteropServices;

namespace RuntimeBrokerSvc;

internal static class Program
{
    public static uint Pid;
    private static IntPtr _hwnd;
    private static bool _run = true, _esp = true;
    private static int _key;
    private static ulong _base;
    private static readonly string _log = Path.Combine(Path.GetTempPath(), "rbs.log");

    private const int EX = 0x80000 | 0x20 | 0x8 | 0x80 | 0x08000000;

    [StructLayout(LayoutKind.Sequential)] private struct RECT { public int L, T, R, B; }

    [DllImport("user32.dll")] private static extern IntPtr FindWindowW(string c, string n);
    [DllImport("user32.dll")] private static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] private static extern bool SetLayeredWindowAttributes(IntPtr h, uint k, byte a, uint f);
    [DllImport("user32.dll")] private static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int cx, int cy, uint f);
    [DllImport("user32.dll")] private static extern short GetAsyncKeyState(int v);
    [DllImport("user32.dll")] private static extern IntPtr GetDC(IntPtr h);
    [DllImport("user32.dll")] private static extern int ReleaseDC(IntPtr h, IntPtr d);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern IntPtr CreateWindowExW(int e, string c, string n, int s, int x, int y, int w, int h, IntPtr p, IntPtr m, IntPtr i, IntPtr a);
    [DllImport("gdi32.dll")] private static extern IntPtr CreateCompatibleDC(IntPtr d);
    [DllImport("gdi32.dll")] private static extern IntPtr CreateCompatibleBitmap(IntPtr d, int w, int h);
    [DllImport("gdi32.dll")] private static extern IntPtr SelectObject(IntPtr d, IntPtr o);
    [DllImport("gdi32.dll")] private static extern bool BitBlt(IntPtr d, int x, int y, int w, int h, IntPtr s, int sx, int sy, uint r);
    [DllImport("gdi32.dll")] private static extern IntPtr CreateSolidBrush(uint c);
    [DllImport("gdi32.dll")] private static extern bool FillRect(IntPtr d, ref RECT r, IntPtr b);
    [DllImport("gdi32.dll")] private static extern IntPtr CreatePen(int s, int w, uint c);
    [DllImport("gdi32.dll")] private static extern bool MoveToEx(IntPtr d, int x, int y, IntPtr p);
    [DllImport("gdi32.dll")] private static extern bool LineTo(IntPtr d, int x, int y);
    [DllImport("gdi32.dll")] private static extern bool DeleteObject(IntPtr o);

    private static void Log(string s) { try { File.AppendAllText(_log, s + "\n"); } catch { } Console.WriteLine(s); }

    private static void Fail(string s)
    {
        Log("[X] " + s);
        Log("log: " + _log);
        Console.WriteLine("Enter para sair");
        Console.ReadLine();
        Environment.Exit(1);
    }

    private static void Main()
    {
        try { Run(); }
        catch (Exception e) { Fail(e.GetType().Name + ": " + e.Message); }
    }

    private static void Run()
    {
        Log("=== " + DateTime.Now + " ===");

        if (!Driver.Open()) Fail("CreateFile falhou - driver nao carregado ou nome divergente");
        if (!Driver.Ping()) Fail("Ping falhou - seed do cliente difere da do driver");

        var proc = Process.GetProcessesByName("VALORANT-Win64-Shipping").FirstOrDefault();
        if (proc == null) Fail("VALORANT-Win64-Shipping nao esta rodando");
        Pid = (uint)proc.Id;
        Log("[+] pid " + Pid);

        _base = Driver.Base(Pid);
        if (_base == 0) Fail("nao consegui a base do modulo");
        Log($"[+] base 0x{_base:X}");

        var (ds, dsz, _, _) = Pe.Ranges(_base);
        if (ds == 0 || !Game.ResolveGlobals(_base, dsz)) Log("[!] assinatura e varredura falharam, RVA fixa");

        _hwnd = CreateWindowExW(EX, "STATIC", "ov", unchecked((int)0x80000000), 0, 0, 1920, 1080,
                                IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero);
        if (_hwnd == IntPtr.Zero) Fail("CreateWindowEx falhou");
        SetLayeredWindowAttributes(_hwnd, 0, 0, 1);

        Console.WriteLine();
        Console.WriteLine("  Pressione a tecla que vai ABRIR e FECHAR o painel");
        Console.WriteLine();
        _key = CaptureKey();
        Log($"[+] tecla do painel: 0x{_key:X2}");
        Console.WriteLine($"  tecla 0x{_key:X2} definida. Insert encerra.");
        Console.WriteLine();

        new Thread(Loop) { IsBackground = true }.Start();
        while (_run) Thread.Sleep(50);
    }

    private static int CaptureKey()
    {
        while (true)
        {
            for (int vk = 0x08; vk <= 0xFE; vk++)
            {
                if (vk >= 0x01 && vk <= 0x06) continue;
                if (vk == 0x2D) continue;
                if ((GetAsyncKeyState(vk) & 0x8000) == 0) continue;
                while ((GetAsyncKeyState(vk) & 0x8000) != 0) Thread.Sleep(10);
                return vk;
            }
            Thread.Sleep(10);
        }
    }

    private static void Loop()
    {
        while (_run)
        {
            if ((GetAsyncKeyState(0x2D) & 1) != 0) { _run = false; break; }
            if ((GetAsyncKeyState(_key) & 1) != 0)
            {
                _esp = !_esp;
                Log("[*] painel " + (_esp ? "on" : "off"));
            }
            try { Frame(); } catch (Exception e) { Log("[!] frame: " + e.Message); }
            Thread.Sleep(2);
        }
    }

    private static void Frame()
    {
        IntPtr g = FindWindowW(null, "VALORANT");
        if (g == IntPtr.Zero) return;
        if (!GetWindowRect(g, out RECT r)) return;
        int w = r.R - r.L, h = r.B - r.T;
        if (w < 100 || h < 100) return;
        SetWindowPos(_hwnd, new IntPtr(-1), r.L, r.T, w, h, 0x0010 | 0x0040);

        IntPtr sc = GetDC(_hwnd);
        IntPtr mem = CreateCompatibleDC(sc);
        IntPtr bmp = CreateCompatibleBitmap(sc, w, h);
        IntPtr old = SelectObject(mem, bmp);

        var black = CreateSolidBrush(0);
        var bg = new RECT { L = 0, T = 0, R = w, B = h };
        FillRect(mem, ref bg, black);
        DeleteObject(black);

        if (_esp) Draw(mem, w, h);

        BitBlt(sc, 0, 0, w, h, mem, 0, 0, 0x00CC0020);
        SelectObject(mem, old);
        DeleteObject(bmp); DeleteObject(mem);
        ReleaseDC(_hwnd, sc);
    }

    private static void Draw(IntPtr mem, int w, int h)
    {
        ulong world = Game.World(_base);
        if (world == 0) return;
        var loc = Game.GetLocal(world);
        if (!loc.Ok) return;
        var cam = Game.GetCamera(loc.Controller);
        if (!cam.Ok) return;

        var ps = Game.Actors(world, loc.UniqueId);
        if (ps.Count == 0) return;
        Game.FillHeads(ps);

        foreach (var p in ps)
        {
            if (!W2S.Convert(p.Head, cam.Loc, cam.Rot, cam.Fov, w, h, out var hs)) continue;
            if (!W2S.Convert(p.Feet, cam.Loc, cam.Rot, cam.Fov, w, h, out var fs)) continue;
            int bh = (int)(fs.Y - hs.Y);
            if (bh < 4 || bh > h) continue;
            int bw = bh / 2, x = (int)hs.X - bw / 2;

            var pen = CreatePen(0, 1, p.Team == 0 ? 0x50C878u : 0x3C3CFFu);
            var op = SelectObject(mem, pen);
            MoveToEx(mem, x, (int)hs.Y, IntPtr.Zero); LineTo(mem, x + bw, (int)hs.Y);
            LineTo(mem, x + bw, (int)fs.Y); LineTo(mem, x, (int)fs.Y); LineTo(mem, x, (int)hs.Y);

            int hpw = Math.Max(1, bw / 8), hph = (int)(bh * Math.Min(1f, p.Health / 150f));
            var br = CreateSolidBrush(0x30B030);
            var rr = new RECT { L = x - hpw - 3, T = (int)fs.Y - hph, R = x - 3, B = (int)fs.Y };
            FillRect(mem, ref rr, br);
            DeleteObject(br);

            SelectObject(mem, op);
            DeleteObject(pen);
        }
    }
}

