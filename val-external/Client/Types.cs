namespace RuntimeBrokerSvc;

internal struct Vec3
{
    public float X, Y, Z;
    public Vec3(float x, float y, float z) { X = x; Y = y; Z = z; }
    public static Vec3 operator +(Vec3 a, Vec3 b) => new(a.X + b.X, a.Y + b.Y, a.Z + b.Z);
    public static Vec3 operator -(Vec3 a, Vec3 b) => new(a.X - b.X, a.Y - b.Y, a.Z - b.Z);
    public float Dot(Vec3 b) => X * b.X + Y * b.Y + Z * b.Z;
}

internal struct Vec2 { public float X, Y; }

internal static class W2S
{
    public static bool Convert(Vec3 world, Vec3 cam, Vec3 rot, float fov, int w, int h, out Vec2 s)
    {
        s = default;
        float p = rot.X * (MathF.PI / 180f), y = rot.Y * (MathF.PI / 180f);
        float cp = MathF.Cos(p), sp = MathF.Sin(p), cy = MathF.Cos(y), sy = MathF.Sin(y);

        var fwd = new Vec3(cp * cy, cp * sy, sp);
        var right = new Vec3(sy, -cy, 0f);
        var up = new Vec3(-sp * cy, -sp * sy, cp);

        var d = world - cam;
        float dz = d.Dot(fwd), dx = d.Dot(right), dy = d.Dot(up);
        if (dz < 0.1f) return false;

        float th = MathF.Tan(fov * 0.5f * (MathF.PI / 180f));
        float tv = th / ((float)w / h);
        float cx = w * 0.5f, cyy = h * 0.5f;

        s.X = cx + (dx / (dz * th)) * cx;
        s.Y = cyy - (dy / (dz * tv)) * cyy;
        return true;
    }
}

