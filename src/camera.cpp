#include "sdk.h"
#include "offsets.h"
#include <cmath>
#include <cstdarg>

void logline(const char* fmt, ...);

uintptr_t c_game::find_camera(const std::vector<uintptr_t>& list) const
{
    (void)list;
    auto canon = [](uintptr_t v) { return v > 0x10000 && v < 0x00007FFFFFFFFFFFULL && (v & 7) == 0; };

    auto cam_ok = [&](uintptr_t c) -> uintptr_t
    {
        if (!canon(c)) return 0;
        float x = mem->read<float>(c + CamPosX);
        float y = mem->read<float>(c + CamPosX + 4);
        float z = mem->read<float>(c + CamPosX + 8);
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return 0;
        if (std::fabs(x) > 300000.f || std::fabs(y) > 300000.f || std::fabs(z) > 300000.f) return 0;
        if (x == 0.f && y == 0.f && z == 0.f) return 0;
        float f = mem->read<float>(c + CamFov);
        if (f > 10.f && f < 180.f) return CamFov;
        f = mem->read<float>(c + CamFovFallback);
        if (f > 10.f && f < 180.f) return CamFovFallback;
        return 0;
    };

    if (m_cam)
    {
        uintptr_t fo = cam_ok(m_cam);
        if (fo) { m_cam_fov = fo; return m_cam; }
        m_cam = 0;
    }

    const uintptr_t slots[2] = { mem->base + CE_SLOT_RVA, mem->base + 0x65F7AD0 };
    for (int s = 0; s < 2; ++s)
    {
        uintptr_t ce = mem->read<uintptr_t>(slots[s]);
        if (!canon(ce)) continue;
        uintptr_t ig = mem->read<uintptr_t>(ce + OffIGameplay);
        if (!canon(ig)) continue;
        uintptr_t cp = mem->read<uintptr_t>(ig + OffClientPlayer);
        if (!canon(cp)) continue;
        uintptr_t cam = mem->read<uintptr_t>(cp + OffCamera);
        uintptr_t fo = cam_ok(cam);
        if (!fo) continue;
        m_ce = ce; m_ig = ig; m_cp = cp; m_cam = cam; m_cam_fov = fo;
        logline("cam: OK slot=%d ce=0x%llX ig=0x%llX cp=0x%llX cam=0x%llX fov=+0x%llX",
            s, (unsigned long long)ce, (unsigned long long)ig,
            (unsigned long long)cp, (unsigned long long)cam, (unsigned long long)fo);
        build_entities();
        return cam;
    }

    static int n = 0;
    if (n++ % 120 == 0)
        logline("cam: nenhum slot valido base=0x%llX", (unsigned long long)mem->base);
    return 0;
}
