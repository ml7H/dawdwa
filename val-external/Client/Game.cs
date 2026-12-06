namespace RuntimeBrokerSvc;

internal static class Offsets
{
    public static ulong UWorldState = 0x9015500;
    public static ulong UWorldKey = 0x9015538;

    public const int PersistentLevel = 0x38, GameInstance = 0x1A8, LocalPlayers = 0x40;
    public const int PlayerController = 0x38, AcknowledgedPawn = 0x460, CameraManager = 0x478;
    public const int PovLocation = 0x1280, PovRotation = 0x128C, PovFov = 0x1298;
    public const int ActorArray = 0xA0, ActorCount = 0xA8, UniqueId = 0x38, Dormant = 0x100;
    public const int TeamComponent = 0x628, TeamId = 0xF8, DamageHandler = 0xA10, Health = 0x1B0;
    public const int RootComponent = 0x230, RootPosition = 0x164, Mesh = 0x430, BoneArray = 0x5C0;
    public const int HeadBone = 8, MaxActors = 8192;
}

internal static class Game
{
    public static uint Pid;
    private readonly record struct Cipher(int Amt, bool Right);
    private static Cipher? _cipher;
    private static bool _resolved;

    public static bool Valid(ulong p) => p > 0x10000 && p < 0x7FFF_FFFF_FFFF && (p & 7) == 0;
    private static ulong Rotl(ulong v, int n) => (v << n) | (v >> (64 - n));
    private static ulong Rotr(ulong v, int n) => (v >> n) | (v << (64 - n));
    public static void SetCipher(int amt, bool right) => _cipher = new Cipher(amt, right);

    public static bool ChainOk(ulong w)
    {
        if (!Valid(w)) return false;
        ulong lv = Driver.Read<ulong>(w + (ulong)Offsets.PersistentLevel);
        if (!Valid(lv)) return false;
        return Valid(Driver.Read<ulong>(lv + (ulong)Offsets.ActorArray));
    }

    private static readonly (byte[] P, byte[] M)[] Sigs =
    {
        (new byte[]{0x48,0x8B,0x05,0,0,0,0,0x48,0x8B,0x0D,0,0,0,0,0x48,0x31,0xC8,0x48,0xC1,0xC0,0},
         new byte[]{0xFF,0xFF,0xFF,0,0,0,0,0xFF,0xFF,0xFF,0,0,0,0,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0}),
        (new byte[]{0x48,0x8B,0x05,0,0,0,0,0x48,0x8B,0x0D,0,0,0,0,0x48,0x31,0xC8,0x48,0xC1,0xC8,0},
         new byte[]{0xFF,0xFF,0xFF,0,0,0,0,0xFF,0xFF,0xFF,0,0,0,0,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0}),
    };

    public static ulong World(ulong b)
    {
        ulong st = Driver.Read<ulong>(b + Offsets.UWorldState);
        ulong ky = Driver.Read<ulong>(b + Offsets.UWorldKey);
        if (st == 0 || ky == 0) return 0;

        if (_cipher is Cipher c)
        {
            ulong v = st ^ ky;
            ulong w = c.Right ? Rotr(v, c.Amt) : Rotl(v, c.Amt);
            return ChainOk(w) ? w : 0;
        }

        foreach (var amt in new[] { 16, 32, 48, 8 })
        {
            foreach (bool rt in new[] { false, true })
            {
                ulong v = st ^ ky;
                ulong w = rt ? Rotr(v, amt) : Rotl(v, amt);
                if (ChainOk(w)) { _cipher = new Cipher(amt, rt); return w; }
            }
        }
        return 0;
    }

    private static bool SaneData(ulong p) => Driver.Read<ulong>(p) != 0;

    public static bool ResolveGlobals(ulong b, ulong textSize)
    {
        if (_resolved) return true;

        foreach (var (pat, msk) in Sigs)
        {
            bool right = pat[19] == 0xC8;
            foreach (ulong m in Scanner.Find(b, b + textSize, pat, msk, 4))
            {
                int amt = Driver.Read<byte>(m + 20);
                if (amt == 0 || amt > 63) continue;

                ulong x = m + 7 + (ulong)(long)Driver.Read<int>(m + 3);
                ulong y = m + 14 + (ulong)(long)Driver.Read<int>(m + 10);
                if (!Valid(x) || !Valid(y) || !SaneData(x) || !SaneData(y)) continue;

                foreach (var (s, k) in new[] { (x, y), (y, x) })
                {
                    Offsets.UWorldState = s - b;
                    Offsets.UWorldKey = k - b;
                    _cipher = new Cipher(amt, right);
                    if (ChainOk(World(b)))
                    {
                        _resolved = true;
                        Console.WriteLine($"[+] cifra: {(right ? "ror" : "rol")} {amt}");
                        return true;
                    }
                }
            }
        }

        Console.WriteLine("[!] assinatura falhou, varrendo por valor");
        if (ValueScan.Run(b)) { _resolved = true; return true; }
        return false;
    }

    public struct Camera { public Vec3 Loc, Rot; public float Fov; public bool Ok; }

    public static Camera GetCamera(ulong pc)
    {
        var c = new Camera();
        ulong m = Driver.Read<ulong>(pc + (ulong)Offsets.CameraManager);
        if (!Valid(m)) return c;
        c.Loc = Driver.Read<Vec3>(m + (ulong)Offsets.PovLocation);
        c.Rot = Driver.Read<Vec3>(m + (ulong)Offsets.PovRotation);
        c.Fov = Driver.Read<float>(m + (ulong)Offsets.PovFov);
        c.Ok = c.Fov > 10f && c.Fov < 180f && MathF.Abs(c.Rot.X) < 90f;
        return c;
    }

    public struct Local { public ulong Pawn, Controller, UniqueId; public bool Ok; }

    public static Local GetLocal(ulong w)
    {
        var l = new Local();
        ulong gi = Driver.Read<ulong>(w + (ulong)Offsets.GameInstance);
        if (!Valid(gi)) return l;
        ulong lp = Driver.Read<ulong>(gi + (ulong)Offsets.LocalPlayers);
        if (!Valid(lp)) return l;
        l.Controller = Driver.Read<ulong>(lp + (ulong)Offsets.PlayerController);
        if (!Valid(l.Controller)) return l;
        l.Pawn = Driver.Read<ulong>(l.Controller + (ulong)Offsets.AcknowledgedPawn);
        if (!Valid(l.Pawn)) return l;
        l.UniqueId = Driver.Read<ulong>(l.Pawn + (ulong)Offsets.UniqueId);
        l.Ok = true;
        return l;
    }

    public struct Player { public ulong Actor; public Vec3 Feet, Head; public int Health, Team; }

    public static List<Player> Actors(ulong w, ulong localUid)
    {
        var list = new List<Player>(64);
        ulong lv = Driver.Read<ulong>(w + (ulong)Offsets.PersistentLevel);
        if (!Valid(lv)) return list;
        ulong arr = Driver.Read<ulong>(lv + (ulong)Offsets.ActorArray);
        int n = Driver.Read<int>(lv + (ulong)Offsets.ActorCount);
        if (!Valid(arr) || n <= 0) return list;
        if (n > Offsets.MaxActors) n = Offsets.MaxActors;

        var ptr = new ulong[n];
        using (var b = new Batcher())
        {
            var s = new int[n];
            for (int i = 0; i < n; i++) s[i] = b.Add(arr + (ulong)(i * 8), 8);
            if (!b.Flush()) return list;
            for (int i = 0; i < n; i++) ptr[i] = b.Get<ulong>(s[i]);
        }

        var uid = new ulong[n];
        var dh = new ulong[n];
        var dorm = new byte[n];
        var cand = new List<int>(n);

        using (var b = new Batcher())
        {
            var sD = new int[n]; var sU = new int[n]; var sH = new int[n];
            for (int i = 0; i < n; i++)
            {
                if (!Valid(ptr[i])) continue;
                sD[i] = b.Add(ptr[i] + (ulong)Offsets.Dormant, 1);
                sU[i] = b.Add(ptr[i] + (ulong)Offsets.UniqueId, 8);
                sH[i] = b.Add(ptr[i] + (ulong)Offsets.DamageHandler, 8);
            }
            if (!b.Flush()) return list;
            for (int i = 0; i < n; i++)
            {
                if (!Valid(ptr[i])) continue;
                dorm[i] = b.Get<byte>(sD[i]); uid[i] = b.Get<ulong>(sU[i]); dh[i] = b.Get<ulong>(sH[i]);
                if (dorm[i] != 0 || uid[i] == localUid || !Valid(dh[i])) continue;
                cand.Add(i);
            }
        }

        if (cand.Count == 0) return list;

        using (var b = new Batcher())
        {
            var sHp = new int[cand.Count]; var sTc = new int[cand.Count]; var sRc = new int[cand.Count];
            for (int c = 0; c < cand.Count; c++)
            {
                int i = cand[c];
                sHp[c] = b.Add(dh[i] + (ulong)Offsets.Health, 4);
                sTc[c] = b.Add(ptr[i] + (ulong)Offsets.TeamComponent, 8);
                sRc[c] = b.Add(ptr[i] + (ulong)Offsets.RootComponent, 8);
            }
            if (!b.Flush()) return list;
            for (int c = 0; c < cand.Count; c++)
            {
                int hp = b.Get<int>(sHp[c]);
                if (hp <= 0 || hp > 200) continue;
                ulong tc = b.Get<ulong>(sTc[c]); ulong rc = b.Get<ulong>(sRc[c]);
                if (!Valid(tc) || !Valid(rc)) continue;
                var f = Driver.Read<Vec3>(rc + (ulong)Offsets.RootPosition);
                if (f.X == 0 && f.Y == 0) continue;
                list.Add(new Player { Actor = ptr[cand[c]], Feet = f, Health = hp, Team = Driver.Read<int>(tc + (ulong)Offsets.TeamId) });
            }
        }
        return list;
    }

    public static void FillHeads(List<Player> ps)
    {
        if (ps.Count == 0) return;
        var mesh = new ulong[ps.Count];
        using (var b = new Batcher())
        {
            var s = new int[ps.Count];
            for (int i = 0; i < ps.Count; i++) s[i] = b.Add(ps[i].Actor + (ulong)Offsets.Mesh, 8);
            if (!b.Flush()) return;
            for (int i = 0; i < ps.Count; i++) mesh[i] = b.Get<ulong>(s[i]);
        }

        var arr = new ulong[ps.Count];
        using (var b = new Batcher())
        {
            var s = new int[ps.Count];
            for (int i = 0; i < ps.Count; i++) s[i] = Valid(mesh[i]) ? b.Add(mesh[i] + (ulong)Offsets.BoneArray, 8) : -1;
            if (!b.Flush()) return;
            for (int i = 0; i < ps.Count; i++) arr[i] = b.Get<ulong>(s[i]);
        }

        var bone = new Vec3[ps.Count];
        using (var b = new Batcher())
        {
            var s = new int[ps.Count];
            for (int i = 0; i < ps.Count; i++)
                s[i] = Valid(arr[i]) ? b.Add(arr[i] + (ulong)(Offsets.HeadBone * 0x30) + 0x10, 12) : -1;
            if (!b.Flush()) return;
            for (int i = 0; i < ps.Count; i++) bone[i] = b.Get<Vec3>(s[i]);
        }

        for (int i = 0; i < ps.Count; i++)
        {
            var p = ps[i];
            p.Head = (bone[i].X == 0 && bone[i].Y == 0) ? p.Feet + new Vec3(0, 0, 70f) : bone[i];
            ps[i] = p;
        }
    }
}

