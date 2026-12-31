#include "shape.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

namespace iv {
// A file that can grow ---------------------------------------------------------------
Growing::Growing(const Data& d) { auto r = Resource::open(d); if (!r) throw Problem("That isn't a GTA IV model or texture file."); uint32_t f = Blob(Data(d.begin(), d.begin() + 12)).u32(8); type = r->type; top = f & 0xC0000000; vs = int(f >> 11 & 15); ps = int(f >> 26 & 15); v = r->v.slice(0, r->v.size()); p = r->p.slice(0, r->p.size()); }
std::optional<size_t> Growing::ptr(size_t o) const { uint32_t x = u32(o); if (x >> 28 == 5 && (x & 0xFFFFFFF) < v.size()) return x & 0xFFFFFFF; return {}; }
std::optional<size_t> Growing::phys(size_t o) const { uint32_t x = u32(o); if (x >> 28 == 6 && (x & 0xFFFFFFF) < p.size()) return x & 0xFFFFFFF; return {}; }
std::vector<size_t> Growing::list(size_t o) const { std::vector<size_t> l; if (auto a = ptr(o)) for (size_t i = 0; i < u16(o + 4); i++) if (auto q = ptr(*a + 4 * i)) l.push_back(*q); return l; }
std::string Growing::str(size_t o) const { std::string s; if (auto a = ptr(o)) for (size_t i = *a; i < v.size() && v[i]; i++) s += char(v[i]); return s; }
Data Growing::bytes(size_t o, size_t n) const { if (o >= v.size()) throw Problem("This file is damaged."); return Data(v.begin() + ptrdiff_t(o), v.begin() + ptrdiff_t(std::min(v.size(), o + n))); }
static size_t room(Data& a, int& shift, size_t n) { while ((size_t(4096) << shift) < n) shift++; size_t page = size_t(4096) << shift, at = (a.size() + 15) & ~size_t(15); if (at / page != (at + std::max<size_t>(n, 1) - 1) / page) at = (at / page + 1) * page; a.resize(at + n); return at; }
size_t Growing::add(const Data& b) { size_t o = room(v, vs, b.size()); std::copy(b.begin(), b.end(), v.begin() + ptrdiff_t(o)); return o; }
size_t Growing::add(const std::string& s) { Data b(s.begin(), s.end()); b.push_back(0); return add(b); }
size_t Growing::links(const std::vector<size_t>& l) { std::vector<uint32_t> x; for (auto q : l) x.push_back(uint32_t(q) | 0x50000000u); return numbers(x); }
size_t Growing::addData(const Data& b) {
    size_t best = free.size(); for (size_t i = 0; i < free.size(); i++) if (size_t k = free[i].second - free[i].first; k >= b.size() && (best == free.size() || k < free[best].second - free[best].first)) best = i;
    size_t o; if (best < free.size()) { o = free[best].first; size_t next = (o + b.size() + 15) & ~size_t(15); if (next < free[best].second) free[best].first = next; else free.erase(free.begin() + ptrdiff_t(best)); } else o = room(p, ps, b.size()); std::copy(b.begin(), b.end(), p.begin() + ptrdiff_t(o)); return o;
}
void Growing::drop(size_t o, size_t n) { if (o & 15 || n < 64 || o + n > p.size()) return; for (auto& [a, b] : free) if (o < b && a < o + n) return; free.push_back({o, o + n}); }
static uint32_t pages(Data& a, int shift) { if (a.empty()) return 0; int s = shift; while (a.size() / (size_t(4096) << s) > 125) s++; if (s >= 16) throw Problem("The file gets too big for the game."); size_t page = size_t(4096) << s, full = a.size() / page, rest = a.size() - full * page; uint32_t n = uint32_t(full << 4); if (rest) { int k = 0; while ((size_t(256) << (s + k)) < rest) k++; n += 1u << k; a.resize(full * page + (size_t(256) << (s + k))); } return n | uint32_t(s) << 11; }
Data Growing::file() const { Data a = v, b = p; uint32_t f = pages(a, vs) | pages(b, ps) << 15 | top; a.insert(a.end(), b.begin(), b.end()); Data o{0x52, 0x53, 0x43, 0x05}; for (uint32_t x : {type, f}) for (int k = 0; k < 4; k++) o.push_back(uint8_t(x >> 8 * k)); auto z = deflate(a); o.insert(o.end(), z.begin(), z.end()); return o; }

// Textures ---------------------------------------------------------------------------
namespace {
/// The marks real textures and their shelf carry; they come from the player's own files.
struct Marks { uint32_t shelf, texture; Marks(uint32_t a, uint32_t b) : shelf(a), texture(b) {} explicit Marks(const Data& d) { auto r = Resource::open(d); auto a = r && r->type == 8 ? r->ptr(24) : std::nullopt; auto t = a ? r->ptr(*a) : a; if (!t) throw Problem("WinIV needs one of the game's texture files to make new ones."); shelf = r->v.u32(0); texture = r->v.u32(*t); } };
int near2(int n) { int s = 4; while (s < 2048 && s * 3 / 2 <= n) s *= 2; return s; }
template <class T> void poke(Data& b, size_t o, T x) { std::memcpy(b.data() + o, &x, sizeof x); }
void shelve(Growing& f, size_t o, const std::vector<NewPicture>& l, const Marks& m, const std::set<std::string>& without) {
    std::map<uint32_t, size_t> all; auto k = f.ptr(o + 16), a = f.ptr(o + 24); if (k && a) for (size_t i = 0; i < f.u16(o + 20); i++) if (auto t = f.ptr(*a + 4 * i)) all[f.u32(*k + 4 * i)] = *t; for (auto& n : without) all.erase(joaat(n));
    for (auto& x : l) {
        int w = near2(x.picture.width), h = near2(x.picture.height); bool holes = false; for (size_t i = 3; i < x.picture.dots.size() && !holes; i += 4) holes = x.picture.dots[i] < 250; uint32_t format = holes ? DXT5 : DXT1; int n = 0; while ((2 << (n + 1)) <= std::min(w, h)) n++; n = std::max(1, n); auto name = lower(x.name);
        Data b(0x50); poke(b, 0, m.texture); poke(b, 8, uint32_t(0x10000)); poke(b, 0x1C, uint16_t(w)); poke(b, 0x1E, uint16_t(h)); poke(b, 0x20, format); poke(b, 0x24, uint16_t(holes ? w : w / 2)); b[0x27] = uint8_t(n); for (size_t q = 0; q < 3; q++) poke(b, 0x28 + 4 * q, 1.f);
        Data d; auto top = resized(x.picture, w, h); for (int q = 0; q < n; q++) { auto e = encodeTexture(q ? resized(top, std::max(1, w >> q), std::max(1, h >> q)) : top, format); d.insert(d.end(), e.begin(), e.end()); } size_t t = f.add(b), at = f.addData(d); f.link(t + 0x14, f.add("pack:/" + name + ".dds")); f.data(t + 0x48, at); all[joaat(name)] = t;
    }
    if (all.empty()) throw Problem("A texture file can't be empty."); std::vector<uint32_t> keys; std::vector<size_t> at; for (auto& [q, t] : all) { keys.push_back(q); at.push_back(t); } auto n = uint16_t(keys.size()); f.link(o + 16, f.numbers(keys)); f.set(o + 20, n); f.set(o + 22, n); f.link(o + 24, f.links(at)); f.set(o + 28, n); f.set(o + 30, n);
}
}
void shelve(Growing& f, size_t o, const std::vector<NewPicture>& l, uint32_t a, uint32_t b) { shelve(f, o, l, Marks(a, b), {}); }
Data changedTextures(const Data& file, const std::vector<NewPicture>& add, const std::set<std::string>& without) { Growing f(file); Marks m(file); auto r = Resource::open(file); for (auto& [k, t] : textures(*r)) { bool gone = without.count(t.name) > 0; for (auto& x : add) gone = gone || lower(x.name) == t.name; if (gone) f.drop(t.at, t.data.size()); } shelve(f, 0, add, m, without); return f.file(); }

// Models -----------------------------------------------------------------------------
namespace {
/// Where each thing stands in a corner: 0 place, 1 weights, 2 bones, 3 direction, 4 and 5 colours, 6 to 13 pictures, 14 and 15 directions along the picture.
struct Layout { size_t stride; uint32_t flags; int off[16], kind[16]; Layout(const Growing& f, size_t vb) { static const int sizes[16] = {2, 4, 6, 8, 4, 8, 12, 16, 4, 4, 4, 4, 4, 4, 4, 4}; auto e = f.ptr(vb + 0x10); if (!e) throw Problem("This model couldn't be read."); stride = f.u32(vb + 0xC); flags = f.u32(*e); uint64_t t = f.get<uint64_t>(*e + 8); int o = 0; for (int k = 0; k < 16; k++) { off[k] = -1; kind[k] = 0; if (flags >> k & 1) { off[k] = o; kind[k] = int(t >> (4 * k) & 15); o += sizes[kind[k]]; } } if (stride < 12 || size_t(o) > stride || stride > 512) throw Problem("This model is stored in a way WinIV can't change."); } uint64_t id() const { return uint64_t(flags) << 32 | stride; } };
/// One stretch of the old model: a material on a bone.
struct Slot { size_t model, geo, shader, bone; bool skinned; std::string texture, look; int bucket; size_t count; };
Vec3 vec(const uint8_t* p) { Vec3 a; std::memcpy(&a, p, 12); return a; }

/// Finds the old corner closest to a new one. What a shape from outside doesn't say, such as which bones a corner follows, comes from there.
class Near {
public:
    struct Source { Data bytes; size_t stride; std::vector<uint16_t> bones; uint64_t layout; std::vector<Vec3> at, facing; std::vector<std::pair<float, float>> pictured; }; std::map<size_t, Source> all;
    Near(const std::vector<Slot>& l, const Growing& f) {
        for (auto& x : l) { if (all.count(x.geo)) continue; auto b = f.ptr(x.geo + 0xC); auto o = b ? f.phys(*b + 8) : b; if (!o) continue; Layout y(f, *b); size_t n = std::min(f.u16(*b + 4), (f.p.size() - *o) / y.stride); Source s; s.stride = y.stride; s.layout = y.id(); s.bytes.assign(f.p.begin() + ptrdiff_t(*o), f.p.begin() + ptrdiff_t(*o + n * y.stride)); if (auto q = f.ptr(x.geo + 0x38)) for (size_t i = 0; i < f.u16(x.geo + 0x3E); i++) s.bones.push_back(uint16_t(f.u16(*q + 2 * i)));
            for (size_t i = 0; i < n; i++) { auto p = s.bytes.data() + i * y.stride; s.at.push_back(vec(p)); if (y.off[3] >= 0 && y.kind[3] == 6) s.facing.push_back(vec(p + y.off[3])); if (y.off[6] >= 0 && y.kind[6] == 5) { float t[2]; std::memcpy(t, p + y.off[6], 8); s.pictured.push_back({t[0], t[1]}); } } if (n) all[x.geo] = std::move(s); }
    }
    /// Skinned pieces look through every old piece built the same way, others only through their own.
    std::pair<size_t, size_t> find(size_t g, bool skinned, const Shape::Corner& c) {
        auto& own = all.at(g); auto& t = grid(skinned ? own.layout << 1 | 1 : uint64_t(g) << 1, g, skinned); auto cell = t.cell; auto part = [&](float x) { return int32_t(std::floor(std::clamp(x / cell, -1e6f, 1e6f))); }; int32_t m[3] = {part(c.p.x), part(c.p.y), part(c.p.z)};
        // Where several old corners share a place, the one that looks the same way in the same piece wins.
        auto away = [&](size_t k, size_t i) { auto& s = all.at(k); Vec3 d = s.at[i] - c.p; float turn = s.facing.empty() ? 0 : 1 - dot(s.facing[i], c.n), pic = s.pictured.empty() ? 0 : std::min(1.f, std::hypot(s.pictured[i].first - c.u, s.pictured[i].second - c.v)); return dot(d, d) + cell * cell * 1e-3f * (turn + (k == g ? 0 : 0.1f) + pic); };
        std::pair<size_t, size_t> best{t.list[0], 0}; float far = std::numeric_limits<float>::infinity(); auto look = [&](const std::pair<size_t, uint32_t>& q) { float d = away(q.first, q.second); if (d < far) { far = d; best = {q.first, q.second}; } };
        for (int r = 0; r <= 6; r++) { float w = float(r - 1) * cell; if (r > 1 && far < w * w) break; for (int x = -r; x <= r; x++) for (int y = -r; y <= r; y++) for (int z = -r; z <= r; z++) if (std::max({std::abs(x), std::abs(y), std::abs(z)}) == r) if (auto i = t.cells.find(key(m[0] + x, m[1] + y, m[2] + z)); i != t.cells.end()) for (auto& q : i->second) look(q); }
        if (far == std::numeric_limits<float>::infinity()) for (size_t k : t.list) for (size_t i = 0; i < all.at(k).at.size(); i++) look({k, uint32_t(i)}); return best;
    }
private:
    struct Grid { std::unordered_map<uint64_t, std::vector<std::pair<size_t, uint32_t>>> cells; float cell; std::vector<size_t> list; }; std::map<uint64_t, Grid> grids;
    static uint64_t key(int32_t x, int32_t y, int32_t z) { return (uint64_t(uint32_t(x)) & 0x1FFFFF) << 42 | (uint64_t(uint32_t(y)) & 0x1FFFFF) << 21 | (uint64_t(uint32_t(z)) & 0x1FFFFF); }
    Grid& grid(uint64_t id, size_t g, bool skinned) {
        if (auto i = grids.find(id); i != grids.end()) return i->second; Grid t; for (auto& [k, s] : all) if (skinned ? s.layout == all.at(g).layout : k == g) t.list.push_back(k); Bounds b; size_t n = 0; for (size_t k : t.list) for (auto& p : all.at(k).at) { b.add(p); n++; } t.cell = std::max(1e-4f, length(b.high - b.low) / std::max(4.f, std::sqrt(float(n))));
        for (size_t k : t.list) { auto& s = all.at(k); for (size_t i = 0; i < s.at.size(); i++) { auto p = s.at[i]; t.cells[key(int32_t(std::floor(p.x / t.cell)), int32_t(std::floor(p.y / t.cell)), int32_t(std::floor(p.z / t.cell)))].push_back({k, uint32_t(i)}); } } return grids[id] = std::move(t);
    }
};
uint16_t half(float f) { uint32_t b; std::memcpy(&b, &f, 4); auto s = uint16_t(b >> 16 & 0x8000); int e = int(b >> 23 & 255) - 112; return e <= 0 ? s : e > 30 ? uint16_t(s | 0x7BFF) : uint16_t(s | e << 10 | (b >> 13 & 0x3FF)); }
Matrix undone(const Matrix& a) { Matrix o; for (int r = 0; r < 3; r++) { for (int c = 0; c < 3; c++) o.m[r][c] = a.m[c][r]; o.m[r][3] = -(a.m[0][r] * a.m[0][3] + a.m[1][r] * a.m[1][3] + a.m[2][r] * a.m[2][3]); } return o; }

struct Made { size_t geo; Bounds box; };
Made geometry(Growing& f, size_t old, const Shape::Group& g, Near& near, bool skinned, const Matrix* back) {
    size_t vb = f.ptr(old + 0xC).value(), ib = f.ptr(old + 0x1C).value(), n = g.corners.size(); Layout y(f, vb); auto off = y.off; std::vector<Vec3> tan(n), bin(n); Made made; const Shape::Corner* c = g.corners.data();
    // Directions along the picture, for bumps.
    if (off[14] >= 0 || off[15] >= 0) for (size_t i = 0; i + 2 < g.faces.size(); i += 3) { auto& p = c[g.faces[i]]; auto& q = c[g.faces[i + 1]]; auto& w = c[g.faces[i + 2]]; Vec3 a = q.p - p.p, b = w.p - p.p; float sx = q.u - p.u, sy = q.v - p.v, tx = w.u - p.u, ty = w.v - p.v, r = sx * ty - tx * sy; if (std::abs(r) < 1e-12f) continue; for (size_t k = 0; k < 3; k++) { auto j = g.faces[i + k]; tan[j] = tan[j] + (a * ty - b * sy) * (1 / r); bin[j] = bin[j] + (b * sx - a * tx) * (1 / r); } }
    Data out(n * y.stride); std::vector<uint16_t> bones; std::map<uint16_t, size_t> place; if (skinned) { bones = near.all.at(old).bones; for (size_t i = 0; i < bones.size(); i++) place[bones[i]] = i; }
    auto put = [&](size_t at, int kind, std::array<float, 4> x) { static const int many[16] = {1, 2, 3, 4, 1, 2, 3, 4}; for (int i = 0; i < many[kind]; i++) { if (kind < 4) { auto h = half(x[size_t(i)]); std::memcpy(&out[at + size_t(2 * i)], &h, 2); } else std::memcpy(&out[at + size_t(4 * i)], &x[size_t(i)], 4); } };
    for (size_t i = 0; i < n; i++) {
        size_t at = i * y.stride; auto [src, j] = near.find(old, skinned, c[i]); auto& s = near.all.at(src); std::copy_n(s.bytes.begin() + ptrdiff_t(j * s.stride), std::min(y.stride, s.stride), out.begin() + ptrdiff_t(at));
        if (skinned && off[1] >= 0 && off[2] >= 0 && !s.bones.empty()) for (size_t k = 0; k < 4; k++) { auto& q = out[at + size_t(off[2]) + k]; if (!out[at + size_t(off[1]) + k]) { q = 0; continue; } uint16_t b = q < s.bones.size() ? s.bones[q] : 0; if (!place.count(b) && bones.size() < 255) { place[b] = bones.size(); bones.push_back(b); } q = uint8_t(place.count(b) ? place[b] : 0); }
        Vec3 p = c[i].p, m = c[i].n, t = tan[i]; if (back) { p = back->point(p); m = back->turn(m); t = back->turn(t); } made.box.add(p); put(at, y.kind[0], {p.x, p.y, p.z, 1}); if (off[3] >= 0) put(at + size_t(off[3]), y.kind[3], {m.x, m.y, m.z, 0}); for (int k = 6; k < 14; k++) if (off[k] >= 0) put(at + size_t(off[k]), y.kind[k], {c[i].u, c[i].v, 0, 0});
        t = t - m * dot(m, t); float l = length(t); if (l > 1e-9f) t = t * (1 / l); else { t = cross(std::abs(m.z) < 0.9f ? Vec3{0, 0, 1} : Vec3{1, 0, 0}, m); t = t * (1 / std::max(1e-9f, length(t))); } float hand = dot(cross(c[i].n, tan[i]), bin[i]) < 0 ? -1.f : 1.f; if (off[14] >= 0) put(at + size_t(off[14]), y.kind[14], {t.x, t.y, t.z, hand}); if (off[15] >= 0) { Vec3 b = cross(m, t) * hand; put(at + size_t(off[15]), y.kind[15], {b.x, b.y, b.z, 0}); }
    }
    Data faces(g.faces.size() * 2); for (size_t i = 0; i < g.faces.size(); i++) poke(faces, 2 * i, uint16_t(g.faces[i])); size_t o = f.add(f.bytes(old, 0x50)), b = f.add(f.bytes(vb, 0x40)), x = f.add(f.bytes(ib, 0x30)), d = f.addData(out), q = f.addData(faces); auto count = uint32_t(g.faces.size());
    f.set(b + 4, uint16_t(n)); f.data(b + 8, d); f.data(b + 0x18, d); f.set(x + 4, count); f.data(x + 8, q); f.link(b + 0x10, f.add(f.bytes(f.ptr(vb + 0x10).value(), 16))); f.link(o + 0xC, b); f.link(o + 0x1C, x); f.set(o + 0x2C, count); f.set(o + 0x30, count / 3); f.set(o + 0x34, uint16_t(n)); if (skinned && !bones.empty()) { f.link(o + 0x38, f.numbers(bones)); f.set(o + 0x3E, uint16_t(bones.size())); } made.geo = o; return made;
}
/// The same material with another picture on it.
size_t copied(Growing& f, size_t s, const std::string& picture) {
    auto p = f.ptr(s + 0x14), k = f.ptr(s + 0x24), h = f.ptr(s + 0x34); size_t n = f.u32(s + 0x1C); if (!p || !k || !h || n > 256) throw Problem("The model's materials couldn't be read."); size_t o = f.add(f.bytes(s, 0x5C)); std::vector<uint32_t> l; for (size_t i = 0; i < n; i++) l.push_back(f.u32(*p + 4 * i));
    for (size_t i = 0; i < n; i++) { size_t t = f.u8(*k + i); auto x = f.ptr(*p + 4 * i); if (!x) continue; size_t c = f.add(f.bytes(*x, t ? 16 * t : 0x20)); if (!t && f.u32(*h + 4 * i) == Material::diffuse) f.link(c + 0x14, f.add(picture)); l[i] = uint32_t(c) | 0x50000000u; }
    f.link(o + 0x14, f.numbers(l)); f.link(o + 0x24, f.add(f.bytes(*k, n))); f.link(o + 0x34, f.add(f.bytes(*h, 4 * n))); for (size_t q : {0x44, 0x48}) if (f.ptr(s + q)) f.link(o + q, f.add(f.str(s + q))); return o;
}
/// The game counts corners with 16 bits.
std::vector<Shape::Group> split(const Shape::Group& g) {
    if (g.corners.size() <= 65000) return {g}; std::vector<Shape::Group> out; Shape::Group n{g.name, g.material, {}, {}}; std::unordered_map<uint32_t, uint32_t> map;
    for (size_t i = 0; i + 2 < g.faces.size(); i += 3) { if (n.corners.size() > 64990) { out.push_back(std::move(n)); n = {g.name, g.material, {}, {}}; map.clear(); } for (size_t k = 0; k < 3; k++) { auto [q, fresh] = map.emplace(g.faces[i + k], uint32_t(n.corners.size())); if (fresh) n.corners.push_back(g.corners[g.faces[i + k]]); n.faces.push_back(q->second); } } out.push_back(std::move(n)); return out;
}
}

NewModel replaceModel(const Data& file, size_t d, const Shape& shape, const Data& like, const std::function<bool(const std::string&)>& known, const std::function<Rgba(const fs::path&)>& load) {
    Growing f(file); auto old = Resource::open(file); auto bones = skeleton(*old, d); auto mats = materials(*old, d); NewModel out; auto group = f.ptr(d + 8), first = f.ptr(d + 0x40); if (!group || !first) throw Problem("This model has nothing that could be replaced."); auto models = f.list(*first); std::vector<Slot> slots;
    for (size_t m : models) { auto map = f.ptr(m + 0x10); size_t i = 0; for (size_t g : f.list(m + 4)) { size_t s = map ? f.u16(*map + 2 * i) : 0; i++; Slot x{m, g, s, f.u8(m + 0x17), f.u8(m + 0x15) == 1, "", "", 0, f.u32(g + 0x2C)}; if (s < mats.size()) { auto t = mats[s].textures.find(Material::diffuse); x.texture = t == mats[s].textures.end() ? "" : t->second; x.look = mats[s].shader; x.bucket = mats[s].bucket; } slots.push_back(x); } }
    Near near(slots, f); if (slots.empty() || std::any_of(slots.begin(), slots.end(), [&](auto& s) { return !near.all.count(s.geo) || !f.ptr(s.geo + 0x1C); })) throw Problem("This model has nothing that could be replaced.");

    // Which old material each new piece belongs to. Pieces that were saved from the game carry their number.
    auto shaders = f.list(*group + 8); std::map<std::string, size_t> fresh; std::vector<NewPicture> pictures; size_t pattern = 0; auto score = [&](const Slot& s) { return (s.texture.empty() ? 0 : 1 << 28) + (s.look.find("default") != s.look.npos ? 1 << 27 : 0) + (s.bucket == 0 ? 1 << 26 : 0) + int(std::min<size_t>(s.count, 1 << 25)); }; for (size_t i = 1; i < slots.size(); i++) if (score(slots[i]) > score(slots[pattern])) pattern = i; if (slots[pattern].shader >= shaders.size()) throw Problem("The model's materials couldn't be read.");
    struct Piece { const Shape::Group* group; size_t slot, shader; }; bool wheels = false;
    auto pieces = [&](const Shape& shape) { std::vector<Piece> l; for (auto& g : shape.groups) {
        if (f.type == 112 && g.name.rfind("wheel", 0) == 0) { if (!wheels) out.notes.push_back("wheels stay as they are: a car keeps them apart from its body"); wheels = true; continue; }
        auto name = plainName(g.material); auto same = [&](const Slot& s) { return plainName(s.texture.empty() ? "plain" : s.texture) == name; }; auto u = g.name.find_last_of('_'); auto tail = u == g.name.npos ? g.name : g.name.substr(u + 1); size_t n = tail.empty() || tail.size() > 6 || tail.find_first_not_of("0123456789") != tail.npos ? 0 : size_t(std::stoul(tail));
        if (n && n <= slots.size() && same(slots[n - 1])) { l.push_back({&g, n - 1, slots[n - 1].shader}); continue; } if (auto i = std::find_if(slots.begin(), slots.end(), same); i != slots.end()) { l.push_back({&g, size_t(i - slots.begin()), i->shader}); continue; } if (auto i = fresh.find(g.material); i != fresh.end()) { l.push_back({&g, pattern, i->second}); continue; }
        // A new material: a copy of the most usual one with another picture.
        auto k = shape.looks.find(g.material); Shape::Look look = k == shape.looks.end() ? Shape::Look{} : k->second; std::string title; for (char c : lower(plainName(!look.picture.empty() ? text(look.picture.stem()) : g.material.empty() ? "winiv_plain" : g.material))) if (static_cast<unsigned char>(c) < 128) title += c <= ' ' ? '_' : c; if (title.empty()) title = "winiv_" + std::to_string(fresh.size());
        if (!look.picture.empty()) pictures.push_back({title, load(look.picture)}); else if (!known(title)) { Rgba p{8, 8, Data(256, 255)}; for (size_t i = 0; i < 64; i++) for (size_t c = 0; c < 3; c++) p.dots[4 * i + c] = uint8_t(look.color[c] * 255 + 0.5f); pictures.push_back({title, p}); }
        size_t at = shaders.size(); shaders.push_back(copied(f, shaders[slots[pattern].shader], title)); fresh[g.material] = at; out.notes.push_back("new material " + title); l.push_back({&g, pattern, at}); } return l; };
    auto top = pieces(shape); if (top.empty()) throw Problem("Nothing in there fits this model."); Bounds all; size_t whole = 0; for (auto& s : slots) whole += s.count;
    for (size_t level = 0; level < 4; level++) {
        auto l = f.ptr(d + 0x40 + 4 * level); if (!l) continue; auto were = f.list(*l); if (were.empty()) continue; size_t count = 0; for (size_t m : were) for (size_t g : f.list(m + 4)) { count += f.u32(g + 0x2C); if (auto b = f.ptr(g + 0xC)) if (auto o = f.phys(*b + 8)) f.drop(*o, f.u16(*b + 4) * f.u32(*b + 0xC)); if (auto b = f.ptr(g + 0x1C)) if (auto o = f.phys(*b + 8)) f.drop(*o, 2 * size_t(f.u32(*b + 4))); }
        Shape less; if (level) less = shape.simpler(float(count) / float(std::max<size_t>(1, whole))); auto list = level ? pieces(less) : top; std::vector<size_t> made;
        for (size_t m : models) {
            std::vector<size_t> geos; std::vector<uint16_t> map; std::vector<std::array<float, 4>> balls;
            for (auto& p : list) { auto& s = slots[p.slot]; if (s.model != m) continue; bool moved = !s.skinned && s.bone && s.bone < bones.size(); Matrix back = moved ? undone(bones[s.bone]) : Matrix{}; for (auto& part : split(*p.group)) { auto g = geometry(f, s.geo, part, near, s.skinned, moved ? &back : nullptr); geos.push_back(g.geo); map.push_back(uint16_t(p.shader)); Vec3 c = (g.box.low + g.box.high) * 0.5f; balls.push_back({c.x, c.y, c.z, length(g.box.high - g.box.low) / 2}); if (!level) for (auto& c2 : part.corners) all.add(c2.p); } }
            if (geos.empty()) continue; auto k = uint16_t(geos.size()); size_t n = f.add(f.bytes(m, 0x20)); f.link(n + 4, f.links(geos)); f.set(n + 8, k); f.set(n + 10, k); f.set(n + 0x1A, k); f.link(n + 0x10, f.numbers(map));
            if (f.ptr(m + 0xC)) { if (balls.size() > 1) { Bounds b; for (auto& x : balls) { Vec3 c{x[0], x[1], x[2]}, r{x[3], x[3], x[3]}; b.add(c - r); b.add(c + r); } Vec3 c = (b.low + b.high) * 0.5f; float r = 0; for (auto& x : balls) r = std::max(r, length(Vec3{x[0], x[1], x[2]} - c) + x[3]); balls.insert(balls.begin(), {c.x, c.y, c.z, r}); } f.link(n + 0xC, f.numbers(balls)); } made.push_back(n);
        }
        f.link(*l, f.links(made)); f.set(*l + 4, uint16_t(made.size())); f.set(*l + 6, uint16_t(made.size()));
    }
    if (!fresh.empty()) { size_t was = f.u16(*group + 12); auto n = uint16_t(shaders.size()); f.link(*group + 8, f.links(shaders)); f.set(*group + 12, n); f.set(*group + 14, n); for (size_t o : {0x40, 0x48}) { auto a = f.ptr(*group + o); if (!a || f.u16(*group + o + 4) != was) continue; std::vector<uint32_t> x; for (size_t i = 0; i < was; i++) x.push_back(f.u32(*a + 4 * i)); x.resize(n, x[slots[pattern].shader]); f.link(*group + o, f.numbers(x)); f.set(*group + o + 4, n); f.set(*group + o + 6, n); } }
    if (!fresh.empty() && slots[pattern].texture.empty()) out.notes.push_back("the old material has no place for a picture, so yours won't show");
    if (!pictures.empty()) { Marks m(like); auto s = f.ptr(*group + 4); if (!s) { Data b(0x20); poke(b, 0, m.shelf); b[12] = 1; s = f.add(b); f.link(*group + 4, *s); } shelve(f, *s, pictures, m, {}); }
    f.place(d + 0x10, (all.low + all.high) * 0.5f); f.place(d + 0x20, all.low); f.place(d + 0x30, all.high); f.set(d + 0x70, length(all.high - all.low) / 2); out.data = f.file(); return out;
}
} // namespace iv
