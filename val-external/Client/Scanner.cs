namespace RuntimeBrokerSvc;

internal static unsafe class Scanner
{
    public static List<ulong> Find(ulong start, ulong end, byte[] pat, byte[] msk, int max = 16)
    {
        var hits = new List<ulong>();
        if (pat.Length == 0 || pat.Length > 64) return hits;

        int size = 32 + 64 + 64 + 4 + 4 + 32 * 8;
        var buf = new byte[size];
        fixed (byte* p = buf)
        {
            *(uint*)(p + 0) = Game.Pid;
            *(uint*)(p + 4) = Build.Magic;
            *(uint*)(p + 8) = (uint)Math.Min(max, 32);
            *(uint*)(p + 12) = (uint)pat.Length;
            *(ulong*)(p + 16) = start;
            *(ulong*)(p + 24) = end;
            for (int i = 0; i < pat.Length; i++) { p[32 + i] = pat[i]; p[96 + i] = msk[i]; }
            if (!Driver.IoctlRaw(Build.Ioctl(6), p, size, size)) return hits;
            uint found = *(uint*)(p + 160);
            for (int i = 0; i < found && i < 32; i++) hits.Add(*(ulong*)(p + 168 + i * 8));
        }
        return hits;
    }
}

