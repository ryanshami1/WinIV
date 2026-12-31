#include "anim.h"
#include <algorithm>
#include <cmath>

namespace iv {
Quat operator*(Quat a, Quat b) { return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z}; }
Quat back(Quat q) { return {-q.x, -q.y, -q.z, q.w}; }
Quat unit(Quat q) { float l = std::sqrt(dot(q, q)); return l > 1e-4f ? Quat{q.x / l, q.y / l, q.z / l, q.w / l} : Quat{}; }
Quat mix(Quat a, Quat b, float t) { float d = dot(a, b); if (d < 0) { b = {-b.x, -b.y, -b.z, -b.w}; d = -d; } float p = 1 - t, q = t; if (d < 0.9995f) { float k = std::acos(d), s = std::sin(k); p = std::sin(p * k) / s; q = std::sin(q * k) / s; } return unit({a.x * p + b.x * q, a.y * p + b.y * q, a.z * p + b.z * q, a.w * p + b.w * q}); }
Quat around(Vec3 a, float t) { float s = std::sin(t / 2); return {a.x * s, a.y * s, a.z * s, std::cos(t / 2)}; }
Quat between(Vec3 a, Vec3 b) { Vec3 c = cross(a, b); return unit({c.x, c.y, c.z, 1 + dot(a, b)}); }
Vec3 turn(Quat q, Vec3 v) { Vec3 u{q.x, q.y, q.z}, t = cross(u, v) * 2.f; return v + t * q.w + cross(u, t); }
Matrix place(Vec3 p, Quat q) { float x = q.x, y = q.y, z = q.z, w = q.w; return {{{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), p.x}, {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), p.y}, {2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y), p.z}}}; }
Quat turnOf(const Matrix& a) {
    auto& m = a.m; float t = m[0][0] + m[1][1] + m[2][2]; if (t > 0) { float s = std::sqrt(t + 1) * 2; return unit({(m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s, s / 4}); }
    if (m[0][0] > m[1][1] && m[0][0] > m[2][2]) { float s = std::sqrt(1 + m[0][0] - m[1][1] - m[2][2]) * 2; return unit({s / 4, (m[0][1] + m[1][0]) / s, (m[0][2] + m[2][0]) / s, (m[2][1] - m[1][2]) / s}); }
    if (m[1][1] > m[2][2]) { float s = std::sqrt(1 + m[1][1] - m[0][0] - m[2][2]) * 2; return unit({(m[0][1] + m[1][0]) / s, s / 4, (m[1][2] + m[2][1]) / s, (m[0][2] - m[2][0]) / s}); }
    float s = std::sqrt(1 + m[2][2] - m[0][0] - m[1][1]) * 2; return unit({(m[0][2] + m[2][0]) / s, (m[1][2] + m[2][1]) / s, s / 4, (m[1][0] - m[0][1]) / s});
}
Matrix undo(const Matrix& a) { Matrix o; for (int i = 0; i < 3; i++) { o.m[i][3] = 0; for (int j = 0; j < 3; j++) { o.m[i][j] = a.m[j][i]; o.m[i][3] -= a.m[j][i] * a.m[j][3]; } } return o; }

// Clips ------------------------------------------------------------------------------
static uint32_t keyOf(int track, int id) { return uint32_t(track) << 16 | uint32_t(id & 0xFFFF); }
Clip::Clip(std::shared_ptr<Resource> res, size_t a) : at(a), r(std::move(res)) {
    auto& v = r->v; frames = std::max(1, int(v.u16(a + 8))); per = std::max(1, int(v.u16(a + 10))); duration = v.f32(a + 12); name = r->str(a + 28); if (auto k = name.rfind('/'); k != std::string::npos) name = name.substr(k + 1); if (auto k = name.find(".anim"); k != std::string::npos) name.erase(k, 5);
    for (size_t b : r->list(a + 20)) { auto& block = blocks.emplace_back(); for (size_t c : r->list(b)) { auto& l = block[keyOf(v.u8(c), v.u16(c + 2))]; l.clear(); for (size_t k = 0; k < 4; k++) if (auto q = r->ptr(c + 4 + 4 * k)) {
        size_t x = *q; Channel h; h.kind = v.u8(x + 5); auto d = r->ptr(x + 8);
        if (h.kind == 4) h.fixed.x = v.f32(x + 8); else if (h.kind == 9 || h.kind == 13) { if (d) h.fixed = {v.f32(*d), v.f32(*d + 4), v.f32(*d + 8), v.f32(*d + 12)}; } else if (h.kind == 1) { if (d) { h.data = *d; h.n = v.u16(x + 12); } }
        else if (h.kind == 6) { h.width = v.u32(x + 12); h.scale = v.f32(x + 20); h.offset = v.f32(x + 24); if (d && h.width <= 32) { h.data = *d; h.n = v.u32(x + 16); } } l.push_back(h); } } }
}
std::vector<std::pair<int, int>> Clip::keys() const { std::vector<std::pair<int, int>> o; if (!blocks.empty()) for (auto& [k, c] : blocks[0]) o.push_back({int(k >> 16), int(k & 0xFFFF)}); std::sort(o.begin(), o.end()); return o; }
bool Clip::body() const { for (auto& [t, id] : keys()) if (t == track::rotation && id) return true; return false; }
float Clip::value(const Channel& c, int i) const {
    if (c.kind == 1) return c.n ? r->v.f32(c.data + 4 * std::min(size_t(i), c.n - 1)) : 0; if (c.kind != 6) return c.fixed.x; if (!c.width || !c.n) return c.offset;
    size_t bit = std::min(size_t(i), c.n - 1) * c.width, byte = c.data + (bit >> 3); uint64_t raw = 0; for (size_t k = 0; k < 5; k++) raw |= uint64_t(r->v.u8(byte + k)) << (8 * k); return float((raw >> (bit & 7)) & ((uint64_t(1) << c.width) - 1)) * c.scale + c.offset;
}
std::optional<Quat> Clip::raw(int f, int t, int id) const {
    if (blocks.empty()) return {}; f = std::clamp(f, 0, frames - 1); size_t b = std::min(size_t(f / per), blocks.size() - 1); auto i = blocks[b].find(keyOf(t, id)); if (i == blocks[b].end() || i->second.empty()) return {}; auto& l = i->second; if (l[0].kind == 9 || l[0].kind == 13) return l[0].fixed;
    float o[4] = {}; for (size_t k = 0; k < l.size(); k++) o[k] = value(l[k], f - int(b) * per); return Quat{o[0], o[1], o[2], o[3]};
}
std::optional<Vec3> Clip::vector(float t, int k, int id) const { int i = int(std::floor(t)); float a = t - float(i); auto x = raw(i, k, id); if (!x) return {}; Vec3 p{x->x, x->y, x->z}; if (a > 0) if (auto y = raw(i + 1, k, id)) p = p + (Vec3{y->x, y->y, y->z} - p) * a; return p; }
std::optional<Quat> Clip::rotation(float t, int k, int id) const { int i = int(std::floor(t)); float a = t - float(i); auto x = raw(i, k, id); if (!x) return {}; Quat q = *x; if (a > 0) if (auto y = raw(i + 1, k, id)) { float s = dot(q, *y) < 0 ? -a : a, b = 1 - a; q = {q.x * b + y->x * s, q.y * b + y->y * s, q.z * b + y->z * s, q.w * b + y->w * s}; } return unit(q); }
std::vector<Clip> Clip::open(const Data& d) { auto r = Resource::open(d); if (!r || r->type != 1) throw Problem("This file can't be read as animations."); std::vector<Clip> o; for (auto& [h, a] : r->dictionary()) o.emplace_back(r, a); std::sort(o.begin(), o.end(), [](auto& a, auto& b) { return a.name < b.name; }); return o; }

// Bones ------------------------------------------------------------------------------
Skeleton::Skeleton(std::vector<Bone> b) : bones(std::move(b)) {
    for (auto& x : bones) { auto l = place(x.at, x.turn); bind.push_back(x.parent >= 0 ? bind[size_t(x.parent)] * l : l); } for (auto& m : bind) inverse.push_back(undo(m)); std::map<int, size_t> at; for (size_t i = 0; i < bones.size(); i++) at.emplace(bones[i].id, i);
    // The animations leave out the helper bones that shape shoulders, sleeves and calves, so they are worked out here. They hang off the bone above the limb they follow, so each is tied to that limb's own frame instead.
    auto tie = [&](int id, size_t l, float swing, float twist, int end) { auto r = at.find(id); if (r != at.end() && bones[l].parent >= 0) helpers.push_back({r->second, l, end, swing, twist, inverse[l] * bind[r->second]}); };
    auto limb = [&](int id, int l, float swing, float twist) { if (auto q = at.find(l); q != at.end()) tie(id, q->second, swing, twist, -1); }; auto follow = [&](int id, int end, float share) { if (auto e = at.find(end); e != at.end() && bones[e->second].parent >= 0) tie(id, size_t(bones[e->second].parent), 1, share, int(e->second)); };
    limb(14496, 1217, 0.5f, 0); limb(14752, 1224, 0.5f, 0); limb(15857, 1217, 1, 0.4f); limb(15873, 1224, 1, 0.4f); follow(14497, 1219, 0.6f); follow(14753, 1232, 0.6f); follow(14512, 420, 0.4f); follow(14768, 425, 0.4f);
}
Skeleton Skeleton::read(const Resource& r, size_t d) {
    std::vector<Bone> o; auto s = r.ptr(d + 12); auto b = s ? r.ptr(*s) : std::nullopt; if (!b) return {}; auto& v = r.v;
    for (size_t i = 0; i < v.u16(*s + 0x14); i++) { size_t k = *b + i * 0xE0; auto up = r.ptr(k + 0x10); size_t parent = up && *up >= *b ? (*up - *b) / 0xE0 : i; Quat q{v.f32(k + 0x40), v.f32(k + 0x44), v.f32(k + 0x48), v.f32(k + 0x4C)}; o.push_back({r.str(k), v.u16(k + 0x16), parent < i ? int(parent) : -1, {v.f32(k + 0x20), v.f32(k + 0x24), v.f32(k + 0x28)}, dot(q, q) > 1e-4f ? unit(q) : Quat{}}); } return Skeleton(std::move(o));
}
int Skeleton::find(const std::string& n) const { for (size_t i = 0; i < bones.size(); i++) if (bones[i].name == n) return int(i); return -1; }
/// Splits a rotation into a swing and a twist about the bone's own first direction.
static std::pair<Quat, float> split(Quat d) { float l = std::sqrt(d.x * d.x + d.w * d.w); if (l < 1e-4f) return {d, 0.f}; const float pi = 3.14159265f; float a = 2 * std::atan2(d.x, d.w); if (a > pi) a -= 2 * pi; else if (a < -pi) a += 2 * pi; return {d * back({d.x / l, 0, 0, d.w / l}), a}; }
std::vector<std::pair<Vec3, Quat>> Skeleton::locals(const Doing& d) const {
    std::vector<char> high(bones.size()); if (d.above) for (size_t i = 0; i < bones.size(); i++) high[i] = lower(bones[i].name).find("spine1") != std::string::npos || (bones[i].parent >= 0 && high[size_t(bones[i].parent)]);
    std::vector<std::pair<Vec3, Quat>> o; o.reserve(bones.size()); for (auto& b : bones) { Vec3 p = b.at; Quat q = b.turn; if (high[o.size()]) { if (auto x = d.above->vector(d.when, track::position, b.id)) p = *x; if (auto x = d.above->rotation(d.when, track::rotation, b.id)) q = *x; } else for (auto c : d.clips) { if (auto x = c->vector(d.t, track::position, b.id)) p = *x; if (auto x = c->rotation(d.t, track::rotation, b.id)) q = *x; } o.push_back({p, q}); } return o;
}
std::vector<Matrix> Skeleton::pose(const std::vector<const Clip*>& clips, float t, const Clip* above, float when) const { return pose(Doing{clips, t, above, when}, nullptr, 0); }
bool Skeleton::fineFace() const { return std::any_of(bones.begin(), bones.end(), [](auto& b) { return b.id == 43283; }); }
std::vector<Matrix> Skeleton::pose(const Doing& now, const Doing* before, float left, const std::map<std::string, std::pair<Quat, float>>& limbs, const std::vector<Shaping>& face) const {
    auto l = locals(now); if (before && left > 0) { auto o = locals(*before); for (size_t i = 0; i < l.size(); i++) { l[i].first = l[i].first + (o[i].first - l[i].first) * left; l[i].second = mix(l[i].second, o[i].second, left); } }
    std::vector<Matrix> g; std::vector<Quat> way; g.reserve(l.size()); way.reserve(l.size()); std::vector<char> head(face.empty() ? 0 : bones.size());
    for (size_t i = 0; i < bones.size(); i++) { auto& b = bones[i]; auto [p, q] = l[i];
        // The bones of the face are everything that hangs off the head.
        if (!face.empty() && b.parent >= 0) { size_t up = size_t(b.parent); head[i] = head[up] || bones[up].name == "Char_Head"; } if (!face.empty() && head[i]) { Vec3 dp; float wp = 0, wq = 0; Quat dq{0, 0, 0, 0}; for (auto& [c, t, w] : face) { if (w <= 0.001f) continue; if (auto x = c->vector(t, track::position, b.id)) { dp = dp + *x * w; wp += w; } if (auto x = c->rotation(t, track::rotation, b.id)) { float s = dot(*x, q) < 0 ? -w : w; dq = {dq.x + x->x * s, dq.y + x->y * s, dq.z + x->z * s, dq.w + x->w * s}; wq += w; } } if (wp > 0.001f) p = p + (dp * (1 / wp) - p) * std::min(1.f, wp); if (wq > 0.001f && dot(dq, dq) > 1e-8f) q = mix(q, unit(dq), std::min(1.f, wq)); }
        if (auto h = limbs.find(b.name); h != limbs.end()) q = h->second.second >= 1 ? h->second.first : mix(q, h->second.first, h->second.second); way.push_back(q); auto m = place(p, q); g.push_back(b.parent >= 0 ? g[size_t(b.parent)] * m : m); }
    help(g, way); return g;
}
void Skeleton::help(std::vector<Matrix>& g, const std::vector<Quat>& way) const {
    for (auto& h : helpers) {
        if (h.end >= 0) { float a = split(back(bones[size_t(h.end)].turn) * way[size_t(h.end)]).second; g[h.bone] = g[h.limb] * place({}, around({1, 0, 0}, a * h.twist)) * h.rel; continue; }
        auto& b = bones[h.limb]; auto [s, a] = split(back(b.turn) * way[h.limb]); auto m = g[size_t(b.parent)] * place({}, b.turn * mix({}, s, h.swing) * around({1, 0, 0}, a * h.twist)); for (int k = 0; k < 3; k++) m.m[k][3] = g[h.limb].m[k][3]; g[h.bone] = m * h.rel;
    }
}
std::vector<Matrix> Skeleton::skin(const std::vector<Matrix>& p) const { std::vector<Matrix> o; for (size_t i = 0; i < std::min(p.size(), inverse.size()); i++) o.push_back(p[i] * inverse[i]); return o; }

Body openPlayer(const Library& lib, const std::string& e) {
    auto from = lower(e + "pc/models/cdimages/playerped.rpf"); std::map<std::string, const Item*> all; for (auto& i : lib.items) if (lower(i.archive) == from) all[lower(i.file)] = &i; if (all.empty() && !e.empty()) return openPlayer(lib, "");
    Body o; auto w = all.find("player.wft"); if (w == all.end()) throw Problem("The player's body couldn't be found."); if (auto r = Resource::open(w->second->load())) if (auto d = r->ptr(0xB4)) o.bones = Skeleton::read(*r, *d); if (o.bones.bones.empty()) throw Problem("The player's bones couldn't be read.");
    for (auto slot : {"head", "uppr", "lowr", "suse", "hand", "feet", "jack", "hair", "sus2", "teef", "face"}) for (auto end : {"_000_u.wdr", "_000_r.wdr", "_000_m.wdr"}) { auto i = all.find(std::string(slot) + end); if (i == all.end()) continue; auto m = openModel(lib, *i->second); size_t first = o.model.meshes.size();
        for (auto& x : m.meshes) if (auto t = x.material.textures.find(Material::diffuse); t != x.material.textures.end() && !m.textures.count(t->second)) if (auto f = all.find(lower(t->second) + ".wtd"); f != all.end()) if (auto l = openTextures(*f->second); !l.empty()) { auto pick = std::find_if(l.begin(), l.end(), [&](auto& q) { return q.name == t->second; }); if (pick == l.end()) pick = l.begin(); pick->home = {f->second->archive, f->second->name}; m.textures[t->second] = std::move(*pick); }
        for (auto& [n, t] : m.textures) o.model.textures.emplace(n, std::move(t)); for (auto& x : m.meshes) o.model.meshes.push_back(std::move(x)); o.model.parts.push_back({slot, 0, first, o.model.meshes.size() - first, false}); break; }
    if (o.model.meshes.empty()) throw Problem("The player's body couldn't be read."); o.model.low = {-0.7f, -0.7f, -1}; o.model.high = {0.7f, 0.7f, 1}; return o;
}
Follow::Follow(const Skeleton& s, const Clip& c) {
    for (size_t i = 0; i < s.bones.size(); i++) if (s.bones[i].id) { hip = i; break; } if (s.bind.empty()) return; home = spot(s.bind[hip]); Bounds b; for (int i = 0; i < c.frames; i += std::max(1, c.frames / 40)) b.add(spot(s.pose({&c}, float(i))[hip])); middle = (b.low + b.high) * 0.5f; Vec3 d = b.high - b.low; x = d.x > 0.6f; y = d.y > 0.6f; z = d.z > 0.6f;
}
Vec3 Follow::shift(const std::vector<Matrix>& p) const { if (hip >= p.size()) return {}; Vec3 n = spot(p[hip]); return home - Vec3{x ? n.x : middle.x, y ? n.y : middle.y, z ? n.z : middle.z}; }
} // namespace iv
