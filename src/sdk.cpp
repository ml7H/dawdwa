#include "sdk.h"
#include "offsets.h"
#include "log.h"
#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

static const char* kAlias[BONE_COUNT][6] = {
{ "head", "bip001 head", "j_head", "head_jnt", nullptr, nullptr },
{ "neck", "bip001 neck", "j_neck", "neck_jnt", nullptr, nullptr },
{ "chest", "spine2", "spine_02", "upperchest", "bip001 spine2", nullptr },
{ "pelvis", "hips", "pelvis", "bip001 pelvis", "j_hips", nullptr },
{ "lefthand", "left hand", "l hand", "hand_l", "bip001 l hand", nullptr },
{ "righthand", "right hand", "r hand", "hand_r", "bip001 r hand", nullptr },
{ "leftfoot", "left foot", "l foot", "foot_l", "bip001 l foot", nullptr },
{ "rightfoot", "right foot", "r foot", "foot_r", "bip001 r foot", nullptr },
};

std::string c_game::bone_name(c_memory& m, uintptr_t bone) {
uintptr_t sym = m.read<uintptr_t>(bone + off::BoneNameSymbol);
if (!m.valid_ptr(sym)) return {};
uint32_t len = m.read<uint32_t>(sym + off::SymbolLength);
if (!len || len > 48) return {};
uintptr_t txt = m.read<uintptr_t>(sym + off::SymbolText);
if (!m.valid_ptr(txt)) return {};
char buf[64]{};
if (!m.read_buf(txt, buf, len)) return {};
for (int i = 0; i < (int)len; ++i) buf[i] = (char)tolower((unsigned char)buf[i]);
return std::string(buf);
}

struct s_find { DWORD pid; HWND titled; HWND any; };

static BOOL CALLBACK enum_win(HWND h, LPARAM lp) {
s_find* f = reinterpret_cast<s_find*>(lp);
DWORD p = 0;
GetWindowThreadProcessId(h, &p);
if (p != f->pid) return TRUE;
if (!IsWindowVisible(h)) return TRUE;
if (!f->any) f->any = h;
if (!f->titled && GetWindowTextLengthW(h) > 0) f->titled = h;
return TRUE;
}

bool c_game::attach(const wchar_t* exe, const char* title) {
static c_memory m;
if (!m.attach(exe)) return false;
mem = &m;
s_find f{ m.pid, nullptr, nullptr };
EnumWindows(enum_win, reinterpret_cast<LPARAM>(&f));
hwnd = f.titled ? f.titled : f.any;
if (!hwnd) hwnd = FindWindowA(nullptr, title);
logline("janela jogo=0x%p", (void*)hwnd);
return hwnd != nullptr;
}

uintptr_t c_game::find_world() const {
static uintptr_t cached = 0;
if (cached && mem->valid_ptr(mem->read<uintptr_t>(cached + 8))) return cached;
uintptr_t r = mem->read<uintptr_t>(mem->base + off::RegRootRva);
if (!mem->valid_ptr(r)) { cached = 0; return 0; }
uintptr_t s = mem->read<uintptr_t>(r + 8);
if (!mem->valid_ptr(s)) { cached = 0; return 0; }
cached = r;
logline("registro ok root=0x%p", (void*)r);
return r;
}

bool c_game::read_pose(uintptr_t ent, uintptr_t actor, s_actor& out) const {
uintptr_t comps = mem->read<uintptr_t>(ent + off::EntityComponents);
if (!mem->valid_ptr(comps)) return false;
uintptr_t skel = 0;
for (int i = 0; i < 96; ++i) {
uintptr_t c = mem->read<uintptr_t>(comps + (uintptr_t)i * 8);
if (!mem->valid_ptr(c)) break;
if (mem->read<uintptr_t>(c + off::CompSkel) == actor) { skel = c; break; }
}
if (!skel) return false;
uintptr_t res = mem->read<uintptr_t>(actor + off::ActorRes);
if (!mem->valid_ptr(res)) return false;
uintptr_t begin = mem->read<uintptr_t>(res + off::PoseVector);
uintptr_t end = mem->read<uintptr_t>(res + off::PoseVector + 8);
if (!mem->valid_ptr(begin) || !mem->valid_ptr(end) || end <= begin) return false;
int n = (int)((end - begin) / off::BoneStride);
if (n > 128) n = 128;
if (n < 8) return false;

out.bones.assign(n, s_bone{});
for (int i = 0; i < n; ++i) {
uintptr_t b = begin + (uintptr_t)i * off::BoneStride;
vec3 p = mem->read<vec3>(b + off::BonePosition);
if (!finite3(p)) return false;
int parent = mem->read<int>(b + off::BoneParent);
out.bones[i].pos = p;
out.bones[i].parent = (parent >= 0 && parent < n) ? parent : -1;
out.bones[i].valid = true;
}

std::vector<std::string> names(n);
for (int i = 0; i < n; ++i) names[i] = bone_name(*mem, begin + (uintptr_t)i * off::BoneStride);
for (int id = 0; id < BONE_COUNT; ++id) {
for (int k = 0; k < 6 && out.idx[id] < 0; ++k) {
const char* al = kAlias[id][k];
if (!al) break;
for (int i = 0; i < n; ++i) if (!names[i].empty() && names[i].find(al) != std::string::npos) { out.idx[id] = i; break; }
}
}
if (out.idx[BONE_HEAD] < 0) {
int hi = 0; float hy = -1e30f;
for (int i = 0; i < n; ++i) if (out.bones[i].pos.y > hy) { hy = out.bones[i].pos.y; hi = i; }
out.idx[BONE_HEAD] = hi;
}
if (out.idx[BONE_LFOOT] < 0 || out.idx[BONE_RFOOT] < 0) {
int lo = 0; float ly = 1e30f;
for (int i = 0; i < n; ++i) if (out.bones[i].pos.y < ly) { ly = out.bones[i].pos.y; lo = i; }
if (out.idx[BONE_LFOOT] < 0) out.idx[BONE_LFOOT] = lo;
if (out.idx[BONE_RFOOT] < 0) out.idx[BONE_RFOOT] = lo;
}
return true;
}

bool c_game::update() {
static DWORD lastd = 0;
bool diag = (GetTickCount() - lastd) > 1000;
if (diag) lastd = GetTickCount();

actors.clear();
if (!mem || !mem->proc) { if (diag) logline("upd: sem processo"); return false; }

GetClientRect(hwnd, &rect);
width = rect.right - rect.left;
height = rect.bottom - rect.top;
if (width < 64 || height < 64) { if (diag) logline("upd: janela %dx%d", width, height); return false; }

world = find_world();
if (!world) return false;

uintptr_t sent = mem->read<uintptr_t>(world + 8);
if (!mem->valid_ptr(sent)) return false;

struct s_tmp { uintptr_t ent, actor; vec3 pos; };
std::vector<s_tmp> list;
uintptr_t node = mem->read<uintptr_t>(sent);
int scanned = 0;
while (mem->valid_ptr(node) && node != sent && scanned < 1024) {
uintptr_t next = mem->read<uintptr_t>(node + off::NodeNext);
uintptr_t comp = mem->read<uintptr_t>(node + off::NodeComp);
++scanned;
if (mem->valid_ptr(comp)) {
uintptr_t actor = mem->read<uintptr_t>(comp + off::CompActor);
uintptr_t ent = mem->read<uintptr_t>(comp + off::CompEntity);
if (mem->valid_ptr(actor) && mem->valid_ptr(ent)) {
uint32_t key = mem->read<uint32_t>(node + off::NodeKey);
uint32_t ser = mem->read<uint32_t>(actor + off::ActorSerial);
if (key == ser && (mem->read<uint8_t>(ent + off::EntInWorld) & 0x10)) {
int32_t ix = mem->read<int32_t>(ent + off::EntPosInt);
int32_t iy = mem->read<int32_t>(ent + off::EntPosInt + 4);
int32_t iz = mem->read<int32_t>(ent + off::EntPosInt + 8);
vec3 p;
p.x = mem->read<float>(ent + off::EntPosFrac);
p.y = mem->read<float>(ent + off::EntPosFrac + 4);
p.z = mem->read<float>(ent + off::EntPosFrac + 8);
if (ix != 0x7FFFFFFF) { p.x += (float)ix; p.y += (float)iy; p.z += (float)iz; }
if (finite3(p) && fabsf(p.x) < 5000.f && fabsf(p.y) < 5000.f && fabsf(p.z) < 5000.f) {
s_tmp t; t.ent = ent; t.actor = actor; t.pos = p;
list.push_back(t);
}
}
}
}
if (next == node) break;
node = next;
}
if (list.empty()) { if (diag) logline("upd: registro vazio scan=%d", scanned); return false; }

uintptr_t cam = 0;
for (auto& t : list) {
uintptr_t comps = mem->read<uintptr_t>(t.ent + off::EntityComponents);
if (!mem->valid_ptr(comps)) continue;
for (int i = 0; i < 64; ++i) {
uintptr_t c = mem->read<uintptr_t>(comps + (uintptr_t)i * 8);
if (!mem->valid_ptr(c)) break;
float f = mem->read<float>(c + off::CameraFov);
float cw = mem->read<float>(c + off::CameraDimensions);
float ch = mem->read<float>(c + off::CameraDimensions + 4);
if (f > 1.f && f < 179.f && cw > 16.f && cw < 20000.f && ch > 16.f && ch < 20000.f) { cam = c; break; }
}
if (cam) break;
}
if (!cam) { if (diag) logline("upd: camera nao achada list=%d", (int)list.size()); return false; }

float* vm = reinterpret_cast<float*>(&view);
if (!mem->read_buf(cam + off::CameraView, vm, sizeof(matrix))) return false;
if (!std::isfinite(view.m[3][3]) || fabsf(view.m[3][3] - 1.f) > 0.01f) return false;
fov = mem->read<float>(cam + off::CameraFov);
if (fov < 1.f || fov > 179.f) return false;

cam_pos.x = -(view.m[0][3] * view.m[0][0] + view.m[1][3] * view.m[1][0] + view.m[2][3] * view.m[2][0]);
cam_pos.y = -(view.m[0][3] * view.m[0][1] + view.m[1][3] * view.m[1][1] + view.m[2][3] * view.m[2][1]);
cam_pos.z = -(view.m[0][3] * view.m[0][2] + view.m[1][3] * view.m[1][2] + view.m[2][3] * view.m[2][2]);
cam_fwd = norm3(vec3{ -view.m[2][0], -view.m[2][1], -view.m[2][2] });

uintptr_t local_ent = 0;
uintptr_t ce = mem->read<uintptr_t>(mem->base + off::RegEngineRva);
if (mem->valid_ptr(ce)) {
uintptr_t ig = mem->read<uintptr_t>(ce + 0x58);
uintptr_t cp = mem->valid_ptr(ig) ? mem->read<uintptr_t>(ig + 0x58) : 0;
uintptr_t ai = mem->valid_ptr(cp) ? mem->read<uintptr_t>(cp + off::CamMgrLocal) : 0;
uintptr_t c2 = mem->valid_ptr(ai) ? mem->read<uintptr_t>(ai + 0x18) : 0;
local_ent = mem->valid_ptr(c2) ? mem->read<uintptr_t>(c2 + off::CompEntity) : 0;
}
if (!mem->valid_ptr(local_ent)) {
float best = 1e9f;
for (auto& t : list) { float d = len3(sub3(t.pos, cam_pos)); if (d < best) { best = d; local_ent = t.ent; } }
}
local = local_ent;

int poses = 0;
for (auto& t : list) {
s_actor a;
a.addr = t.ent;
a.world = t.pos;
a.dist = len3(sub3(t.pos, cam_pos)) / 100.f;
a.local = (t.ent == local_ent);
if (a.local) continue;
read_pose(t.ent, t.actor, a);
if (a.bones.empty() || a.idx[BONE_HEAD] < 0) {
a.bones.clear();
a.bones.resize(2);
a.bones[0].pos = vec3{ t.pos.x, t.pos.y + 62.f, t.pos.z };
a.bones[0].parent = 1; a.bones[0].valid = true;
a.bones[1].pos = t.pos; a.bones[1].parent = -1; a.bones[1].valid = true;
a.idx[BONE_HEAD] = 0; a.idx[BONE_LFOOT] = 1; a.idx[BONE_RFOOT] = 1;
} else ++poses;
vec2 tmp;
a.visible = w2s(a.bones[a.idx[BONE_HEAD]].pos, tmp);
actors.push_back(std::move(a));
}
if (diag) logline("upd: list=%d atores=%d poses=%d fov=%.1f", (int)list.size(), (int)actors.size(), poses, fov);
return !actors.empty();
}

bool c_game::w2s(const vec3& p, vec2& out) const {
float cx = view.m[0][0] * p.x + view.m[0][1] * p.y + view.m[0][2] * p.z + view.m[0][3];
float cy = view.m[1][0] * p.x + view.m[1][1] * p.y + view.m[1][2] * p.z + view.m[1][3];
float cw = view.m[3][0] * p.x + view.m[3][1] * p.y + view.m[3][2] * p.z + view.m[3][3];
if (cw < 0.05f) return false;
float nx = cx / cw, ny = cy / cw;
if (nx < -1.4f || nx > 1.4f || ny < -1.4f || ny > 1.4f) return false;
out.x = (nx * 0.5f + 0.5f) * (float)width;
out.y = (-ny * 0.5f + 0.5f) * (float)height;
return true;
}

float c_game::fov_between(const vec3& p) const {
vec3 d = norm3(sub3(p, cam_pos));
float dot = d.x * cam_fwd.x + d.y * cam_fwd.y + d.z * cam_fwd.z;
dot = std::clamp(dot, -1.f, 1.f);
return acosf(dot) * 57.29577951f;
}

vec3 c_game::bone_pos(const s_actor& a, int id) const {
if (id < 0 || id >= BONE_COUNT) return a.world;
int i = a.idx[id];
if (i < 0 || i >= (int)a.bones.size()) return a.world;
return a.bones[i].pos;
}

bool c_game::bone_screen(const s_actor& a, int id, vec2& out) const {
if (id < 0 || id >= BONE_COUNT) return false;
int i = a.idx[id];
if (i < 0 || i >= (int)a.bones.size()) return false;
return w2s(a.bones[i].pos, out);
}

std::string c_game::bone_name(c_memory& m, uintptr_t off) const {
    return const_cast<c_game*>(this)->bone_name(m, off);
}
