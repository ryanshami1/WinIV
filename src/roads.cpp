#include "roads.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <queue>
#include <set>
#include <sstream>

namespace iv {
float between(Dice& d, float a, float b) { return a + (b - a) * float(d() % 65536) / 65536.f; }
int pick(Dice& d, int n) { return n > 0 ? int(d() % uint32_t(n)) : 0; }
static Vec3 level(Vec3 d) { d.z = 0; float n = length(d); return n > 0.01f ? d * (1 / n) : Vec3{0, 1, 0}; }

std::map<int, Data> Roads::files(const Library& lib, const std::string& episode) {
    // The episode's own streets if it brings some, else the first game's.
    for (auto& e : {episode, std::string()}) { std::map<int, Data> o; for (auto& i : lib.items) { auto n = lower(i.name); int k; char tail[8] = {}; if (i.episode == e && extension(n) == "nod" && std::sscanf(n.c_str(), "nodes%d.%3s", &k, tail) == 2) o[k] = i.load(); } if (!o.empty()) return o; }
    return {};
}
Roads::Roads(const std::map<int, Data>& files, bool boats) {
    std::map<int, std::pair<int, int>> base; std::vector<std::pair<int, Blob>> blobs; int n = 0;
    for (auto& [k, d] : files) { Blob b(d); size_t c = b.u32(0), l = b.u32(12); if (c > 1000000 || l > 1000000 || b.size() < 16 + 32 * c + 8 * l) continue; base[k] = {n, int(c)}; n += int(c); blobs.push_back({k, std::move(b)}); }
    nodes.reserve(size_t(n));
    for (auto& [k, b] : blobs) { auto [first, c] = base[k]; size_t ends = 16 + 32 * size_t(c); int all = int(b.u32(12));
        for (int i = 0; i < c; i++) { size_t o = 16 + 32 * size_t(i); uint32_t f = b.u32(o + 28); int m = int(f >> 16 & 15), l = b.u16(o + 18); bool boat = f >> 25 & 1; Node q; q.at = {float(b.get<int16_t>(o + 20)) / 8, float(b.get<int16_t>(o + 22)) / 8, float(b.get<int16_t>(o + 24)) / 64}; q.first = int(links.size()); q.boat = boat;
            if (boat == boats) for (int j = l; j < std::min(l + m, all); j++) { size_t p = ends + 8 * size_t(j); auto x = base.find(b.u16(p)); int to = b.u16(p + 2); if (x == base.end() || to >= x->second.second) continue; int w = b.u8(p + 5); links.push_back({first + i, x->second.first + to, w & 7, w >> 3 & 7, w >> 6, 0, false}); }
            q.count = int(links.size()) - q.first; if (!m && !boat) spots.push_back(first + i); nodes.push_back(q); } }
    for (auto& l : links) l.length = std::max(0.1f, length(nodes[size_t(l.from)].at - nodes[size_t(l.to)].at));
    // A light guards the junction it is nearest to, so only cars heading there stop.
    for (int i = 0; i < int(links.size()); i++) if (links[size_t(i)].light) { float a = ahead(i); int r = back(i); links[size_t(i)].stops = a <= 40 && a <= (r < 0 ? INFINITY : ahead(r)); }
    for (int i = 0; i < int(nodes.size()); i++) grid[key(int(std::floor(nodes[size_t(i)].at.x / cell)), int(std::floor(nodes[size_t(i)].at.y / cell)))].push_back(i);
}
int Roads::back(int l) const { auto& k = links[size_t(l)]; auto& n = nodes[size_t(k.to)]; for (int i = n.first; i < n.first + n.count; i++) if (links[size_t(i)].to == k.from) return i; return -1; }
/// How far on until streets cross.
float Roads::ahead(int l) const {
    int i = l; float d = links[size_t(l)].length / 2;
    for (int s = 0; s < 6; s++) { auto& k = links[size_t(i)]; auto& n = nodes[size_t(k.to)]; if (n.count != 2) return n.count > 2 ? d : INFINITY; int q = -1; for (int j = n.first; j < n.first + 2 && q < 0; j++) if (links[size_t(j)].to != k.from) q = j; if (q < 0) return INFINITY; d += links[size_t(q)].length; i = q; }
    return INFINITY;
}
std::vector<int> Roads::around(Vec3 p, float r) const {
    std::vector<int> o; int x = int(std::floor(p.x / cell)), y = int(std::floor(p.y / cell)), m = int(std::ceil(r / cell));
    for (int i = -m; i <= m; i++) for (int j = -m; j <= m; j++) { auto g = grid.find(key(x + i, y + j)); if (g != grid.end()) for (int n : g->second) if (length(nodes[size_t(n)].at - p) < r) o.push_back(n); } return o;
}
Vec3 Roads::along(int l) const { auto& k = links[size_t(l)]; return level(nodes[size_t(k.to)].at - nodes[size_t(k.from)].at); }
float Roads::side(int l, int lane) const {
    // The outer lanes leave room for cars parked at the kerb, which the game puts about 4.2 m from the middle of a two-lane street.
    auto& k = links[size_t(l)]; float x = float(lane) + 0.5f; bool last = lane == k.out - 1;
    if (!k.back) { float o = (x - float(k.out) / 2) * wide; return k.out < 2 ? 0 : last ? o - 1.05f : !lane ? o + 1.05f : o; } return x * wide - (last ? k.out == 1 ? 0.65f : 1.05f : 0);
}
/// Where a point is along a street, if it is on it.
static std::optional<std::pair<float, float>> beside(const Roads& r, int l, Vec3 p, float over) {
    auto& k = r.links[size_t(l)]; Vec3 a = r.nodes[size_t(k.from)].at, b = r.nodes[size_t(k.to)].at, d = r.along(l); float s = dot(p - a, d); if (s <= -over || s >= k.length + over || std::abs(p.z - a.z - (b.z - a.z) * std::clamp(s / k.length, 0.f, 1.f)) >= 5) return {}; return std::pair{s, dot(p - a, Roads::right(d))};
}
std::optional<Roads::Lane> Roads::lane(Vec3 p, const Vec3* facing, float within) const {
    std::optional<Lane> o; float best = INFINITY;
    for (int n : around(p, 130)) for (int l = nodes[size_t(n)].first; l < nodes[size_t(n)].first + nodes[size_t(n)].count; l++) { auto& k = links[size_t(l)]; if (!k.out) continue; auto q = beside(*this, l, p, 4); if (!q) continue; for (int i = 0; i < k.out; i++) { float c = std::abs(q->second - side(l, i)); if (facing) c += (1 - dot(*facing, along(l))) * 2.5f; if (c < within && c < best) { best = c; o = Lane{l, i, std::clamp(q->first, 0.f, k.length)}; } } }
    return o;
}
std::vector<Roads::Lane> Roads::lanes(Vec3 p, float within) const {
    std::vector<Lane> o; for (int n : around(p, 130)) for (int l = nodes[size_t(n)].first; l < nodes[size_t(n)].first + nodes[size_t(n)].count; l++) { auto& k = links[size_t(l)]; if (!k.out) continue; auto q = beside(*this, l, p, 3); if (!q) continue; int b = 0; for (int i = 1; i < k.out; i++) if (std::abs(q->second - side(l, i)) < std::abs(q->second - side(l, b))) b = i; if (std::abs(q->second - side(l, b)) < within) o.push_back({l, b, std::clamp(q->first, 0.f, k.length)}); } return o;
}
int Roads::next(int l, Dice& dice) const {
    Vec3 d = along(l); auto& k = links[size_t(l)]; auto& n = nodes[size_t(k.to)]; std::vector<std::pair<int, float>> o; float all = 0;
    for (int i = n.first; i < n.first + n.count; i++) if (links[size_t(i)].out > 0 && links[size_t(i)].to != k.from) { float w = std::max(0.05f, std::pow(std::max(0.f, dot(along(i), d) + 0.55f), 1.6f)); o.push_back({i, w}); all += w; }
    if (o.empty()) { int b = back(l); return b >= 0 && links[size_t(b)].out > 0 ? b : -1; } float r = between(dice, 0, all); for (auto& [i, w] : o) if ((r -= w) <= 0) return i; return o.back().first;
}
int Roads::lane(int l, int lane, int m) const { int n = links[size_t(m)].out; if (n <= 1) return 0; float t = dot(right(along(l)), along(m)); return t > 0.5f ? n - 1 : t < -0.5f ? 0 : std::min(lane, n - 1); }
std::vector<Roads::Way> Roads::points(int l, int lane, float s, float t0, float t1) const {
    auto& k = links[size_t(l)]; Vec3 a = nodes[size_t(k.from)].at, b = nodes[size_t(k.to)].at, r = right(along(l)) * side(l, lane); auto at = [&](float x) { return a + (b - a) * (x / k.length) + r; };
    float lo = std::min(std::max(s, t0), k.length * 0.5f), hi = std::max(k.length - t1, k.length * 0.55f); std::vector<Way> o{{at(std::max(s, lo))}}; if (k.light && k.stops && s < k.length / 2) o.push_back({at(std::max(s, k.length / 2)), k.light}); if (hi > s) o.push_back({at(hi)}); return o;
}
float Roads::corner(int l, int m) const { float c = dot(along(l), along(m)); return c > 0.93f ? 1 : std::min(10.f, 3 + side(m, 0) * 0.5f + (1 - c) * 4); }
std::vector<Roads::Way> Roads::route(Lane a, const std::vector<Lane>& ends) const {
    if (ends.empty()) return {}; std::vector<Way> o; auto s = [&](Vec3 p, int l) { return dot(p - nodes[size_t(links[size_t(l)].from)].at, along(l)); };
    for (auto& e : ends) if (e.link == a.link && e.along >= a.along) { for (auto& w : points(a.link, a.lane, a.along, 0, 0)) if (s(w.at, a.link) <= e.along + 0.1f) o.push_back(w); return o; }
    std::map<int, Lane> goals; for (auto& e : ends) goals.insert({e.link, e}); Vec3 goal = nodes[size_t(links[size_t(ends[0].link)].from)].at; std::unordered_map<int, float> cost{{a.link, links[size_t(a.link)].length - a.along}}; std::unordered_map<int, int> came; std::priority_queue<std::pair<float, int>, std::vector<std::pair<float, int>>, std::greater<>> heap; heap.push({0, a.link}); std::optional<Lane> b;
    for (int step = 0; !heap.empty() && step < 40000; step++) { int l = heap.top().second; heap.pop(); if (step) if (auto g = goals.find(l); g != goals.end()) { b = g->second; break; }
        auto& k = links[size_t(l)]; auto& n = nodes[size_t(k.to)]; for (int m = n.first; m < n.first + n.count; m++) if (links[size_t(m)].out > 0 && (links[size_t(m)].to != k.from || n.count == 1)) { float c = cost[l] + links[size_t(m)].length; auto q = cost.find(m); if (q == cost.end() || c < q->second) { cost[m] = c; came[m] = l; heap.push({c + length(nodes[size_t(links[size_t(m)].from)].at - goal), m}); } } }
    if (!b || !came.count(b->link)) return {}; std::vector<int> chain{b->link}; while (chain.size() < 5000) { auto p = came.find(chain.back()); if (p == came.end()) break; chain.push_back(p->second); if (p->second == a.link) break; } std::reverse(chain.begin(), chain.end()); int lane = a.lane;
    for (size_t i = 0; i < chain.size(); i++) { int l = chain[i]; if (i) lane = this->lane(chain[i - 1], lane, l); for (auto& w : points(l, lane, i ? 0 : a.along, i ? corner(chain[i - 1], l) : 0, i + 1 < chain.size() ? corner(l, chain[i + 1]) : 0)) if (i + 1 < chain.size() || s(w.at, l) < b->along) o.push_back(w); }
    return o;
}

int signal(int light, double time) { double t = std::fmod(time + (light == 2 ? 12 : 0), 24); return t < 9 ? 2 : t < 11 ? 1 : 0; }

static std::string trim(const std::string& s) { size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n"); return a == std::string::npos ? "" : s.substr(a, b - a + 1); }
Population::Population(const std::string& cycle, const std::string& peds, const std::string& carGroups) {
    std::string zone, l; for (std::istringstream in(cycle); std::getline(in, l);) { if (auto p = l.find("POPCYCLE_ZONE_"); p != std::string::npos) { zone = trim(l.substr(p + 14)); continue; } std::vector<int> n; std::istringstream w(l); for (std::string x; w >> x;) { char* e; long v = std::strtol(x.c_str(), &e, 10); if (!*e) n.push_back(int(v)); } if (n.size() >= 30 && !zone.empty()) table[zone].push_back(n); }
    for (std::istringstream in(peds); std::getline(in, l);) { auto s = lower(trim(l)); if (s.find("popcycle_group_") != std::string::npos) people.emplace_back(); else if (!s.empty() && s[0] != '#' && !people.empty()) people.back().push_back(s); }
    for (std::istringstream in(carGroups); std::getline(in, l);) { auto p = l.find("# POPCYCLE_GROUP_"); if (p == std::string::npos) continue; std::vector<std::string> o; std::istringstream w(lower(l.substr(0, p))); for (std::string x; std::getline(w, x, ',');) if (!(x = trim(x)).empty()) o.push_back(x); cars.push_back(o); }
}
Population::Mix Population::mix(const std::string& place, float hour) const {
    std::string k; for (char c : place) if (c != '\'') k += c == ' ' ? '_' : char(c >= 'a' && c <= 'z' ? c - 32 : c); auto z = table.find(k); if (z == table.end()) z = table.find("THE_" + k); if (z == table.end()) z = table.find("DOWNTOWN"); if (z == table.end() || z->second.size() < 12) return {};
    auto& r = z->second[size_t(std::clamp(int(hour / 2), 0, 11))]; Mix m; m.people = r[0]; m.cars = r[2]; for (int i = 0; i < 24; i++) if (r[size_t(6 + i)] > 0) m.groups.push_back({i, r[size_t(6 + i)]}); return m;
}
std::string Population::choose(const Mix& m, const std::vector<std::vector<std::string>>& lists, Dice& d) {
    int all = 0; auto good = [&](int g) { return size_t(g) < lists.size() && !lists[size_t(g)].empty(); }; for (auto& [g, w] : m.groups) if (good(g)) all += w; if (!all) return ""; int r = pick(d, all); for (auto& [g, w] : m.groups) if (good(g) && (r -= w) < 0) return lists[size_t(g)][size_t(pick(d, int(lists[size_t(g)].size())))]; return "";
}

std::vector<Zone> zones(const std::string& info, const std::function<std::string(const std::string&)>& words) {
    std::vector<Zone> o; std::istringstream in(info); for (std::string l; std::getline(in, l);) { std::vector<std::string> w; std::istringstream q(l); for (std::string x; std::getline(q, x, ',');) w.push_back(trim(x)); if (w.size() < 10) continue; float n[6]; bool ok = true; for (size_t i = 0; i < 6; i++) { char* e; n[i] = std::strtof(w[i + 2].c_str(), &e); ok = ok && !*e && !w[i + 2].empty(); } auto t = ok ? words(w[9]) : ""; if (t.empty()) continue;
        float x = (n[0] + n[3]) / 2, y = (n[1] + n[4]) / 2; o.push_back({n[0], n[1], n[3], n[4], t, x < -880 ? "alderney" : x < 330 && y < 1330 ? "algonquin" : y > 1330 ? "bohan" : "broker and dukes"}); }
    return o;
}
std::string nearest(const std::vector<Zone>& z, float x, float y) { const Zone* b = nullptr; auto size = [](const Zone& q) { return (q.x1 - q.x0) * (q.y1 - q.y0); }; for (auto& q : z) if (x > q.x0 && y > q.y0 && x < q.x1 && y < q.y1 && (!b || size(q) < size(*b))) b = &q; return b ? b->name : "liberty city"; }

Ground::Ground(const std::vector<Standing>& city, Vec3 eye) : middle(eye) {
    const int n = side; const float span = float(n) * cell; x0 = eye.x - span / 2; y0 = eye.y - span / 2; struct Job { const Mesh* mesh; Matrix at; }; std::vector<Job> jobs;
    for (auto& s : city) { if (!s.thing || s.thing->hours != 0xFFFFFF && !(s.thing->hours & 0x1000)) continue; Vec3 mid = (s.thing->box.low + s.thing->box.high) * 0.5f; float r = length(s.thing->box.high - s.thing->box.low) / 2;
        for (auto& m : s.at) { Vec3 q = m.point(mid); if (q.x + r > x0 && q.y + r > y0 && q.x - r < x0 + span && q.y - r < y0 + span) for (auto& g : s.thing->meshes) if (g.material.bucket != 1 && g.material.bucket != 2 && g.material.shader.find("tree") == std::string::npos) jobs.push_back({&g, m}); } }
    std::vector<std::vector<std::array<Vec3, 3>>> parts(jobs.size());
    together(jobs.size(), [&](size_t j) { auto& g = *jobs[j].mesh; std::vector<Vec3> p; for (auto& v : g.vertices) p.push_back(jobs[j].at.point(v.at)); for (size_t t = 0; t + 2 < g.indices.size(); t += 3) { if (g.indices[t] >= p.size() || g.indices[t + 1] >= p.size() || g.indices[t + 2] >= p.size()) continue; auto &u = p[g.indices[t]], &v = p[g.indices[t + 1]], &w = p[g.indices[t + 2]]; if (std::max({u.x, v.x, w.x}) > x0 && std::max({u.y, v.y, w.y}) > y0 && std::min({u.x, v.x, w.x}) < x0 + span && std::min({u.y, v.y, w.y}) < y0 + span) parts[j].push_back({u, v, w}); } });
    size_t all = 0; for (auto& p : parts) all += p.size(); a.reserve(all); b.reserve(all); c.reserve(all); for (auto& p : parts) for (auto& q : p) { a.push_back(q[0]); b.push_back(q[1]); c.push_back(q[2]); }
    auto each = [&](size_t i, auto f) { auto k = [&](float v, float o) { return std::clamp(int(std::floor((v - o) / cell)), 0, n - 1); }; for (int y = k(std::min({a[i].y, b[i].y, c[i].y}), y0), y1 = k(std::max({a[i].y, b[i].y, c[i].y}), y0); y <= y1; y++) for (int x = k(std::min({a[i].x, b[i].x, c[i].x}), x0), x1 = k(std::max({a[i].x, b[i].x, c[i].x}), x0); x <= x1; x++) f(size_t(y * n + x)); };
    start.assign(size_t(n * n + 1), 0); for (size_t i = 0; i < all; i++) each(i, [&](size_t k) { start[k + 1]++; }); for (size_t i = 0; i < size_t(n * n); i++) start[i + 1] += start[i]; auto fill = start; list.resize(start.back()); for (size_t i = 0; i < all; i++) each(i, [&](size_t k) { list[fill[k]++] = uint32_t(i); });
}
std::optional<Ground::Hit> Ground::hit(Vec3 from, Vec3 dir, float most) const {
    const int n = side; float best = most; std::optional<Vec3> normal; int x = int(std::floor((from.x - x0) / cell)), y = int(std::floor((from.y - y0) / cell)), sx = dir.x > 0 ? 1 : -1, sy = dir.y > 0 ? 1 : -1;
    auto edge = [](int i, int step, float o, float p, float d) { return std::abs(d) < 1e-7f ? INFINITY : (o + float(i + (step > 0)) * cell - p) / d; }; float tx = edge(x, sx, x0, from.x, dir.x), ty = edge(y, sy, y0, from.y, dir.y), dx = std::abs(dir.x) < 1e-7f ? INFINITY : cell / std::abs(dir.x), dy = std::abs(dir.y) < 1e-7f ? INFINITY : cell / std::abs(dir.y), t = 0;
    while (x >= 0 && y >= 0 && x < n && y < n && t < best) {
        size_t s = size_t(y * n + x); for (uint32_t k = start[s]; k < start[s + 1]; k++) { size_t i = list[k]; Vec3 e1 = b[i] - a[i], e2 = c[i] - a[i], h = cross(dir, e2); float d = dot(e1, h); if (std::abs(d) < 1e-9f) continue; Vec3 o = from - a[i]; float u = dot(o, h) / d; if (u < 0 || u > 1) continue; Vec3 q = cross(o, e1); float w = dot(dir, q) / d; if (w < 0 || u + w > 1) continue; float z = dot(e2, q) / d; if (z > 0.001f && z < best) { best = z; normal = cross(e1, e2); } }
        if (tx < ty) { t = tx; tx += dx; x += sx; } else { t = ty; ty += dy; y += sy; } }
    if (!normal) return {}; Vec3 u = *normal * (1 / std::max(1e-12f, length(*normal))); return Hit{best, dot(u, dir) > 0 ? u * -1.f : u};
}
std::optional<float> Ground::below(Vec3 p, float most) const { auto h = hit(p, {0, 0, -1}, most); if (!h) return {}; return p.z - h->away; }
} // namespace iv
