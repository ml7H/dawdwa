using System.Runtime.InteropServices;

namespace RuntimeBrokerSvc;

internal sealed unsafe class Batcher : IDisposable
{
    private const int Max = 128;
    private readonly ulong[] _a = new ulong[Max];
    private readonly int[] _sz = new int[Max];
    private readonly int[] _of = new int[Max];
    private int _n;
    private IntPtr _blk;
    private int _used;

    public int Add(ulong addr, int size)
    {
        if (_n >= Max || size <= 0 || size > 0x1000) return -1;
        int s = _n++;
        _a[s] = addr; _sz[s] = size;
        return s;
    }

    public bool Flush()
    {
        if (_n == 0) return true;
        _used = 0;
        for (int i = 0; i < _n; i++) { _of[i] = _used; _used += (_sz[i] + 15) & ~15; }
        _blk = Marshal.AllocHGlobal(_used);

        int total = 16 + _n * 24;
        var req = new byte[total];
        fixed (byte* p = req)
        {
            *(uint*)(p + 0) = Program.Pid;
            *(uint*)(p + 4) = (uint)_n;
            *(uint*)(p + 8) = Build.Magic;
            for (int i = 0; i < _n; i++)
            {
                byte* e = p + 16 + i * 24;
                *(uint*)(e + 0) = (uint)_sz[i];
                *(uint*)(e + 4) = 0;
                *(ulong*)(e + 8) = _a[i];
                *(ulong*)(e + 16) = (ulong)(_blk + _of[i]);
            }
            if (!Driver.IoctlRaw(Build.Ioctl(5), p, total, total)) { Dispose(); return false; }
            for (int i = 0; i < _n; i++) if (*(uint*)(p + 16 + i * 24 + 4) != 0) _sz[i] = 0;
        }
        _n = 0;
        return true;
    }

    public bool Ok(int s) => s >= 0 && _sz[s] > 0;
    public T Get<T>(int s) where T : unmanaged => Ok(s) ? *(T*)((byte*)_blk + _of[s]) : default;

    public void Dispose()
    {
        if (_blk != IntPtr.Zero) { Marshal.FreeHGlobal(_blk); _blk = IntPtr.Zero; }
        _n = 0;
    }
}

