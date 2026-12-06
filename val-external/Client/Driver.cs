using System.Runtime.InteropServices;

namespace RuntimeBrokerSvc;

internal static unsafe class Driver
{
    private const uint GR = 0x80000000, GW = 0x40000000, OE = 3, FA = 0x80;

    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    private static extern IntPtr CreateFileW(string n, uint a, uint s, IntPtr sa, uint d, uint f, IntPtr t);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool DeviceIoControl(IntPtr h, uint c, void* i, uint isz, void* o, uint osz, out uint r, IntPtr ov);

    private static IntPtr _h = IntPtr.Zero;

    public static bool Open()
    {
        _h = CreateFileW(Build.DevicePath(), GR | GW, 0, IntPtr.Zero, OE, FA, IntPtr.Zero);
        return _h != new IntPtr(-1) && _h != IntPtr.Zero;
    }

    public static bool IoctlRaw(uint code, byte* buf, int inSz, int outSz)
        => DeviceIoControl(_h, code, buf, (uint)inSz, buf, (uint)outSz, out _, IntPtr.Zero);

    public static bool Ping()
    {
        var p = stackalloc uint[3];
        return IoctlRaw(Build.Ioctl(1), (byte*)p, 12, 12) && p[0] == Build.Magic;
    }

    public static ulong Base(uint pid)
    {
        var r = stackalloc byte[16];
        *(uint*)r = pid; *(uint*)(r + 4) = Build.Magic;
        if (!IoctlRaw(Build.Ioctl(4), r, 16, 16)) return 0;
        return *(ulong*)(r + 8);
    }

    public static bool Read(ulong addr, byte* dst, uint size)
    {
        if (size == 0 || size > 0x1000) return false;
        var r = stackalloc byte[32];
        *(uint*)r = Program.Pid; *(uint*)(r + 4) = size; *(uint*)(r + 8) = Build.Magic;
        *(ulong*)(r + 16) = addr; *(ulong*)(r + 24) = (ulong)dst;
        return IoctlRaw(Build.Ioctl(2), r, 32, 32);
    }

    public static bool Read(ulong addr, byte[] dst, uint size)
    {
        fixed (byte* d = dst) return Read(addr, d, size);
    }

    public static T Read<T>(ulong addr) where T : unmanaged
    {
        T v = default;
        return Read(addr, (byte*)&v, (uint)sizeof(T)) ? v : default;
    }
}

