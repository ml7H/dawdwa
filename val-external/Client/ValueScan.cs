using System.Text;

namespace RuntimeBrokerSvc;

internal static class Pe
{
    public static (ulong ds, ulong dsz, ulong is_, ulong ie) Ranges(ulong b)
    {
        var h = new byte[0x1000];
        if (!Driver.Read(b, h, 0x1000)) return default;
        int lf = BitConverter.ToInt32(h, 0x3C);
        if (lf <= 0 || lf + 0x100 >= h.Length) return default;
        if (BitConverter.ToUInt32(h, lf) != 0x00004550) return default;

        int ns = BitConverter.ToUInt16(h, lf + 0x06);
        int os = BitConverter.ToUInt16(h, lf + 0x14);
        ulong isz = BitConverter.ToUInt32(h, lf + 0x50);
        if (ns <= 0 || ns > 96) return default;

        int tab = lf + 0x18 + os;
        for (int i = 0; i < ns; i++)
        {
            int s = tab + i * 40;
            if (s + 40 > h.Length) break;
            if (Encoding.ASCII.GetString(h, s, 8).TrimEnd('\0') != ".data") continue;
            uint vs = BitConverter.ToUInt32(h, s + 0x08);
            uint va = BitConverter.ToUInt32(h, s + 0x0C);
            if (vs == 0 || va == 0) return default;
            return (b + va, vs, b, b + isz);
        }
        return default;
    }
}

internal static class ValueScan
{
    private static readonly int[] Amts = { 8, 16, 24, 32, 40, 48, 56 };
    private readonly record struct Cand(ulong W, ulong Slot, int Amt, bool Right);

    private static ulong Rotl(ulong v, int n) => (v << n) | (v >> (64 - n));
    private static ulong Rotr(ulong v, int n) => (v >> n) | (v << (64 - n));

    private static bool Ok(ulong p, ulong is_, ulong ie) =>
        p >= 0x10000 && p < 0x7FFF_FFFF_FFFF && (p & 0xF) == 0 && !(p >= is_ && p < ie);

    public static bool Run(ulong b)
    {
        var (ds, dsz, is_, ie) = Pe.Ranges(b);
        if (ds == 0 || dsz < 0x1000) return false;

        const int Step = 0xFF0, Len = 0xFF8, Cap = 8192;
        var buf = new byte[Len];
        var cands = new List<Cand>(1024);
        var sw = System.Diagnostics.Stopwatch.StartNew();
        Console.WriteLine("[*] varredura por valor em .data");

        for (ulong off = 0; off + 16 < dsz; off += Step)
        {
            uint got = (uint)Math.Min((ulong)Len, dsz - off);
            if (!Driver.Read(ds + off, buf, got)) continue;
            for (int i = 0; i + 16 <= got; i += 8)
            {
                ulong x = BitConverter.ToUInt64(buf, i), y = BitConverter.ToUInt64(buf, i + 8);
                if (x == 0 || y == 0) continue;
                ulong v = x ^ y, slot = ds + off + (ulong)i;
                foreach (int a in Amts)
                {
                    ulong w = Rotl(v, a); if (Ok(w, is_, ie)) cands.Add(new Cand(w, slot, a, false));
                    ulong w2 = Rotr(v, a); if (Ok(w2, is_, ie)) cands.Add(new Cand(w2, slot, a, true));
                }
                if (cands.Count >= Cap) goto val;
            }
        }
    val:
        Console.WriteLine($"[*] {cands.Count} candidatos em {sw.ElapsedMilliseconds} ms");

        for (int c = 0; c < cands.Count; c += 64)
        {
            int n = Math.Min(64, cands.Count - c);
            var sL = new int[n]; var sG = new int[n];
            using var b2 = new Batcher();
            for (int i = 0; i < n; i++)
            {
                sL[i] = b2.Add(cands[c + i].W + (ulong)Offsets.PersistentLevel, 8);
                sG[i] = b2.Add(cands[c + i].W + (ulong)Offsets.GameInstance, 8);
            }
            if (!b2.Flush()) continue;
            for (int i = 0; i < n; i++)
            {
                if (!Ok(b2.Get<ulong>(sL[i]), is_, ie) || !Ok(b2.Get<ulong>(sG[i]), is_, ie)) continue;
                var cd = cands[c + i];
                if (!Game.ChainOk(cd.W)) continue;
                Offsets.UWorldState = cd.Slot - b;
                Offsets.UWorldKey = cd.Slot + 8 - b;
                Game.SetCipher(cd.Amt, cd.Right);
                Console.WriteLine($"[+] valor: state 0x{Offsets.UWorldState:X} key 0x{Offsets.UWorldKey:X} {(cd.Right ? "ror" : "rol")} {cd.Amt}");
                return true;
            }
        }
        return false;
    }
}

