#include "daylight.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace iv {
const char* title(Weather w) { static const char* const n[] = {"clear", "sunny", "windy", "cloudy", "rain", "drizzle", "fog", "storm"}; return n[int(w)]; }
float cover(Weather w) { static const float n[] = {0.12f, 0.3f, 0.42f, 0.72f, 0.9f, 0.8f, 0.75f, 0.95f}; return n[int(w)]; }
float sight(Weather w) { return w == Weather::fog ? 420.f : w == Weather::rain || w == Weather::storm ? 1100.f : 2600.f; }
static std::vector<float> numbers(const std::string& l) { std::vector<float> o; std::istringstream q(l); for (std::string s; q >> s;) { char* e; float f = std::strtof(s.c_str(), &e); if (!*e) o.push_back(f); } return o; }
static float clocked(float h) { return h - std::floor(h / 24) * 24; }

static const float hours[] = {0, 5, 6, 7, 9, 12, 18, 19, 20, 21, 22, 24};
std::shared_ptr<const TimeCycle> TimeCycle::read(const std::string& text) { auto o = std::make_shared<TimeCycle>(); std::istringstream in(text); for (std::string l; std::getline(in, l);) if (!l.empty() && l[0] != '/') if (auto n = numbers(l); n.size() >= 120) o->rows.push_back(std::move(n)); if (o->rows.size() < size_t(weathers) * 11) return nullptr; return o; }
Daylight TimeCycle::at(float hour, Weather w) const {
    float h = clocked(hour); size_t i = 0; while (i < 10 && hours[i + 1] <= h) i++; auto &a = rows[size_t(w) * 11 + i], &b = rows[size_t(w) * 11 + (i + 1) % 11]; float f = (h - hours[i]) / (hours[i + 1] - hours[i]); auto v = [&](size_t c) { return a[c] + (b[c] - a[c]) * f; }; auto rgb = [&](size_t c, float s = 1 / 255.f) { return Vec3{v(c), v(c + 1), v(c + 2)} * s; }; auto bit = [&](size_t c) { return rgb(c, 1); };
    Daylight o; o.ambient0 = rgb(0) * v(58); o.ambient1 = rgb(3) * v(59); o.sun = rgb(6) * v(57); o.corona = rgb(18); o.sunSize = v(21); o.sunPower = v(61); o.fogStart = v(24); Vec3 q = rgb(31); o.water = {q.x, q.y, q.z, v(34) / 255}; o.exposure = v(35); o.threshold = v(36); o.grey = v(37); o.bloom = v(38); o.correct = rgb(39) * 2.f;
    o.close = bit(45); o.distant = bit(48); o.depth0 = v(51); o.depth1 = std::max(v(52), v(51) + 1); o.least = v(53); o.most = v(54); o.skyPower = v(60); o.skyExposure = v(63); o.sky = bit(64); o.west = bit(67); o.east = bit(70); o.edge = bit(73); o.azimuthHeight = v(77); o.azimuthStrength = v(78); o.cloud = bit(81); return o;
}
Vec3 TimeCycle::sun(float hour) { float h = clocked(hour); bool day = h >= 5.5f && h < 20.5f; float p = day ? (h - 5.5f) / 15 : (h < 5.5f ? h + 3.5f : h - 20.5f) / 9, a = p * 3.14159265f; Vec3 d{std::cos(a), -0.42f, std::max(0.06f, std::sin(a) * (day ? 1.05f : 0.9f))}; return d * (1 / length(d)); }
float TimeCycle::night(float hour) { float h = clocked(hour); auto s = [&](float a, float b) { float t = std::clamp((h - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }; return h < 12 ? 1 - s(5.5f, 6.6f) : s(19, 20.3f); }

std::vector<Four> farStreets(const std::string& f) {
    Blob b(Data(f.begin(), f.end())); std::vector<Four> o; if (b.size() <= 776) return o; size_t n = b.u32(0), g = b.u32(4); if (n < 2 || n >= 100000 || !g || g >= 20000 || b.size() < 776 + 6 * n + 12 * g) return o; auto at = [&](size_t i) { size_t p = 776 + 6 * i; return Vec3{float(int16_t(b.u16(p))), float(int16_t(b.u16(p + 2))), float(int16_t(b.u16(p + 4)))}; };
    for (size_t k = 0; k < g; k++) { size_t p = 776 + 6 * n + 12 * k, from = b.u16(p + 8), len = b.u16(p + 10); if (len < 2 || from + len > n) continue; for (size_t i = from; i + 1 < from + len; i++) { Vec3 a = at(i), c = at(i + 1); float l = length(c - a); if (l > 1 && l < 400) { o.push_back({a.x, a.y, a.z, l}); o.push_back({c.x, c.y, c.z, float((i * 7919) % 1000) / 1000}); } } } return o;
}
std::vector<Four> water(const std::string& text) {
    std::vector<Four> o; float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; auto quad = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d) { for (auto& q : {a, b, c, c, b, d}) o.push_back({q.x, q.y, q.z, 1}); }; std::istringstream in(text);
    for (std::string l; std::getline(in, l);) { auto n = numbers(l); if (n.size() < 28) continue; Vec3 c[4]; for (size_t k = 0; k < 4; k++) c[k] = {n[k * 7], n[k * 7 + 1], n[k * 7 + 2]}; if (length(c[0] - c[3]) == 0) continue; quad(c[0], c[1], c[2], c[3]); if (std::abs(c[0].z) < 0.5f) for (auto& q : c) { x0 = std::min(x0, q.x); y0 = std::min(y0, q.y); x1 = std::max(x1, q.x); y1 = std::max(y1, q.y); } }
    if (x0 >= x1) return o; const float e = 9000; auto strip = [&](float a, float b, float c, float d) { quad({a, b, 0}, {c, b, 0}, {a, d, 0}, {c, d, 0}); }; strip(-e, -e, e, y0); strip(-e, y1, e, e); strip(-e, y0, x0, y1); strip(x1, y0, e, y1); return o;
}

static std::vector<std::pair<Lamp, int>> lampsAt(const Resource& r, size_t p, size_t n) {
    std::vector<std::pair<Lamp, int>> out; auto& v = r.v; if (!n || n >= 256) return out; auto vec = [&](size_t o) { return Vec3{v.f32(o), v.f32(o + 4), v.f32(o + 8)}; };
    for (size_t i = 0; i < n; i++) { size_t o = p + i * 0x6C; if (o + 0x6C > v.size()) break; uint32_t c = v.u32(o + 40), kind = v.u32(o + 88); Vec3 aim = vec(o + 16); float l = length(aim); Lamp q; q.range = v.f32(o + 56); q.power = v.f32(o + 60); if (!(q.range > 0.1f && q.range < 500 && q.power > 0 && q.power < 1000 && l > 0.1f && l < 2)) continue; q.at = vec(o + 4); q.aim = aim * (1 / l); q.color = Vec3{float(c & 255), float(c >> 8 & 255), float(c >> 16 & 255)} * (1 / 255.f); q.corona = v.f32(o + 64); q.cone = std::clamp(v.f32(o + 72), 5.f, 89.f); q.spot = kind >> 24 == 2; q.signal = (kind & 255) == 7; out.push_back({q, v.u16(o + 0x68)}); } return out;
}
std::vector<Lamp> lamps(const Resource& r, size_t d) { std::vector<Lamp> o; if (auto p = r.ptr(d + 0x80)) for (auto& [l, id] : lampsAt(r, *p, r.v.u16(d + 0x84))) o.push_back(l); return o; }
std::vector<Lamp> pieceLamps(const Resource& r, const Skeleton& s) { std::vector<Lamp> o; if (auto p = r.ptr(0x210)) for (auto& [l, id] : lampsAt(r, *p, r.v.u16(0x214))) { for (size_t b = 0; b < s.bones.size(); b++) if (s.bones[b].id == id) { l.at = s.bind[b].point(l.at); l.aim = s.bind[b].turn(l.aim); break; } o.push_back(l); } return o; }
Glow Glow::of(const Lamp& l, const Matrix& m, bool always) {
    Vec3 p = m.point(l.at), n = m.turn(l.aim), c = l.color * l.power; n = n * (1 / std::max(1e-6f, length(n))); float code = std::clamp(l.corona, 0.f, 3.f) + (always ? 100 : 0);
    // Traffic lights hold all three colours. The one whose turn it is burns: the code says street, then colour.
    if (l.signal) { int k = l.color.x > 0.9f && l.color.y < 0.1f ? 0 : l.color.y > 0.9f && l.color.x < 0.1f ? 2 : 1; code = std::clamp(l.corona, 0.05f, 3.f) + float(1000 * (1 + k + (std::abs(n.x) > std::abs(n.y) ? 3 : 0))); }
    return {{p.x, p.y, p.z, l.range}, {c.x, c.y, c.z, code}, {n.x, n.y, n.z, l.spot ? std::cos(l.cone * 3.14159265f / 180) : 2}};
}
LampGrid::LampGrid(std::vector<Glow> all, Vec3 mid) {
    const int n = side; const float half = float(n) * cell / 2; x = std::floor(mid.x / cell) * cell - half; y = std::floor(mid.y / cell) * cell - half; auto away = [&](const Glow& l) { return length(Vec3{l.at[0], l.at[1], l.at[2]} - mid); }; std::sort(all.begin(), all.end(), [&](auto& a, auto& b) { return away(a) < away(b); });
    std::vector<Vec3> sum(size_t(n) * n); for (auto& l : all) if (l.color[3] < 100) { int a = int(std::floor((l.at[0] - x) / cell)), b = int(std::floor((l.at[1] - y) / cell)); if (a >= 0 && b >= 0 && a < n && b < n) { float k = std::min(l.at[3], 30.f) / 30; auto& s = sum[size_t(b * n + a)]; s = s + Vec3{std::min(l.color[0], 24.f), std::min(l.color[1], 24.f), std::min(l.color[2], 24.f)} * (k * k); } }
    float w[9], whole = 0; for (int i = -4; i <= 4; i++) whole += w[i + 4] = std::exp(-float(i * i) / 7); for (int along : {1, n}) { auto o = sum; for (int b = 0; b < n; b++) for (int a = 0; a < n; a++) { Vec3 v; for (int d = -4; d <= 4; d++) { int p = (along == 1 ? a : b) + d; if (p >= 0 && p < n) v = v + sum[size_t(b * n + a + d * along)] * w[d + 4]; } o[size_t(b * n + a)] = v * (1 / whole); } sum = o; } for (auto& s : sum) haze.push_back({s.x, s.y, s.z, 0});
    if (all.size() > 6000) all.resize(6000); lights = std::move(all); std::vector<std::vector<std::pair<float, uint16_t>>> slot(size_t(n) * n);
    for (size_t i = 0; i < lights.size(); i++) { auto& l = lights[i]; float r = l.at[3] * 0.83f; auto sq = [&](float v, float c) { return int(std::floor((v - c) / cell)); }; int a0 = sq(l.at[0] - r, x), a1 = sq(l.at[0] + r, x), b0 = sq(l.at[1] - r, y), b1 = sq(l.at[1] + r, y); for (int b = std::max(0, b0); b <= std::min(n - 1, b1); b++) for (int a = std::max(0, a0); a <= std::min(n - 1, a1); a++) { float dx = x + (float(a) + 0.5f) * cell - l.at[0], dy = y + (float(b) + 0.5f) * cell - l.at[1], d = std::max(0.f, std::sqrt(dx * dx + dy * dy) - cell * 0.6f), reach = 1 - d / l.at[3]; if (reach > 0) slot[size_t(b * n + a)].push_back({reach * std::max({l.color[0], l.color[1], l.color[2]}), uint16_t(i)}); } }
    cells.assign(size_t(n) * n * deep, 0xFFFF); for (size_t k = 0; k < slot.size(); k++) { auto& s = slot[k]; std::sort(s.begin(), s.end(), [](auto& a, auto& b) { return a.first > b.first; }); for (size_t j = 0; j < std::min<size_t>(deep, s.size()); j++) cells[k * deep + j] = s[j].second; }
}
} // namespace iv
