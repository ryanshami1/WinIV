#include "model.h"
#include <algorithm>
#include <cmath>

namespace iv {

Vec3 Matrix::turn(Vec3 p) const { return {m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z, m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z, m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z}; }
Vec3 Matrix::point(Vec3 p) const { Vec3 q = turn(p); return {q.x + m[0][3], q.y + m[1][3], q.z + m[2][3]}; }
Matrix Matrix::operator*(const Matrix& b) const {
    Matrix o; for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) o.m[r][c] = m[r][0] * b.m[0][c] + m[r][1] * b.m[1][c] + m[r][2] * b.m[2][c] + (c == 3 ? m[r][3] : 0);
    return o;
}

static std::string textureName(const std::string& s) { auto n = lower(s.substr(s.find_last_of('/') + 1)); auto d = n.find(".dds"); return d == std::string::npos ? n : n.substr(0, d); }
size_t Texture::bytes(uint32_t f, int w, int h) {
    size_t x = size_t(std::max(w, 1)), y = size_t(std::max(h, 1)), b = f == DXT1 ? 8 : f == DXT3 || f == DXT5 ? 16 : 0;
    return b ? (x + 3) / 4 * ((y + 3) / 4) * b : x * y * (f == 50 ? 1 : 4);
}
std::string Texture::formatName() const { return format == DXT1 ? "dxt1" : format == DXT3 ? "dxt3" : format == DXT5 ? "dxt5" : format == 21 || format == 22 ? "rgba" : format == 50 ? "grey" : "?" + std::to_string(format); }

Data Texture::pixels() const {
    size_t w = size_t(width), h = size_t(height); Data out(w * h * 4); if (data.size() < bytes(format, width, height)) return out;
    if (format == 50) { for (size_t i = 0; i < w * h; i++) { out[4 * i] = out[4 * i + 1] = out[4 * i + 2] = data[i]; out[4 * i + 3] = 255; } return out; }
    if (format != DXT1 && format != DXT3 && format != DXT5) { for (size_t i = 0; i < w * h; i++) { out[4 * i] = data[4 * i + 2]; out[4 * i + 1] = data[4 * i + 1]; out[4 * i + 2] = data[4 * i]; out[4 * i + 3] = format == 22 ? 255 : data[4 * i + 3]; } return out; }
    size_t each = format == DXT1 ? 8 : 16, at = 0;
    for (size_t by = 0; by < h; by += 4) for (size_t bx = 0; bx < w; bx += 4, at += each) {
        const uint8_t* c = data.data() + at + (each - 8); int a = c[0] | c[1] << 8, b = c[2] | c[3] << 8; int pal[4][4]{};
        auto rgb = [](int v, int* o) { o[0] = (v >> 11) * 255 / 31; o[1] = (v >> 5 & 63) * 255 / 63; o[2] = (v & 31) * 255 / 31; o[3] = 255; };
        rgb(a, pal[0]); rgb(b, pal[1]);
        for (int k = 0; k < 3; k++) if (a > b || format != DXT1) { pal[2][k] = (2 * pal[0][k] + pal[1][k]) / 3; pal[3][k] = (pal[0][k] + 2 * pal[1][k]) / 3; } else pal[2][k] = (pal[0][k] + pal[1][k]) / 2;
        pal[2][3] = 255; pal[3][3] = a > b || format != DXT1 ? 255 : 0;
        const uint8_t* q = data.data() + at; int al[8] = {q[0], q[1]}; uint64_t bits = 0;
        if (format == DXT5) { for (int k = 0; k < 6; k++) bits |= uint64_t(q[2 + k]) << (8 * k); for (int k = 2; k < 8; k++) al[k] = al[0] > al[1] ? ((8 - k) * al[0] + (k - 1) * al[1]) / 7 : k < 6 ? ((6 - k) * al[0] + (k - 1) * al[1]) / 5 : k == 6 ? 0 : 255; }
        for (size_t i = 0; i < 16; i++) {
            size_t x = bx + i % 4, y = by + i / 4; if (x >= w || y >= h) continue; const int* p = pal[c[4 + i / 4] >> (i % 4 * 2) & 3]; uint8_t* o = &out[4 * (y * w + x)];
            for (int k = 0; k < 4; k++) o[k] = uint8_t(p[k]);
            if (format == DXT3) o[3] = uint8_t((q[i / 2] >> (i % 2 * 4) & 15) * 17); else if (format == DXT5) o[3] = uint8_t(al[bits >> (3 * i) & 7]);
        }
    }
    return out;
}

std::optional<Texture> texture(const Resource& r, size_t t) {
    auto d = r.phys(t + 0x48); for (size_t q = 0x40; !d && q < 0x50; q += 4) d = r.phys(t + q); Texture x; x.width = r.v.u16(t + 0x1C); x.height = r.v.u16(t + 0x1E); x.format = r.v.u32(t + 0x20); x.levels = std::max(1, int(r.v.u8(t + 0x27))); if (!d || !x.width || !x.height) return {}; x.name = textureName(r.str(t + 0x14)); x.at = *d; x.data = r.p.slice(*d, x.wanted()); return x;
}
Textures textures(const Resource& r, size_t o) {
    Textures out; auto k = r.ptr(o + 16), a = r.ptr(o + 24); if (!k || !a) return out;
    for (size_t i = 0; i < r.v.u16(o + 20); i++) {
        auto t = r.ptr(*a + 4 * i); if (!t) continue;
        if (auto x = texture(r, *t)) out[r.v.u32(*k + 4 * i)] = std::move(*x);
    }
    return out;
}
Textures embedded(const Resource& r, size_t d) { auto g = r.ptr(d + 8); if (!g) return {}; auto t = r.ptr(*g + 4); return t ? textures(r, *t) : Textures{}; }

std::vector<Material> materials(const Resource& r, size_t d) {
    std::vector<Material> out; auto g = r.ptr(d + 8); if (!g) return out;
    for (size_t s : r.list(*g + 8)) {
        Material m; m.shader = lower(r.str(s + 0x44)); m.bucket = r.v.u8(s + 9); auto p = r.ptr(s + 0x14), ty = r.ptr(s + 0x24), hs = r.ptr(s + 0x34);
        if (p && ty && hs) for (size_t j = 0; j < std::min<size_t>(r.v.u32(s + 0x1C), 256); j++) if (auto x = r.ptr(*p + 4 * j)) { uint32_t h = r.v.u32(*hs + 4 * j); if (!r.v.u8(*ty + j)) m.textures[h] = textureName(r.str(*x + 0x14)); else if (*x + 16 <= r.v.size()) m.values[h] = {r.v.f32(*x), r.v.f32(*x + 4), r.v.f32(*x + 8), r.v.f32(*x + 12)}; }
        out.push_back(std::move(m));
    }
    return out;
}
std::vector<Matrix> skeleton(const Resource& r, size_t d) {
    std::vector<Matrix> out; auto s = r.ptr(d + 12); if (!s) return out; auto b = r.ptr(*s); if (!b) return out;
    for (size_t i = 0; i < r.v.u16(*s + 0x14); i++) {
        size_t o = *b + i * 0xE0; float x = r.v.f32(o + 0x40), y = r.v.f32(o + 0x44), z = r.v.f32(o + 0x48), w = r.v.f32(o + 0x4C), l = std::sqrt(x * x + y * y + z * z + w * w);
        if (l > 0.01f) { x /= l; y /= l; z /= l; w /= l; } else { x = y = z = 0; w = 1; }
        Matrix m{{{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), r.v.f32(o + 0x20)}, {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), r.v.f32(o + 0x24)}, {2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y), r.v.f32(o + 0x28)}}};
        auto up = r.ptr(o + 0x10); size_t parent = up && *up >= *b ? (*up - *b) / 0xE0 : i; out.push_back(parent < i ? out[parent] * m : m);
    }
    return out;
}

std::vector<Mesh> meshes(const Resource& r, size_t d, const std::vector<Material>& inherit, int level) {
    std::vector<Mesh> out; auto mats = materials(r, d); if (mats.empty()) mats = inherit; const Blob& v = r.v;
    std::optional<size_t> lod; for (size_t i = 0; i < 4 && (!lod || level > 0); i++) if (auto l = r.ptr(d + 0x40 + 4 * i); l && !r.list(*l).empty()) { if (lod) level--; lod = l; }
    if (!lod) return out;
    for (size_t m : r.list(*lod)) {
        auto map = r.ptr(m + 0x10); size_t gi = 0;
        for (size_t g : r.list(m + 4)) {
            size_t part = gi++; auto vb = r.ptr(g + 0x0C), ib = r.ptr(g + 0x1C); if (!vb || !ib) continue;
            auto decl = r.ptr(*vb + 0x10), vd = r.phys(*vb + 8), id = r.phys(*ib + 8); if (!vd) vd = r.phys(*vb + 0x18); if (!decl || !vd || !id) continue;
            size_t n = v.u16(*vb + 4), stride = v.u32(*vb + 0x0C), ni = v.u32(g + 0x2C); uint32_t flags = v.u32(*decl); uint64_t types = v.u64(*decl + 8);
            int off[16], o = 0; static const int sizes[16] = {2, 4, 6, 8, 4, 8, 12, 16, 4, 4, 4, 4, 4, 4, 4, 4};
            for (int e = 0; e < 16; e++) if (off[e] = -1; flags >> e & 1) { off[e] = o; o += sizes[types >> (4 * e) & 15]; }
            if (!n || !ni || stride < 12 || r.p.size() < *vd + n * stride || ni > r.p.size() / 2) continue;
            auto pal = r.ptr(g + 0x38); size_t palN = v.u16(g + 0x3E); Mesh x; x.skinned = v.u8(m + 0x15) == 1; x.bone = v.u8(m + 0x17); x.vertices.resize(n); x.indices.resize(ni);
            auto three = [&](size_t q) { return Vec3{r.p.f32(q), r.p.f32(q + 4), r.p.f32(q + 8)}; };
            for (size_t i = 0; i < n; i++) {
                size_t b = *vd + i * stride; Vertex& t = x.vertices[i]; t.at = three(b); if (off[3] >= 0) t.normal = three(b + size_t(off[3]));
                if (off[6] >= 0) { t.u = r.p.f32(b + size_t(off[6])); t.v = r.p.f32(b + size_t(off[6]) + 4); } if (off[4] >= 0) t.color = r.p.u32(b + size_t(off[4]));
                if (x.skinned && off[1] >= 0 && off[2] >= 0) for (size_t k = 0; k < 4; k++) { t.weight[k] = r.p.u8(b + size_t(off[1]) + k); size_t q = r.p.u8(b + size_t(off[2]) + k); t.bone[k] = uint8_t(pal && q < palN ? v.u16(*pal + 2 * q) : q); }
            }
            for (size_t i = 0; i < ni; i++) { uint16_t q = r.p.u16(*id + 2 * i); x.indices[i] = q < n ? q : 0; }
            size_t mi = map ? v.u16(*map + 2 * part) : 0; if (mi < mats.size()) x.material = mats[mi]; out.push_back(std::move(x));
        }
    }
    return out;
}

size_t Model::triangles() const { size_t n = 0; for (auto& m : meshes) n += m.indices.size() / 3; return n; }

/// People keep their models under numbers. The names behind them follow a pattern.
static std::string drawableName(uint32_t h) {
    static const auto names = [] { std::map<uint32_t, std::string> m; for (auto k : {"head", "uppr", "lowr", "suse", "hand", "feet", "jack", "hair", "sus2", "teef", "face", "decl", "berd", "accs", "task"}) for (int i = 0; i < 100; i++) for (auto e : {"_u", "_r", ""}) { char b[24]; snprintf(b, sizeof b, "%s_%03d%s", k, i, e); m[joaat(b)] = b; } return m; }(); auto i = names.find(h); if (i != names.end()) return i->second; char b[12]; snprintf(b, sizeof b, "%08x", h); return b;
}
Model openModel(const Library& lib, const Item& item) { return openModel(lib, item, item.load()); }
Model openModel(const Library& lib, const Item& item, const Data& d_) {
    Model out; auto r = Resource::open(d_); if (!r) throw Problem("This file can't be read as a model."); std::string ext = extension(item.file), name = stem(item.file);
    auto add = [&](Textures t, std::pair<std::string, std::string> home = {}) { for (auto& [k, x] : t) { std::string n = x.name; x.home = home; out.textures.emplace(n, std::move(x)); } };
    auto dictionary = [&](const std::string& n) { if (auto i = lib.find(n + ".wtd", item.episode)) if (auto t = Resource::open(i->load())) add(textures(*t), {i->archive, i->name}); };
    auto place = [&](std::vector<Mesh> list, const std::vector<Matrix>& bones) { for (auto& m : list) {
        if (!m.skinned && m.bone > 0 && size_t(m.bone) < bones.size()) for (auto& v : m.vertices) { v.at = bones[size_t(m.bone)].point(v.at); v.normal = bones[size_t(m.bone)].turn(v.normal); }
        out.meshes.push_back(std::move(m)); } };
    if (ext == "wdd") for (auto& [h, d] : r->dictionary()) { size_t from = out.meshes.size(); add(embedded(*r, d)); place(meshes(*r, d), skeleton(*r, d)); out.parts.push_back({drawableName(h), d, from, out.meshes.size() - from, true}); }
    else {
        size_t d = ext == "wft" ? r->ptr(0xB4).value_or(0) : 0; auto bones = skeleton(*r, d); add(embedded(*r, d)); auto whole = meshes(*r, d); place(whole, bones); if (!whole.empty()) out.parts.push_back({name, d, 0, out.meshes.size(), true});
        // Lampposts, cars and other things that break are stored in pieces, one for each bone.
        if (auto kids = r->ptr(0xD4); ext == "wft" && kids) { auto mats = materials(*r, d); for (size_t i = 0; i < r->v.u8(0x1F3); i++) if (auto k = r->ptr(*kids + 4 * i)) if (auto q = r->ptr(*k + 0x90)) {
            auto list = meshes(*r, *q, mats); for (auto& m : list) m.bone = r->v.u16(*k + 14); if (!whole.empty() && std::all_of(whole.begin(), whole.end(), [](const Mesh& m) { return m.skinned; }) == false) continue; place(std::move(list), bones); } }
        size_t had = out.parts.empty() ? 0 : out.parts[0].count; if (out.meshes.size() > had) out.parts.push_back({"wheel_and_pieces", 0, had, out.meshes.size() - had, false});
    }
    dictionary(name); for (std::string n = name; ;) { auto i = lib.parents.find(n); if (i == lib.parents.end() || i->second == n) break; n = i->second; dictionary(n); if (out.textures.size() > 4000) break; }
    if (ext == "wft" && lower(item.archive).find("vehicles") != std::string::npos) dictionary("vehshare");
    bool first = true; for (auto& m : out.meshes) for (auto& v : m.vertices) { Vec3 p = v.at; if (first) { out.low = out.high = p; first = false; }
        out.low = {std::min(out.low.x, p.x), std::min(out.low.y, p.y), std::min(out.low.z, p.z)}; out.high = {std::max(out.high.x, p.x), std::max(out.high.y, p.y), std::max(out.high.z, p.z)}; }
    return out;
}
std::vector<Texture> openTextures(const Item& item) {
    auto r = Resource::open(item.load()); if (!r) throw Problem("This file can't be read as a set of pictures."); std::vector<Texture> out;
    for (auto& [k, t] : textures(*r)) out.push_back(std::move(t)); std::sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.name < b.name; }); return out;
}
std::string openText(const Item& item, size_t most) {
    Data d = item.load(); std::string o; size_t n = std::min(d.size(), most);
    for (size_t i = 0; i < n; i++) { uint8_t c = d[i]; if (c == '\r') continue; if (c < 9) return ""; if (c < 128) o.push_back(char(c)); else { o.push_back(char(0xC0 | c >> 6)); o.push_back(char(0x80 | (c & 63))); } }
    return o;
}
} // namespace iv
