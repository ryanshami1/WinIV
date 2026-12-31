#include "more.h"
#include "sound.h"
#include <algorithm>
#include <cmath>

namespace iv {
static std::string utf8(const Blob& b, size_t p) {
    std::string s; while (p + 2 <= b.size()) { uint32_t c = b.u16(p); p += 2; if (!c) break; if (c >= 0xD800 && c < 0xDC00) { uint32_t d = b.u16(p); if (d >= 0xDC00 && d < 0xE000) { c = 0x10000 + ((c - 0xD800) << 10) + (d - 0xDC00); p += 2; } else c = 0xFFFD; } else if (c >= 0xDC00 && c < 0xE000) c = 0xFFFD;
        if (c < 0x80) s += char(c); else if (c < 0x800) { s += char(0xC0 | c >> 6); s += char(0x80 | (c & 63)); } else if (c < 0x10000) { s += char(0xE0 | c >> 12); s += char(0x80 | (c >> 6 & 63)); s += char(0x80 | (c & 63)); } else { s += char(0xF0 | c >> 18); s += char(0x80 | (c >> 12 & 63)); s += char(0x80 | (c >> 6 & 63)); s += char(0x80 | (c & 63)); } }
    return s;
}
std::optional<Words> Words::open(const Data& d) {
    Blob b(d); if (d.size() <= 24) return {}; Words w; w.mark = b.u32(0); w.bare = b.u32(4) == 0x59454B54; if (!w.bare && b.u32(4) != 0x4C424154) return {};
    for (size_t i = 0; i < (w.bare ? 1 : std::min<size_t>(b.u32(8) / 12, d.size() / 12)); i++) {
        size_t o = w.bare ? 4 : b.u32(20 + 12 * i); if (b.u32(o) != 0x59454B54) o += 8; if (b.u32(o) != 0x59454B54) return {}; size_t n = b.u32(o + 4) / 8, t = o + 8 + n * 8; if (n > d.size() / 8 || b.u32(t) != 0x54414454) return {};
        Table q; if (!w.bare) q.name = b.str(12 + 12 * i, 8); for (size_t k = 0; k < n; k++) q.lines.push_back({b.u32(o + 12 + 8 * k), utf8(b, t + 8 + b.u32(o + 8 + 8 * k)), b.u32(o + 8 + 8 * k)}); w.tables.push_back(std::move(q));
    }
    return w;
}

Data Sound::wav() const {
    Data o; auto put = [&](uint32_t v, int n) { for (int i = 0; i < n; i++) o.push_back(uint8_t(v >> 8 * i)); }; auto say = [&](const char* s) { for (; *s; s++) o.push_back(uint8_t(*s)); }; uint32_t n = uint32_t(samples.size() * 2);
    say("RIFF"); put(36 + n, 4); say("WAVEfmt "); put(16, 4); put(1, 2); put(2, 2); put(uint32_t(rate), 4); put(uint32_t(rate) * 4, 4); put(4, 2); put(16, 2); say("data"); put(n, 4); for (auto s : samples) put(uint16_t(s), 2); return o;
}
std::optional<SoundBank> SoundBank::open(Data d, size_t whole) {
    SoundBank k; k.file = Blob(std::move(d)); auto& b = k.file; size_t size = b.size(), n = b.u32(0x10), start = b.u32(0x18), table = 0x1C + 16 * n; if (size < 0x1C || b.u32(0) != 0x1C || b.u32(4) || !n || n >= 20000 || start >= whole || table >= size) return {};
    for (size_t i = 0; i < n; i++) { size_t q = 0x1C + 16 * i, o = table + b.u32(q), z = b.u32(q + 12); Entry e; e.id = i; e.rate = b.u16(o + 0x18); if (!e.rate) continue; e.hash = b.u32(q + 8); e.samples = b.u32(o + 0x10); e.ogg = b.u32(o + 0x1C) == 0x200; if (size_t l = b.u32(o + 0x14); l < e.samples) e.loop = l; e.data = start + size_t(b.u32(o)); e.bytes = b.u32(o + 0xC); e.states = z > 0x38 ? o + 0x38 : 0; k.entries.push_back(e); }
    if (k.entries.empty()) return {}; return k;
}
std::optional<SoundBank> SoundBank::head(const iv::Entry& f) { if (f.size < 0x41) return {}; Blob h(f.archive->read(f.offset, 0x1C)); if (h.size() < 0x1C || h.u32(0) != 0x1C || h.u32(4)) return {}; size_t start = h.u32(0x18); if (start <= 0x1C || start >= f.size) return {}; return open(f.archive->read(f.offset, start), f.size); }
Sound SoundBank::decode(const Entry& e) const { return unpack(e, file, e.data); }
Sound SoundBank::decode(const Entry& e, const iv::Entry& f) const { size_t raw = e.states ? e.bytes : e.samples * 2; if (e.data >= f.size) throw Problem("This sound is damaged."); return unpack(e, Blob(f.archive->read(f.offset + e.data, std::min(raw, f.size - e.data))), 0); }
Sound SoundBank::unpack(const Entry& e, const Blob& in, size_t at) const {
    if (e.ogg) throw Problem("This sound is kept as Ogg, which WinIV can't play yet."); size_t need = e.states ? e.samples / 2 : e.samples * 2; if (!e.samples || at > in.size() || need > in.size() - at + 4096) throw Problem("This sound is damaged.");
    Sound s; s.rate = e.rate; s.samples.resize(e.samples * 2); auto put = [&](size_t i, int v) { if (i < e.samples) s.samples[2 * i] = s.samples[2 * i + 1] = int16_t(v); };
    if (!e.states) { for (size_t i = 0; i < e.samples; i++) put(i, in.get<int16_t>(at + 2 * i)); return s; }
    Adpcm a{file.get<int16_t>(e.states), std::min<int>(88, file.u8(e.states + 2))}; for (size_t q = 0, w = 0; q < e.bytes && w < e.samples; q++) { int c = in.u8(at + q); put(w++, a.next(c & 15)); put(w++, a.next(c >> 4)); } return s;
}
uint32_t sideName(const std::string& name, const char* side) {
    if (name.size() != 8 || name.find_first_not_of("0123456789abcdefABCDEF") != name.npos) return joaat(name + side);
    // The last three steps of the hash, backwards; then the letters go on where the name stopped.
    uint32_t h = uint32_t(std::stoul(name, nullptr, 16)); h *= 0x3FFF8001u; h ^= h >> 11 ^ h >> 22; h *= 0x38E38E39u;
    for (; *side; side++) { h += uint8_t(*side); h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; h += h << 15; return h;
}
std::optional<Sound> openTrack(const Data& d, const std::string& name, int* wrong) {
    Blob b(d); size_t n = b.u32(0x24), blocks = b.u32(8), size = b.u32(12), start = b.u32(0x2C); if (!n || n >= 16) return {}; size_t info = 0x30 + 16 * n, total = b.u32(info + 16); int rate = b.u16(info + 24), bad = 0;
    if (!rate || !blocks || blocks >= 65536 || !size || !total || total >= 1u << 28 || start >= d.size() || total / 4 > d.size()) return {}; std::vector<float> L(total), R(total); uint32_t names[] = {sideName(name, "_left"), sideName(name, "_right"), sideName(name, "_centre")}; auto known = [&](uint32_t h) { return h == names[0] || h == names[1] || h == names[2]; };
    // Every block keeps the same room for its table, enough for a full one; the last just holds less.
    size_t full = 0; for (size_t q = 0; q < n; q++) full += b.u32(start + b.u32(start) + 16 * q + 4); size_t pcm0 = (b.u32(start + 8) + 8 * full + 2047) / 2048 * 2048;
    for (size_t c = 0; c < n; c++) {
        size_t ch = info + b.u32(0x30 + 16 * c), states = b.u32(ch + 0x34), st = ch + 0x38; bool plain = b.u32(ch + 0x1C) == 1; uint32_t h = b.u32(0x30 + 16 * c + 8); float l = 0.707f, r = 0.707f; if (h == names[0] || (n == 2 && !known(h) && c == 0)) { l = 1; r = 0; } if (h == names[1] || (n == 2 && !known(h) && c == 1)) { l = 0; r = 1; } if (n == 1) l = r = 1;
        for (size_t k = 0; k < blocks; k++) { size_t base = start + k * size; if (base >= d.size()) break; size_t chans = base + b.u32(base), seek = base + b.u32(base + 8), pcm = base + pcm0, first = b.u32(chans + 16 * c), chunks = b.u32(chans + 16 * c + 4);
            for (size_t j = 0; j < std::min<size_t>(chunks, d.size() / 2048 + 1); j++) { size_t at = b.u32(seek + 8 * (first + j)), si = at / 4096;
                // A few recordings are kept as they are, 1,024 samples in a piece.
                if (plain) { size_t src = pcm + (first + j) * 2048; if (src >= d.size()) { bad++; continue; } for (size_t q = 0; q < 1024 && at + q < total; q++) { float f = b.get<int16_t>(src + 2 * q); L[at + q] += f * l; R[at + q] += f * r; } continue; }
                if (si >= states || at >= total) continue; Adpcm a{b.get<int16_t>(st + 3 * si), std::min<int>(88, b.u8(st + 3 * si + 2))}; size_t src = pcm + (first + j) * 2048, w = at; if (src + 2048 > d.size()) { bad++; continue; }
                for (size_t q = 0; q < 2048; q++) { int v = d[src + q]; for (int code : {v & 15, v >> 4}) { float f = float(a.next(code)); if (w < total) { L[w] += f * l; R[w] += f * r; } w++; } }
                if (si + 1 < states && j + 1 < chunks && b.get<int16_t>(st + 3 * si + 3) != a.p) bad++; } }
    }
    Sound s; s.rate = rate; s.samples.resize(total * 2); for (size_t i = 0; i < total; i++) { s.samples[2 * i] = int16_t(std::clamp(L[i], -32768.f, 32767.f)); s.samples[2 * i + 1] = int16_t(std::clamp(R[i], -32768.f, 32767.f)); } if (wrong) *wrong = bad; return s;
}

// Collision -------------------------------------------------------------------
namespace {
struct Shapes { const Resource& r; std::map<int, std::vector<Vec3>> faces;
    static Vec3 vec(const Blob& v, size_t o) { return {v.f32(o), v.f32(o + 4), v.f32(o + 8)}; }
    static bool fine(Vec3 p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
    void read(size_t o, const Matrix& m, int depth) {
        if (depth >= 6) return; auto& v = r.v; int kind = v.u8(o + 4); auto face = [&](Vec3 a, Vec3 b, Vec3 c, int mat) { auto& f = faces[mat]; f.push_back(a); f.push_back(b); f.push_back(c); };
        if (kind == 12) { auto kids = r.ptr(o + 0x80), places = r.ptr(o + 0x84); if (!kids) return; for (size_t i = 0; i < std::min<size_t>(4096, v.u16(o + 0x90)); i++) { auto k = r.ptr(*kids + 4 * i); if (!k) continue; Matrix t; if (places) { Vec3 c[4]; bool good = true; for (size_t j = 0; j < 4; j++) { c[j] = vec(v, *places + 64 * i + 16 * j); good = good && fine(c[j]); } if (good && c[0].x * c[0].x + c[0].y * c[0].y + c[0].z * c[0].z > 0.25f) for (int j = 0; j < 4; j++) { t.m[0][j] = c[j].x; t.m[1][j] = c[j].y; t.m[2][j] = c[j].z; } } read(*k, m * t, depth + 1); } return; }
        if (kind == 4 || kind == 10) {
            auto q = r.ptr(o + 0xB0), f = r.ptr(o + 0x8C), mats = r.ptr(o + 0xD0); if (!q || !f) return; size_t n = v.u32(o + 0xC8), count = v.u32(o + 0xCC); Vec3 step = vec(v, o + 0x90), mid = vec(v, o + 0xA0); int kinds = v.u8(o + 0xD8); if (n <= 2 || n > 65536 || !count || count > v.size() / 32 || *q + 6 * n > v.size() || *f + 32 * count > v.size()) return;
            std::vector<Vec3> p(n); for (size_t i = 0; i < n; i++) p[i] = m.point({mid.x + step.x * v.get<int16_t>(*q + 6 * i), mid.y + step.y * v.get<int16_t>(*q + 6 * i + 2), mid.z + step.z * v.get<int16_t>(*q + 6 * i + 4)});
            for (size_t i = 0; i < count; i++) { size_t a = *f + 32 * i, c[4]; bool in = true; for (size_t j = 0; j < 4; j++) { c[j] = v.u16(a + 16 + 2 * j); in = in && c[j] < n; } if (!in) continue; int w = v.u8(a + 12), mat = mats && w < kinds ? v.u8(*mats + 4 * size_t(w)) : 0; face(p[c[0]], p[c[1]], p[c[2]], mat); if (c[3]) face(p[c[0]], p[c[2]], p[c[3]], mat); } return; }
        Vec3 hi = vec(v, o + 0x10), lo = vec(v, o + 0x20); if (!fine(hi) || !fine(lo) || std::fabs(hi.x - lo.x) + std::fabs(hi.y - lo.y) + std::fabs(hi.z - lo.z) > 1e5f) return; Vec3 p[8]; for (int i = 0; i < 8; i++) p[i] = m.point({i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z});
        for (auto& s : {std::array{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}}) { face(p[s[0]], p[s[1]], p[s[2]], 0); face(p[s[0]], p[s[2]], p[s[3]], 0); }
    } };
}
static std::vector<std::string> surfaces(const fs::path& root) {
    std::vector<std::string> o; Item i; i.loose = root / "common/data/materials/materials.dat"; i.name = "materials.dat"; std::string t; try { t = openText(i); } catch (const std::exception&) { return o; }
    for (size_t a = 0; a < t.size();) { size_t e = t.find('\n', a); if (e == t.npos) e = t.size(); std::vector<std::string> w; std::string c; for (size_t k = a; k <= e; k++) { char x = k < e ? t[k] : ' '; if (x == ' ' || x == '\t' || x == '\r') { if (!c.empty()) w.push_back(c); c.clear(); } else c += x; } a = e + 1; if (w.size() > 5 && w[0][0] != '#') { auto n = lower(w[0]); std::replace(n.begin(), n.end(), '_', ' '); o.push_back(n); } } return o;
}
Model openCollision(const Library& lib, const Item& item) {
    auto r = Resource::open(item.load()); if (!r) throw Problem("This file couldn't be unpacked."); Shapes s{*r, {}}; if (extension(item.name) == "wbd") { for (auto& [h, o] : r->dictionary()) s.read(o, {}, 0); } else if (auto o = r->ptr(8)) s.read(*o, {}, 0);
    Model m; auto names = surfaces(lib.root); bool any = false; auto grow = [&](Vec3 p) { if (!any) { m.low = m.high = p; any = true; } m.low = {std::min(m.low.x, p.x), std::min(m.low.y, p.y), std::min(m.low.z, p.z)}; m.high = {std::max(m.high.x, p.x), std::max(m.high.y, p.y), std::max(m.high.z, p.z)}; };
    for (auto& [mat, c] : s.faces) { std::string name = size_t(mat) < names.size() ? names[size_t(mat)] : "surface " + std::to_string(mat); float h = float((mat * 97 + 13) % 360) / 60, x = 1 - std::fabs(std::fmod(h, 2.f) - 1), t[6][3] = {{1, x, 0}, {x, 1, 0}, {0, 1, x}, {0, x, 1}, {x, 0, 1}, {1, 0, x}}; auto& k = t[int(h) % 6];
        Texture q; q.name = name; q.width = q.height = 1; q.format = 21; q.data = {uint8_t((k[2] * 0.55f + 0.35f) * 255), uint8_t((k[1] * 0.55f + 0.35f) * 255), uint8_t((k[0] * 0.55f + 0.35f) * 255), 255}; m.textures[name] = q;
        for (size_t at = 0; at < c.size(); at += 65535) { size_t e = std::min(c.size(), at + 65535); Mesh g; g.material.shader = "collision"; g.material.textures[Material::diffuse] = name; for (size_t i = at; i < e; i += 3) { Vec3 a = c[i], b = c[i + 1], d = c[i + 2], u{b.x - a.x, b.y - a.y, b.z - a.z}, w{d.x - a.x, d.y - a.y, d.z - a.z}, z{u.y * w.z - u.z * w.y, u.z * w.x - u.x * w.z, u.x * w.y - u.y * w.x}; float l = std::sqrt(z.x * z.x + z.y * z.y + z.z * z.z); if (l > 1e-9f) z = {z.x / l, z.y / l, z.z / l}; else z = {0, 0, 1}; for (Vec3 p : {a, b, d}) { grow(p); Vertex v; v.at = p; v.normal = z; g.indices.push_back(uint16_t(g.vertices.size())); g.vertices.push_back(v); } } m.meshes.push_back(std::move(g)); } }
    return m;
}

/// Without the game's own signs: ~n~ is a new line, the others are colours.
static std::string plainWords(const std::string& s) { std::string o; for (size_t i = 0; i < s.size(); i++) { if (s[i] == '~') { size_t e = s.find('~', i + 1); if (e != s.npos && e - i < 24) { if (s.compare(i, 3, "~n~") == 0) o += ' '; i = e; continue; } } o += s[i]; } return o; }
void Names::fill() const { std::call_once(once, [&] {
    for (auto& i : lib.items) if (i.kind == Kind::model) { auto s = lower(stem(i.name)); models.emplace(joaat(s), s); }
    for (auto& i : lib.items) if (extension(i.name) == "gxt" && lower(i.file).find("american") != std::string::npos) if (auto w = Words::open(i.load())) for (auto& t : w->tables) for (auto& l : t.lines) texts[i.episode].emplace(l.key, plainWords(l.text)); }); }
std::optional<std::string> Names::model(uint32_t h) const { fill(); auto i = models.find(h); if (i == models.end()) return {}; return i->second; }
std::optional<std::string> Names::word(const std::string& w, const std::string& ep) const { fill(); uint32_t h = joaat(w); for (auto& e : {ep, std::string()}) if (auto t = texts.find(e); t != texts.end()) if (auto i = t->second.find(h); i != t->second.end()) return i->second; return {}; }
} // namespace iv
