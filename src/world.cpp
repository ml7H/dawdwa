#include "sdk.h"
#include "offsets.h"
#include "log.h"
#include <windows.h>
#include <vector>
#include <algorithm>
#include <cstring>

static uintptr_t g_cached = 0;
static DWORD g_cached_at = 0;

static bool in_mod(uintptr_t p, uintptr_t lo, uintptr_t hi) { return p >= lo && p < hi; }

uintptr_t scan_world(c_memory& m) {
logline("scan_world: entrada proc=0x%p base=0x%p tam=0x%zX", (void*)m.proc, (void*)m.base, m.mod_size);
if (!m.proc || !m.base || !m.mod_size) return 0;
if (GetTickCount() - g_cached_at < 3000) return g_cached;

const uintptr_t lo = m.base;
const uintptr_t hi = m.base + m.mod_size;

std::vector<uint8_t> buf(1 << 20);
uintptr_t best_obj = 0;
int best = 0, matches = 0;

MEMORY_BASIC_INFORMATION mbi{};
uintptr_t a = lo;
while (a < hi) {
if (!VirtualQueryEx(m.proc, (LPCVOID)a, &mbi, sizeof(mbi))) break;
uintptr_t rb = (uintptr_t)mbi.BaseAddress;
uintptr_t re = rb + mbi.RegionSize;
if (re <= a) break;
bool rw = (mbi.State == MEM_COMMIT) &&
(mbi.Protect & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE)) != 0;
if (rw) {
uintptr_t s = a, e = std::min(hi, re);
while (s < e) {
size_t want = (size_t)std::min<uintptr_t>(buf.size(), e - s);
SIZE_T got = 0;
if (ReadProcessMemory(m.proc, (LPCVOID)s, buf.data(), want, &got) && got >= 8) {
for (size_t off = 0; off + 8 <= got; off += 8) {
uintptr_t obj;
memcpy(&obj, buf.data() + off, 8);
if (!in_mod(obj, lo, hi)) continue;
uintptr_t vt = m.read<uintptr_t>(obj);
if (!in_mod(vt, lo, hi)) continue;

int score = 1;
uintptr_t level = m.read<uintptr_t>(obj + off::WorldLevelsHead);
if (m.valid_ptr(level) && level != obj) ++score;
uintptr_t area = level ? m.read<uintptr_t>(level + off::LevelRootArea) : 0;
if (m.valid_ptr(area) && area != obj) ++score;
uintptr_t actor = area ? m.read<uintptr_t>(area + off::AreaEntitiesHead) : 0;
if (m.valid_ptr(actor) && actor != obj) ++score;
uintptr_t tr = actor ? m.read<uintptr_t>(actor + off::EntityTransform) : 0;
if (m.valid_ptr(tr) && tr != obj) ++score;
uintptr_t cache = tr ? m.read<uintptr_t>(tr + off::PoseCache) : 0;
if (m.valid_ptr(cache) && cache != obj) ++score;
uintptr_t arr = cache ? m.read<uintptr_t>(cache + off::PoseVector) : 0;
if (m.valid_ptr(arr) && arr != obj) ++score;
vec3 bp{};
if (arr) bp = m.read<vec3>(arr + off::BonePosition);
if (finite3(bp)) ++score;

if (score >= 5) ++matches;
if (score > best) { best = score; best_obj = obj; }
}
}
s += want;
}
}
a = re;
}

g_cached_at = GetTickCount();
if (best_obj) {
uintptr_t level = m.read<uintptr_t>(best_obj + off::WorldLevelsHead);
uintptr_t area = level ? m.read<uintptr_t>(level + off::LevelRootArea) : 0;
uintptr_t actor = area ? m.read<uintptr_t>(area + off::AreaEntitiesHead) : 0;
uintptr_t tr = actor ? m.read<uintptr_t>(actor + off::EntityTransform) : 0;
uintptr_t cache = tr ? m.read<uintptr_t>(tr + off::PoseCache) : 0;
uintptr_t arr = cache ? m.read<uintptr_t>(cache + off::PoseVector) : 0;
logline("scan_world: obj=0x%p score=%d matches=%d vt=0x%p level=0x%p area=0x%p actor=0x%p tr=0x%p cache=0x%p arr=0x%p",
(void*)best_obj, best, matches, (void*)m.read<uintptr_t>(best_obj),
(void*)level, (void*)area, (void*)actor, (void*)tr, (void*)cache, (void*)arr);
} else {
logline("scan_world: nada (mod 0x%p tam 0x%zX)", (void*)lo, m.mod_size);
}

if (best >= 5) { g_cached = best_obj; return best_obj; }
g_cached = 0;
return 0;
}

