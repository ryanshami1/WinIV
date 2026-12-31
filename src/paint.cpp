#include "paint.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace iv {
Sight::Sight(Vec3 lo, Vec3 hi, const Camera& c, float a) : aspect(a) {
    mid = (lo + hi) * 0.5f; radius = std::max(0.01f, length(hi - lo) / 2); const float fov = 0.6f; half = std::tan(fov / 2); reach = radius / std::sin(fov / 2) * std::max(1.0f, 1 / a) * c.zoom; Vec3 back{std::cos(c.tilt) * std::sin(c.turn), -std::cos(c.tilt) * std::cos(c.turn), std::sin(c.tilt)}; eye = mid + back * reach; way = back * -1.f; right = cross(way, {0, 0, 1}); right = right * (1 / std::max(1e-6f, length(right))); up = cross(right, way);
}
Vec3 Sight::ray(float x, float y) const { Vec3 d = way + right * ((x * 2 - 1) * half * aspect) + up * ((1 - y * 2) * half); return d * (1 / length(d)); }

Easel::Easel(const Model& m, size_t first, size_t count, std::map<std::string, Canvas> c, const std::function<bool(const Mesh&)>& solid) : canvases(std::move(c)) {
    Bounds all; for (size_t i = first; i < std::min(m.meshes.size(), first + count); i++) { auto& x = m.meshes[i]; if (x.vertices.empty()) continue; Shape s; s.corners = &x.vertices; s.faces = &x.indices; auto t = x.material.textures.find(Material::diffuse); s.picture = t == x.material.textures.end() ? "" : t->second; s.solid = !canvases.count(s.picture) || solid(x); for (auto& v : x.vertices) { s.at.push_back(v.at); s.box.add(v.at); all.add(v.at); } shapes.push_back(std::move(s)); }
    whole = shapes.empty() ? 1 : std::max(0.01f, length(all.high - all.low) / 2); size = whole * 0.06f;
}
Easel::Sheet* Easel::sheet(const std::string& n) { auto i = sheets.find(n); if (i != sheets.end()) return &i->second; auto c = canvases.find(n); if (c == canvases.end() || c->second.width < 1 || c->second.height < 1 || c->second.dots->size() != size_t(c->second.width) * size_t(c->second.height) * 4) return nullptr; Sheet s; s.on = c->second; s.first = *s.on.dots; return &sheets.emplace(n, std::move(s)).first->second; }
/// Covers one dot. Going over it again in the same stroke only counts if it is covered more. Without a colour, the original comes back.
void Easel::Sheet::dot(int x, int y, const Vec3* c, float much) { size_t i = size_t(y) * size_t(on.width) + size_t(x), o = i * 4; if (much <= cover[i]) return; cover[i] = much; const float want[3] = {c ? c->x * 255 : first[o], c ? c->y * 255 : first[o + 1], c ? c->z * 255 : first[o + 2]}; for (size_t k = 0; k < 3; k++) { float a = before[o + k]; (*on.dots)[o + k] = uint8_t(std::clamp(a + (want[k] - a) * much + 0.5f, 0.f, 255.f)); } area.add(x, y); fresh.add(x, y); }

std::optional<Easel::Hit> Easel::hit(Vec3 o, Vec3 d) const {
    float best = std::numeric_limits<float>::infinity(); std::optional<Hit> h; for (size_t k = 0; k < shapes.size(); k++) { auto& s = shapes[k];
        float near = -1e30f, far = 1e30f; for (auto [p, w, lo, hi] : {std::array{o.x, d.x, s.box.low.x, s.box.high.x}, {o.y, d.y, s.box.low.y, s.box.high.y}, {o.z, d.z, s.box.low.z, s.box.high.z}}) { if (std::abs(w) < 1e-12f) { if (p < lo || p > hi) far = -1e30f; continue; } float a = (lo - p) / w, b = (hi - p) / w; near = std::max(near, std::min(a, b)); far = std::min(far, std::max(a, b)); } if (near > far + 0.001f) continue;
        auto& f = *s.faces; for (size_t q = 0; q + 2 < f.size(); q += 3) { Vec3 p = s.at[f[q]], e = s.at[f[q + 1]] - p, g = s.at[f[q + 2]] - p, c = cross(d, g); float t = dot(e, c); if (std::abs(t) < 1e-12f) continue; Vec3 r = o - p; float u = dot(r, c) / t; if (u < 0 || u > 1) continue; Vec3 w = cross(r, e); float v = dot(d, w) / t; if (v < 0 || u + v > 1) continue; float z = dot(g, w) / t; if (z < 1e-4f || z >= best) continue;
            Vec3 n = cross(e, g); n = n * (1 / std::max(1e-20f, length(n))); if (dot(n, d) > 0) n = n * -1.f; best = z; auto& a = (*s.corners)[f[q]]; auto& b = (*s.corners)[f[q + 1]]; auto& y = (*s.corners)[f[q + 2]]; h = Hit{o + d * z, n, k, a.u * (1 - u - v) + b.u * u + y.u * v, a.v * (1 - u - v) + b.v * u + y.v * v}; } } return h;
}
/// Colours everything within the brush around a place, on the side it was touched from.
void Easel::dab(Vec3 p, Vec3 n) {
    bool pic = tool == Tool::sticker; float r = size; if (pic && sticker.dots.empty()) return;
    // A sticker stands upright, seen from outside.
    Vec3 side = cross({0, 0, 1}, n); if (length(side) < 0.2f) side = cross({0, 1, 0}, n); side = side * (1 / length(side)); Vec3 up = cross(n, side), right = side * std::cos(turned) + up * std::sin(turned), top = up * std::cos(turned) - side * std::sin(turned); float hx = r, hy = r; if (pic) { float m = float(std::max(sticker.width, sticker.height)); hx = r * float(sticker.width) / m; hy = r * float(sticker.height) / m; } float reach = pic ? std::hypot(hx, hy) : r;
    auto clear = [&](Vec3 lo, Vec3 hi) { return hi.x < p.x - reach || hi.y < p.y - reach || hi.z < p.z - reach || lo.x > p.x + reach || lo.y > p.y + reach || lo.z > p.z + reach; };
    for (auto& s : shapes) {
        if (s.solid || clear(s.box.low, s.box.high)) continue; Sheet* x = nullptr; auto& f = *s.faces;
        for (size_t q = 0; q + 2 < f.size(); q += 3) {
            Vec3 a = s.at[f[q]], b = s.at[f[q + 1]], c = s.at[f[q + 2]]; Bounds box; box.add(a); box.add(b); box.add(c); if (clear(box.low, box.high)) continue; Vec3 e = b - a, g = c - a, m = cross(e, g); float area = length(m); if (area < 1e-12f) continue; float facing = std::abs(dot(m, n) / area); if (facing < 0.05f || (pic && facing < 0.3f)) continue;
            if (!x) { x = sheet(s.picture); if (!x) break; if (x->before.empty()) { x->before = *x->on.dots; x->cover.assign(x->before.size() / 4, 0); x->area = {}; } } int iw = x->on.width, ih = x->on.height; float W = float(iw), H = float(ih); auto& v0 = (*s.corners)[f[q]]; auto& v1 = (*s.corners)[f[q + 1]]; auto& v2 = (*s.corners)[f[q + 2]];
            float ax = v0.u * W - 0.5f, ay = v0.v * H - 0.5f, bx = v1.u * W - 0.5f, by = v1.v * H - 0.5f, cx = v2.u * W - 0.5f, cy = v2.v * H - 0.5f, ux = bx - ax, uy = by - ay, vx = cx - ax, vy = cy - ay, det = ux * vy - uy * vx; if (!std::isfinite(det) || std::abs(det) < 1e-6f) continue;
            // Only the part of the picture that the brush can reach on this triangle.
            float ee = dot(e, e), eg = dot(e, g), gg = dot(g, g), k = ee * gg - eg * eg; if (k <= 0) continue; Vec3 ge = (e * gg - g * eg) * (1 / k), gh = (g * ee - e * eg) * (1 / k), gx = ge * ux + gh * vx, gy = ge * uy + gh * vy, pa = p - a; float mx = ax + dot(gx, pa), my = ay + dot(gy, pa), ex = length(gx) * reach + 1, ey = length(gy) * reach + 1;
            float x0 = std::max(std::min({ax, bx, cx}) - 1, mx - ex), x1 = std::min(std::max({ax, bx, cx}) + 1, mx + ex), y0 = std::max(std::min({ay, by, cy}) - 1, my - ey), y1 = std::min(std::max({ay, by, cy}) + 1, my + ey); if (!(x0 <= x1 && y0 <= y1) || x1 - x0 > 8192 || y1 - y0 > 8192 || std::abs(x0) > 1e7f || std::abs(y0) > 1e7f) continue;
            // Edges are let out by one dot, so no line of the old picture shows between two pieces.
            float slack = (std::hypot(ux, uy) + std::hypot(vx, vy) + std::hypot(cx - bx, cy - by)) / 2 / std::abs(det);
            for (int yy = int(std::ceil(y0)); float(yy) <= y1; yy++) for (int xx = int(std::ceil(x0)); float(xx) <= x1; xx++) {
                float qx = float(xx) - ax, qy = float(yy) - ay, u = (qx * vy - qy * vx) / det, v = (ux * qy - uy * qx) / det; if (u < -slack || v < -slack || u + v > 1 + slack) continue; Vec3 w = a + e * u + g * v - p, tint = color; float much;
                if (pic) { if (std::abs(dot(w, n)) > r) continue; float sx = dot(w, right) / hx, sy = dot(w, top) / hy; if (std::abs(sx) > 1 || std::abs(sy) > 1) continue; float px = (sx + 1) / 2 * float(sticker.width) - 0.5f, py = (1 - sy) / 2 * float(sticker.height) - 0.5f; int i = int(std::floor(px)), j = int(std::floor(py)); float fx = px - float(i), fy = py - float(j), sum[4] = {}; for (int t = 0; t < 4; t++) { int tx = i + (t & 1), ty = j + (t >> 1); if (tx < 0 || ty < 0 || tx >= sticker.width || ty >= sticker.height) continue; auto o = &sticker.dots[(size_t(ty) * size_t(sticker.width) + size_t(tx)) * 4]; float z = (t & 1 ? fx : 1 - fx) * (t >> 1 ? fy : 1 - fy) * float(o[3]) / 255; for (int l = 0; l < 3; l++) sum[l] += z * float(o[l]) / 255; sum[3] += z; } if (sum[3] <= 0.001f) continue; tint = Vec3{sum[0], sum[1], sum[2]} * (1 / sum[3]); much = sum[3] * strength; }
                else { float z = length(w) / r; if (z >= 1) continue; much = strength * std::min(1.f, (1 - z) / std::max(0.02f, soft)); } if (much > 0) x->dot((xx % iw + iw) % iw, (yy % ih + ih) % ih, tool == Tool::eraser ? nullptr : &tint, much); }
        }
    }
}
bool Easel::grab(const Sight& s, float x, float y) {
    missed = false; if (tool == Tool::turn) return false; auto h = hit(s.eye, s.ray(x, y)); if (!h) return false; auto& t = shapes[h->shape]; if (t.solid) { missed = true; return false; }
    if (tool == Tool::dropper) { if (auto q = sheet(t.picture)) { float u = h->u - std::floor(h->u), v = h->v - std::floor(h->v); auto o = &(*q->on.dots)[(size_t(std::min(q->on.height - 1, int(v * float(q->on.height)))) * size_t(q->on.width) + size_t(std::min(q->on.width - 1, int(u * float(q->on.width))))) * 4]; color = {float(o[0]) / 255, float(o[1]) / 255, float(o[2]) / 255}; tool = Tool::brush; } return true; }
    lx = x; ly = y; spot = h->at; auto twice = [&](Vec3 p, Vec3 n) { dab(p, n); if (mirror) dab({-p.x, p.y, p.z}, {-n.x, n.y, n.z}); }; twice(h->at, h->normal); return true;
}
void Easel::carry(const Sight& s, float x, float y) {
    if (!spot || (tool != Tool::brush && tool != Tool::eraser)) return; auto h = hit(s.eye, s.ray(x, y)); float far = h ? length(*spot - h->at) : whole * 0.2f; int n = std::clamp(int(far / (size * 0.3f)), 1, 40);
    for (int i = 1; i <= n; i++) { float f = float(i) / float(n); if (auto q = hit(s.eye, s.ray(lx + (x - lx) * f, ly + (y - ly) * f)); q && !shapes[q->shape].solid) { spot = q->at; dab(q->at, q->normal); if (mirror) dab({-q->at.x, q->at.y, q->at.z}, {-q->normal.x, q->normal.y, q->normal.z}); } } lx = x; ly = y;
}
void Easel::finish() {
    spot.reset(); std::vector<Patch> l; for (auto& [n, s] : sheets) { if (s.before.empty()) continue; if (s.area.any()) { Patch p{n, s.area, {}}; for (int y = s.area.y0; y <= s.area.y1; y++) { auto o = s.before.begin() + ptrdiff_t((size_t(y) * size_t(s.on.width) + size_t(s.area.x0)) * 4); p.dots.insert(p.dots.end(), o, o + (s.area.x1 - s.area.x0 + 1) * 4); } l.push_back(std::move(p)); } s.before = {}; s.cover = {}; s.area = {}; } if (l.empty()) return; steps.push_back(std::move(l)); if (steps.size() > 60) steps.erase(steps.begin());
}
void Easel::undo() { if (steps.empty()) return; for (auto& p : steps.back()) { auto& s = sheets.at(p.sheet); auto from = p.dots.begin(); int n = (p.area.x1 - p.area.x0 + 1) * 4; for (int y = p.area.y0; y <= p.area.y1; y++, from += n) std::copy(from, from + n, s.on.dots->begin() + ptrdiff_t((size_t(y) * size_t(s.on.width) + size_t(p.area.x0)) * 4)); s.fresh.add(p.area.x0, p.area.y0); s.fresh.add(p.area.x1, p.area.y1); } steps.pop_back(); }
std::vector<std::string> Easel::changed() const { std::vector<std::string> o; if (steps.empty()) return o; for (auto& [n, s] : sheets) if (*s.on.dots != s.first) o.push_back(n); return o; }
std::map<std::string, Easel::Area> Easel::fresh() { std::map<std::string, Area> o; for (auto& [n, s] : sheets) if (s.fresh.any()) { o[n] = s.fresh; s.fresh = {}; } return o; }
} // namespace iv
