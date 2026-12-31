#include "shape.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <unordered_map>

namespace iv {
float length(Vec3 a) { return std::sqrt(dot(a, a)); }
void Bounds::add(Vec3 p) { low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)}; high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)}; }
size_t Shape::triangles() const { size_t n = 0; for (auto& g : groups) n += g.faces.size() / 3; return n; }
Bounds Shape::bounds() const { Bounds b; for (auto& g : groups) for (auto& c : g.corners) b.add(c.p); return b; }
void Shape::change(const std::function<Vec3(Vec3)>& f) { for (auto& g : groups) for (auto& c : g.corners) c.p = f(c.p); }
std::string plainName(const std::string& s) { std::string o; for (char c : s) o += strchr("/\\:", c) && c ? '_' : c; return !o.empty() && o[0] == '.' ? "_" + o : o; }
bool fits(const Shape& s, Bounds old) { auto b = s.bounds(); float k = length(old.high - old.low) / std::max(1e-6f, length(b.high - b.low)); return k <= 4 && k >= 0.25f; }
void fit(Shape& s, Bounds old) { auto b = s.bounds(); float k = length(old.high - old.low) / std::max(1e-6f, length(b.high - b.low)); Vec3 c = (b.low + b.high) * 0.5f, d = (old.low + old.high) * 0.5f; s.change([&](Vec3 p) { return (p - c) * k + d; }); }

namespace {
struct Spot { int32_t a, b, c, d; bool operator==(const Spot& o) const { return a == o.a && b == o.b && c == o.c && d == o.d; } };
struct Mix { size_t operator()(const Spot& k) const { uint64_t h = uint32_t(k.a) * 0x9E3779B97F4A7C15ull; h = (h ^ h >> 29 ^ uint32_t(k.b)) * 0xBF58476D1CE4E5B9ull; h = (h ^ h >> 32 ^ uint32_t(k.c)) * 0x94D049BB133111EBull; h = (h ^ h >> 29 ^ uint32_t(k.d)) * 0x9E3779B97F4A7C15ull; return size_t(h ^ h >> 32); } };
std::string trimmed(std::string s) { size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r"); return a == s.npos ? "" : s.substr(a, b - a + 1); }
/// Numbers as they stand in the file, whatever Windows' own sign for the decimal point is.
float real(const char* a, const char* e) { while (a < e && *a == '+') a++; double sign = 1; if (a < e && *a == '-') { sign = -1; a++; } double x = 0; bool any = false; while (a < e && *a >= '0' && *a <= '9') { x = x * 10 + (*a++ - '0'); any = true; } if (a < e && *a == '.') { a++; double k = 0.1; while (a < e && *a >= '0' && *a <= '9') { x += (*a++ - '0') * k; k *= 0.1; any = true; } } if (!any) return std::nanf(""); if (a < e && (*a == 'e' || *a == 'E')) { a++; bool minus = a < e && *a == '-'; if (a < e && (*a == '-' || *a == '+')) a++; int p = 0; while (a < e && *a >= '0' && *a <= '9' && p < 1000) p = p * 10 + (*a++ - '0'); x *= std::pow(10.0, minus ? -p : p); } return float(sign * x); }
void readLooks(const fs::path& p, std::map<std::string, Shape::Look>& out) {
    std::ifstream f(p, std::ios::binary); std::string l, name; bool any = false; while (std::getline(f, l)) { l = trimmed(l); auto s = l.find_first_of(" \t"); if (s == l.npos) continue; auto w = lower(l.substr(0, s)), x = trimmed(l.substr(s)); if (w == "newmtl") { name = x; out[x] = {}; any = true; } if (!any) continue;
        if (w == "kd") { const char* a = x.data(), *e = a + x.size(); for (float& c : out[name].color) { while (a < e && *a <= ' ') a++; const char* b = a; while (b < e && *b > ' ') b++; float v = real(a, b); c = std::isfinite(v) ? std::clamp(v, 0.f, 1.f) : 0.8f; a = b; } }
        // The name can follow options and can hold spaces.
        if (w == "map_kd") { if (x[0] == '-') x = x.substr(x.find_last_of(" \t") + 1); std::replace(x.begin(), x.end(), '\\', '/'); auto n = path(x); for (auto& q : {p.parent_path() / n, p.parent_path() / n.filename(), n}) { std::error_code e; if (fs::is_regular_file(q, e)) { out[name].picture = q; break; } } } }
}
Shape readObj(const fs::path& p) {
    std::ifstream f(p, std::ios::binary); if (!f) throw Problem(text(p.filename()) + " couldn't be read."); std::string b((std::istreambuf_iterator<char>(f)), {}); Shape out; std::vector<Vec3> v, n; std::vector<std::pair<float, float>> t; std::string name, mat; std::map<std::string, size_t> g; std::vector<std::unordered_map<Spot, uint32_t, Mix>> seen; size_t i = 0, e = b.size();
    auto word = [&]() -> std::pair<const char*, const char*> { while (i < e && (b[i] == ' ' || b[i] == '\t' || b[i] == '\r')) i++; size_t s = i; while (i < e && static_cast<unsigned char>(b[i]) > 32) i++; return {b.data() + s, b.data() + i}; }; auto num = [&] { auto [a, z] = word(); return a == z ? 0.f : real(a, z); }; auto rest = [&] { size_t s = i; while (i < e && b[i] != '\n') i++; return trimmed(b.substr(s, i - s)); };
    while (i < e) {
        auto [a, z] = word(); std::string w(a, z);
        if (w == "v") { float x = num(), y = num(), q = num(); v.push_back({x, y, q}); } else if (w == "vt") { float x = num(), y = num(); t.push_back({x, 1 - y}); } else if (w == "vn") { float x = num(), y = num(), q = num(); n.push_back({x, y, q}); }
        else if (w == "g" || w == "o") name = rest(); else if (w == "usemtl") mat = rest(); else if (w == "mtllib") readLooks(p.parent_path() / path(rest()), out.looks);
        else if (w == "f") {
            auto key = name + "\n" + mat; auto at = g.find(key); if (at == g.end()) { at = g.emplace(key, out.groups.size()).first; out.groups.push_back({name, mat, {}, {}}); seen.emplace_back(); } auto& k = out.groups[at->second]; auto& s = seen[at->second]; std::vector<uint32_t> l;
            for (;;) { auto [c, d] = word(); if (c == d) break; int32_t q[3] = {}; for (int x = 0; x < 3 && c <= d; x++) { bool minus = c < d && *c == '-'; if (minus) c++; int64_t y = 0; while (c < d && *c >= '0' && *c <= '9' && y < 1000000000) y = y * 10 + (*c++ - '0'); while (c < d && *c != '/') c++; c++; q[x] = int32_t(minus ? int64_t(x == 0 ? v.size() : x == 1 ? t.size() : n.size()) - y + 1 : y); }
                if (q[0] < 1 || size_t(q[0]) > v.size()) continue; auto [it, fresh] = s.emplace(Spot{q[0], q[1], q[2], 0}, uint32_t(k.corners.size())); if (fresh) { Shape::Corner x; x.p = v[size_t(q[0]) - 1]; if (q[2] > 0 && size_t(q[2]) <= n.size()) x.n = n[size_t(q[2]) - 1]; if (q[1] > 0 && size_t(q[1]) <= t.size()) { x.u = t[size_t(q[1]) - 1].first; x.v = t[size_t(q[1]) - 1].second; } k.corners.push_back(x); } l.push_back(it->second); }
            for (size_t x = 1; x + 1 < l.size(); x++) for (uint32_t c : {l[0], l[x], l[x + 1]}) k.faces.push_back(c);
        }
        while (i < e && b[i] != '\n') i++; i++;
    } return out;
}
Shape readStl(const fs::path& p) {
    std::ifstream f(p, std::ios::binary); if (!f) throw Problem(text(p.filename()) + " couldn't be read."); Data d((std::istreambuf_iterator<char>(f)), {}); Shape out; out.groups.push_back({text(p.stem()), "", {}, {}}); auto& g = out.groups[0]; std::unordered_map<Spot, uint32_t, Mix> seen; auto add = [&](Vec3 a) { int32_t k[3]; std::memcpy(k, &a, 12); auto [i, fresh] = seen.emplace(Spot{k[0], k[1], k[2], 0}, uint32_t(g.corners.size())); if (fresh) g.corners.push_back({a, {}, 0, 0}); g.faces.push_back(i->second); }; Blob b(d); size_t n = b.u32(80);
    if (d.size() >= 84 && d.size() == 84 + 50 * n) for (size_t i = 0; i < n; i++) for (size_t k = 0; k < 3; k++) { size_t o = 84 + 50 * i + 12 + 12 * k; add({b.f32(o), b.f32(o + 4), b.f32(o + 8)}); }
    else { std::string s(d.begin(), d.end()); if (s.compare(0, 5, "solid")) throw Problem(text(p.filename()) + " is damaged."); for (size_t i = 0; (i = s.find("vertex", i)) != s.npos;) { i += 6; float q[3]; for (float& c : q) { while (i < s.size() && s[i] <= ' ') i++; size_t a = i; while (i < s.size() && s[i] > ' ') i++; c = real(s.data() + a, s.data() + i); } add({q[0], q[1], q[2]}); } g.faces.resize(g.faces.size() / 3 * 3); }
    // Printing files are flat and hard-edged; each side gets corners of its own.
    Shape::Group h{g.name, "", {}, {}}; for (size_t i = 0; i + 2 < g.faces.size(); i += 3) { Vec3 q[3]; for (size_t k = 0; k < 3; k++) q[k] = g.corners[g.faces[i + k]].p; Vec3 m = cross(q[1] - q[0], q[2] - q[0]); float l = length(m); if (l < 1e-12f) continue; m = m * (1 / l); for (auto& c : q) { h.faces.push_back(uint32_t(h.corners.size())); h.corners.push_back({c, m, 0, 0}); } } g = std::move(h); return out;
}
}
Shape Shape::read(const fs::path& p, bool zUp) {
    auto ext = extension(text(p.filename())); auto s = ext == "obj" ? readObj(p) : ext == "stl" ? readStl(p) : throw Problem("WinIV reads .obj and .stl models."); std::erase_if(s.groups, [](auto& g) { return g.faces.size() < 3; }); if (s.groups.empty()) throw Problem("There's no surface in " + text(p.filename()) + ".");
    for (auto& g : s.groups) {
        bool bare = false; for (auto& c : g.corners) { if (!zUp) { c.p = {c.p.x, -c.p.z, c.p.y}; c.n = {c.n.x, -c.n.z, c.n.y}; } if (!std::isfinite(c.p.x) || !std::isfinite(c.p.y) || !std::isfinite(c.p.z)) throw Problem(text(p.filename()) + " has corners that aren't numbers."); if (!std::isfinite(c.u) || !std::isfinite(c.v)) c.u = c.v = 0; float l = dot(c.n, c.n); if (!(l >= 0.01f && l < 1e6f)) { c.n = {}; bare = true; } } if (!bare) continue;
        // Directions that are missing come from the sides around a corner.
        auto key = [](Vec3 a) { a = a + Vec3{}; int32_t k[3]; std::memcpy(k, &a, 12); return Spot{k[0], k[1], k[2], 0}; }; std::unordered_map<Spot, Vec3, Mix> sum; for (size_t i = 0; i + 2 < g.faces.size(); i += 3) { Vec3 a = g.corners[g.faces[i]].p, n = cross(g.corners[g.faces[i + 1]].p - a, g.corners[g.faces[i + 2]].p - a); for (size_t k = 0; k < 3; k++) { auto& x = sum[key(g.corners[g.faces[i + k]].p)]; x = x + n; } } for (auto& c : g.corners) if (dot(c.n, c.n) < 0.01f) { Vec3 n = sum[key(c.p)]; float l = length(n); c.n = l > 1e-12f ? n * (1 / l) : Vec3{0, 0, 1}; }
    } return s;
}
Shape Shape::simpler(float share) const {
    if (share >= 0.95f) return *this; size_t want = std::max<size_t>(12, size_t(float(triangles()) * share)); auto r = bounds(); float size = std::max(1e-4f, length(r.high - r.low)), a = 1e-4f, b = 0.5f; auto best = clustered(size * b, r.low, share > 0.15f);
    for (int i = 0; i < 9; i++) { float m = std::sqrt(a * b); auto s = clustered(size * m, r.low, share > 0.15f); if (s.triangles() > want) a = m; else { b = m; best = std::move(s); } } return best.triangles() ? best : *this;
}
Shape Shape::clustered(float cell, Vec3 low, bool sides) const {
    Shape out; out.looks = looks; for (auto& g : groups) {
        std::unordered_map<Spot, uint32_t, Mix> at; Group n{g.name, g.material, {}, {}}; std::vector<float> sum; std::vector<uint32_t> map; for (auto& c : g.corners) { Vec3 q = (c.p - low) * (1 / cell); int side = !sides ? 0 : std::abs(c.n.x) > 0.6f ? (c.n.x > 0 ? 1 : 2) : std::abs(c.n.y) > 0.6f ? (c.n.y > 0 ? 3 : 4) : c.n.z > 0 ? 5 : 6; auto [i, fresh] = at.emplace(Spot{int32_t(q.x), int32_t(q.y), int32_t(q.z), side}, uint32_t(n.corners.size())); if (fresh) { n.corners.push_back(c); sum.push_back(1); } else { auto& x = n.corners[i->second]; x.p = x.p + c.p; x.n = x.n + c.n; sum[i->second]++; } map.push_back(i->second); }
        for (size_t i = 0; i < n.corners.size(); i++) { auto& c = n.corners[i]; c.p = c.p * (1 / sum[i]); float l = length(c.n); c.n = l > 1e-6f ? c.n * (1 / l) : Vec3{0, 0, 1}; } for (size_t i = 0; i + 2 < g.faces.size(); i += 3) { uint32_t q[3] = {map[g.faces[i]], map[g.faces[i + 1]], map[g.faces[i + 2]]}; if (q[0] != q[1] && q[1] != q[2] && q[0] != q[2]) n.faces.insert(n.faces.end(), q, q + 3); } if (!n.faces.empty()) out.groups.push_back(std::move(n));
    } return out;
}

ObjText objText(const Model& m, const std::string& name, const std::function<std::string(const std::string&)>& file, std::optional<size_t> only) {
    ObjText o; o.obj = "# saved by WinIV\nmtllib " + name + ".mtl\n"; size_t base = 1; char b[300]; std::set<std::string> mats;
    std::vector<Model::Part> one{{name, 0, 0, m.meshes.size(), true}}; auto& parts = m.parts.empty() ? one : m.parts; for (size_t k = 0; k < parts.size(); k++) { if (only && *only != k) continue; auto& part = parts[k]; for (size_t i = 0; i < part.count; i++) {
        auto& x = m.meshes[part.first + i]; auto t = x.material.textures.find(Material::diffuse); std::string tex = t == x.material.textures.end() ? "" : t->second, mat = plainName(tex.empty() ? "plain" : tex); if (mats.insert(mat).second) { o.mtl += "newmtl " + mat + "\nKd 1 1 1\n"; if (auto f = tex.empty() ? "" : file(tex); !f.empty()) o.mtl += "map_Kd " + f + "\n"; }
        o.obj += "o " + plainName(part.name) + "_" + std::to_string(i + 1) + "\n"; for (auto& v : x.vertices) { snprintf(b, sizeof b, "v %.7g %.7g %.7g\nvt %.7g %.7g\nvn %.5g %.5g %.5g\n", v.at.x, v.at.z, -v.at.y, v.u, 1 - v.v, v.normal.x, v.normal.z, -v.normal.y); o.obj += b; }
        o.obj += "usemtl " + mat + "\n"; for (size_t j = 0; j + 2 < x.indices.size(); j += 3) { o.obj += "f"; for (size_t q = 0; q < 3; q++) { size_t n = base + x.indices[j + q]; snprintf(b, sizeof b, " %zu/%zu/%zu", n, n, n); o.obj += b; } o.obj += "\n"; } base += x.vertices.size(); } }
    return o;
}
} // namespace iv
