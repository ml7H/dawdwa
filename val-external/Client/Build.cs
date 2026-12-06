using System.Text;

namespace RuntimeBrokerSvc;

internal static class Build
{
    public const uint Seed = 0x5A17C0DE;
    public static readonly uint Magic = 0xC0DE0000u | (Seed & 0xFFFF);
    public static readonly uint DeviceType = 0x8000u | (Seed & 0x7FFF);

    private static uint Mix(uint x) => unchecked((x * 2654435761u) >> 13) ^ unchecked(x * 40503u);

    public static uint Ioctl(uint n) =>
        (DeviceType << 16) | ((uint)(0x800 | (Mix(Seed + n) & 0x3FF)) << 2);

    public static string DevicePath()
    {
        uint rng = Seed;
        char Next() { rng = unchecked(rng * 1103515245u + 12345u); return "0123456789ABCDEF"[(int)((rng >> 16) & 0xF)]; }
        var sb = new StringBuilder(@"\\.\{");
        int[] g = { 8, 4, 4, 4, 12 };
        for (int i = 0; i < g.Length; i++) { if (i > 0) sb.Append('-'); for (int j = 0; j < g[i]; j++) sb.Append(Next()); }
        return sb.Append('}').ToString();
    }
}

