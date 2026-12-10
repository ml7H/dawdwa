#include "sdk.h"
#include "offsets.h"
#include <cmath>
#include <vector>
#include <cstring>

void logline(const char* fmt, ...);

struct ent_t { uintptr_t addr; vec3 pos; };
static std::vector<ent_t> g_ents;

static const uintptr_t kMat = 0x58;
static const uintptr_t kMatStride = 0xC;

static bool ptr_ok(uintptr_t v) { return v > 0x10000 && v < 0x00007FFFFFFFFFFFULL && (v & 7) == 0; }
static float vd(const vec3& a, const vec3& b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
static vec3  vm(const vec3& v, float s) { return vec3{ v.x*s, v.y*s, v.z*s }; }
static vec3  vs(const vec3& a, const vec3& b) { return vec3{ a.x-b.x, a.y-b.y, a.z-b.z }; }
static vec3  va(const vec3& a, const vec3& b) { return vec3{ a.x+b.x, a.y+b.y, a.z+b.z }; }
static vec3  vc(const vec3& a, const vec3& b) { return vec3{ a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x }; }
static float vl(const vec3& v) { return sqrtf(vd(v, v)); }
static bool  vf(const vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
static vec3  vn(const vec3& v) { float l = vl(v); return l > 0.0001f ? vm(v, 1.f / l) : vec3{0,0,0}; }
static vec3  vrd(c_memory* m, uintptr_t a) { vec3 v{}; v.x = m->read<float>(a); v.y = m->read<float>(a + 4); v.z = m->read<float>(a + 8); return v; }

static bool pos_sane(const vec3& p)
{
    if (!vf(p)) return false;
    if (p.x == 0.f && p.y == 0.f && p.z == 0.f) return false;
    if (fabsf(p.x) > 300000.f || fabsf(p.y) > 300000.f || fabsf(p.z) > 300000.f) return false;
    return true;
}

static void make_view(float out[4][4], const vec3& R, const vec3& U, const vec3& F, const vec3& cp)
{
    vec3 r = vn(R), u = vn(U), f = vn(F);
    out[0][0]=r.x; out[0][1]=r.y; out[0][2]=r.z; out[0][3]=-vd(r,cp);
    out[1][0]=u.x; out[1][1]=u.y; out[1][2]=u.z; out[1][3]=-vd(u,cp);
    out[2][0]=f.x; out[2][1]=f.y; out[2][2]=f.z; out[2][3]=-vd(f,cp);
    out[3][0]=f.x; out[3][1]=f.y; out[3][2]=f.z; out[3][3]=-vd(f,cp);
}

static bool chain_pos(c_memory* m, uintptr_t node, vec3& out)
{
    uintptr_t actor = m->read<uintptr_t>(node + ChActorInstance);
    if (!ptr_ok(actor)) return false;
    uintptr_t props = m->read<uintptr_t>(actor + ChActorProps);
    if (!ptr_ok(props)) return false;
    uintptr_t comp = m->read<uintptr_t>(props + ChActorComp);
    if (!ptr_ok(comp)) return false;
    uintptr_t ent = m->read<uintptr_t>(comp + ChIEntity);
    if (!ptr_ok(ent)) return false;
    uintptr_t tr = m->read<uintptr_t>(ent + EntTransform);
    if (!ptr_ok(tr)) return false;
    out = vrd(m, tr + EntPos);
    return pos_sane(out);
}

static int score_area(c_memory* m, uintptr_t area, const vec3& cp)
{
    int score = 0;
    for (uintptr_t off = 0; off < 0x600; off += 8)
    {
        uintptr_t vec = m->read<uintptr_t>(area + off);
        if (!ptr_ok(vec)) continue;
        uintptr_t a = m->read<uintptr_t>(vec), b = m->read<uintptr_t>(vec + 8);
        if (!ptr_ok(a) || !ptr_ok(b) || b <= a || (b - a) > 0x8000 || ((b - a) & 7)) continue;
        size_t cnt = (b - a) / 8; if (cnt > 32) cnt = 32;
        int good = 0, prox = 0;
        for (size_t i = 0; i < cnt && good < 4; ++i)
        {
            uintptr_t node = m->read<uintptr_t>(a + i * 8);
            if (!ptr_ok(node)) continue;
            vec3 p{};
            if (!chain_pos(m, node, p)) continue;
            ++good;
            if (vl(vs(p, cp)) < 5000.f) ++prox;
        }
        score += prox * 4 + good;
    }
    return score;
}

uintptr_t c_game::find_area() const
{
    if (!ptr_ok(m_cp)) { logline("area: sem cp"); return 0; }
    uintptr_t best = 0; int bs = 0;
    for (uintptr_t off = 0; off < 0x1000; off += 8)
    {
        uintptr_t p = mem->read<uintptr_t>(m_cp + off);
        if (!ptr_ok(p)) continue;
        uintptr_t cand[2];
        cand[0] = p;
        cand[1] = mem->read<uintptr_t>(p + ChIArea);
        for (int k = 0; k < 2; ++k)
        {
            if (!ptr_ok(cand[k])) continue;
            int s = score_area(mem, cand[k], cam_pos);
            if (s > 0) logline("area: cp+0x%llX[%d]=0x%llX score=%d",
                (unsigned long long)off, k, (unsigned long long)cand[k], s);
            if (s > bs) { bs = s; best = cand[k]; }
        }
    }
    if (best) logline("area: ESCOLHIDA 0x%llX score=%d", (unsigned long long)best, bs);
    else     logline("area: nenhuma area valida");
    return best;
}

void c_game::build_entities() const
{
    g_ents.clear();
    if (!ptr_ok(m_area)) return;
    uintptr_t a = mem->read<uintptr_t>(m_area), b = mem->read<uintptr_t>(m_area + 8);
    if (!ptr_ok(a) || !ptr_ok(b) || b <= a || (b - a) > 0x20000) { m_area = 0; return; }
    size_t cnt = (b - a) / 8; if (cnt > 512) cnt = 512;
    for (size_t i = 0; i < cnt; ++i)
    {
        uintptr_t node = mem->read<uintptr_t>(a + i * 8);
        if (!ptr_ok(node)) continue;
        vec3 p{};
        if (!chain_pos(mem, node, p)) continue;
        if (vl(vs(p, cam_pos)) > 40000.f) continue;
        ent_t e{}; e.addr = node; e.pos = p;
        g_ents.push_back(e);
    }
    static int n = 0; if (n++ % 120 == 0) logline("ent: cnt=%zu validos=%zu", cnt, g_ents.size());
}

bool c_game::update()
{
    actors.clear();
    if (!mem || !mem->proc) return false;

    GetClientRect(hwnd, &rect);
    width = rect.right - rect.left;
    height = rect.bottom - rect.top;
    if (width < 64 || height < 64) return false;

    static const std::vector<uintptr_t> kEmpty;
    uintptr_t cam = find_camera(kEmpty);
    if (!cam) return false;

    cam_pos = vrd(mem, cam + CamPosX);
    if (!vf(cam_pos)) return false;

    vec3 row[3]; bool ok = true;
    for (int i = 0; i < 3; ++i)
    {
        row[i] = vrd(mem, cam + kMat + kMatStride * (uintptr_t)i);
        float l = vl(row[i]);
        if (!vf(row[i]) || l < 0.8f || l > 1.25f) ok = false;
    }
    if (ok)
        for (int i = 0; i < 3; ++i)
            for (int j = i + 1; j < 3; ++j)
                if (fabsf(vd(row[i], row[j])) > 0.08f) ok = false;
    if (!ok) { static int n = 0; if (n++ % 300 == 0) logline("upd: matriz invalida"); return false; }
    probe(0);

    fov = mem->read<float>(cam + m_cam_fov);
    if (fov < 1.f || fov > 179.f) fov = 90.f;

    matrix tmp{};
    vec3 F = row[0];
    make_view(tmp.m, row[2], row[1], vn(F), cam_pos);
    vec2 probe{};
    view = tmp;
    if (!w2s(va(cam_pos, vm(vn(F), 300.f)), probe))
        F = vm(row[0], -1.f);

    vec3 U = row[1];
    if (U.y < 0.f) U = vm(U, -1.f);
    vec3 Fn = vn(F);
    vec3 R = vn(vc(U, Fn));
    U = vn(U);

    make_view(view.m, R, U, Fn, cam_pos);
    cam_fwd = Fn;

    static int st = 0;
    if (st++ % 120 == 0)
        logline("view: F=(%.3f %.3f %.3f) U=(%.3f %.3f %.3f) R=(%.3f %.3f %.3f) cp=0x%llX",
            Fn.x, Fn.y, Fn.z, U.x, U.y, U.z, R.x, R.y, R.z, (unsigned long long)m_cp);

    static int tries = 0;
    if (!ptr_ok(m_area))
    {
        if (tries++ % 60 == 0) m_area = find_area();
        if (!ptr_ok(m_area)) return true;
    }

    build_entities();

    for (auto& e : g_ents)
    {
        s_actor a{};
        a.addr = e.addr;
        a.world = e.pos;
        a.dist = vl(vs(e.pos, cam_pos)) / 100.f;

        vec2 s{};
        if (!w2s(e.pos, s)) continue;

        vec3 head = e.pos; head.z += 75.f;
        a.bones.resize(2);
        a.bones[0].pos = e.pos;  a.bones[0].parent = -1; a.bones[0].valid = true;
        a.bones[1].pos = head;   a.bones[1].parent = 0;  a.bones[1].valid = true;
        for (int b = 0; b < BONE_COUNT; ++b) a.idx[b] = (b % 2 == 0) ? 0 : 1;

        actors.push_back(a);
    }
    return true;
}
