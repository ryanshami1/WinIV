#include "story.h"
#include "angles.h"
#include "mods.h"
#include <random>

namespace iv {
std::string newId() { static std::mt19937_64 d{(uint64_t(std::random_device{}()) << 32) ^ std::random_device{}()}; static std::mutex m; std::lock_guard g(m); uint64_t a = d(), b = d(); a = (a & ~0xF000ull) | 0x4000; b = (b & ~(3ull << 62)) | (2ull << 62); char s[40]; snprintf(s, sizeof s, "%08X-%04X-%04X-%04X-%012llX", unsigned(a >> 32), unsigned(a >> 16 & 0xFFFF), unsigned(a & 0xFFFF), unsigned(b >> 48), static_cast<unsigned long long>(b & 0xFFFFFFFFFFFFull)); return s; }
/// An id becomes a file's name, so only a real one will do.
static bool isId(const std::string& s) { if (s.size() != 36) return false; for (size_t i = 0; i < 36; i++) if (i == 8 || i == 13 || i == 18 || i == 23 ? s[i] != '-' : !std::isxdigit(static_cast<unsigned char>(s[i]))) return false; return true; }
static Json triple(Vec3 v) { return Json::many({v.x, v.y, v.z}); } static std::optional<Vec3> triple(const Json& j) { if (j.list.size() != 3) return {}; return Vec3{j.list[0].real(), j.list[1].real(), j.list[2].real()}; }
static Json bones(const std::map<std::string, Quat>& l) { auto o = Json::object(); for (auto& [n, q] : l) o.put(n, Json::many({q.x, q.y, q.z, q.w})); return o; } static std::map<std::string, Quat> bones(const Json& j) { std::map<std::string, Quat> o; for (auto& [n, q] : j.map) if (q.list.size() == 4) o[n] = unit(Quat{q.list[0].real(), q.list[1].real(), q.list[2].real(), q.list[3].real(1)}); return o; }
static bool alike(const std::map<std::string, Quat>& a, const std::map<std::string, Quat>& b) { return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](auto& x, auto& y) { return x.first == y.first && x.second.x == y.second.x && x.second.y == y.second.y && x.second.z == y.second.z && x.second.w == y.second.w; }); }
static bool alike(Vec3 a, Vec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

// Things ------------------------------------------------------------------------------
bool Added::operator==(const Added& o) const { return id == o.id && kind == o.kind && model == o.model && episode == o.episode && alike(at, o.at) && turn == o.turn && paint == o.paint && style == o.style && act == o.act && drive == o.drive && route.size() == o.route.size() && std::equal(route.begin(), route.end(), o.route.begin(), [](Vec3 a, Vec3 b) { return alike(a, b); }) && alike(limbs, o.limbs); }
static const char* kindNames[] = {"car", "person", "object", "effect"};
Json Added::json() const { auto o = Json::object(); auto p = Json::many(); for (int k : paint) p.list.push_back(k); o.put("id", id).put("kind", kindNames[int(kind)]).put("model", model).put("episode", episode).put("x", at.x).put("y", at.y).put("z", at.z).put("turn", turn).put("paint", p).put("look", style).put("act", act); if (!drive.empty()) o.put("drive", drive); if (!route.empty()) { auto r = Json::many(); for (auto v : route) r.list.push_back(triple(v)); o.put("route", r); } if (!limbs.empty()) o.put("limbs", bones(limbs)); return o; }
std::optional<Added> Added::read(const Json& j) {
    Added a; a.id = j["id"].text(); a.model = j["model"].text(); a.episode = j["episode"].text(); auto k = std::find(std::begin(kindNames), std::end(kindNames), j["kind"].text()); if (!isId(a.id) || a.model.empty() || k == std::end(kindNames)) return {}; a.kind = Kind(k - std::begin(kindNames)); a.at = {j["x"].real(), j["y"].real(), j["z"].real()}; a.turn = j["turn"].real(); for (auto& p : j["paint"].list) a.paint.push_back(p.whole()); a.style = std::max(0, j["look"].whole()); a.act = j["act"].text("stand"); a.drive = j["drive"].text(); for (auto& r : j["route"].list) if (auto v = triple(r)) a.route.push_back(*v); a.limbs = bones(j["limbs"]); return a;
}

// Files -------------------------------------------------------------------------------
std::string Story::write() const {
    auto o = Json::object(); auto t = Json::many(), k = Json::many(), s = Json::many(), l = Json::many(), c = Json::many(); for (auto& a : things) t.list.push_back(a.json());
    for (auto& [who, all] : keys) { auto m = Json::many(); for (auto& x : all) { auto q = Json::object(); q.put("id", x.id).put("time", x.time).put("at", triple(x.at)).put("turn", x.turn).put("act", x.act); if (!x.limbs.empty()) q.put("limbs", bones(x.limbs)); m.list.push_back(q); } k.list.push_back(who); k.list.push_back(m); }
    for (auto& x : shots) s.list.push_back(Json::object().put("id", x.id).put("time", x.time).put("eye", triple(x.eye)).put("yaw", x.yaw).put("pitch", x.pitch).put("fov", x.fov).put("glide", x.glide)); for (auto& x : lines) l.list.push_back(Json::object().put("id", x.id).put("time", x.time).put("length", x.length).put("text", x.text));
    for (auto& x : cues) { auto q = Json::object(); q.put("id", x.id).put("time", x.time).put("length", x.length).put("sound", x.sound).put("title", x.title).put("volume", x.volume); if (!x.who.empty()) q.put("who", x.who); c.list.push_back(q); }
    return o.put("id", id).put("title", title).put("length", length).put("hour", hour).put("weather", weather).put("episode", episode).put("eye", eye ? triple(*eye) : Json::many()).put("yaw", yaw).put("pitch", pitch).put("things", t).put("keys", k).put("shots", s).put("lines", l).put("cues", c).write();
}
std::optional<Story> Story::read(const std::string& text) {
    auto r = Json::read(text); if (!r || r->is != Json::Is::map) return {}; auto& j = *r; Story o; o.id = j["id"].text(); o.length = j["length"].number(); if (!isId(o.id) || o.length <= 0 || o.length > 3600) return {}; o.title = j["title"].text(o.title); o.hour = std::clamp(j["hour"].real(12), 0.f, 23.98f); o.weather = std::clamp(j["weather"].whole(), 0, 7); o.episode = j["episode"].text(); if (o.episode != "TLAD/" && o.episode != "TBoGT/") o.episode.clear(); o.eye = triple(j["eye"]); o.yaw = j["yaw"].real(); o.pitch = j["pitch"].real();
    auto when = [&](const Json& x) { return std::clamp(x["time"].number(), 0., o.length); }; auto name = [](const Json& x) { auto s = x["id"].text(); return isId(s) ? s : newId(); }; for (auto& x : j["things"].list) if (auto a = Added::read(x)) o.things.push_back(*a);
    auto& k = j["keys"].list; for (size_t i = 0; i + 1 < k.size(); i += 2) { std::vector<Key> l; for (auto& x : k[i + 1].list) if (auto at = triple(x["at"])) l.push_back({name(x), when(x), *at, x["turn"].real(), x["act"].text("stand"), bones(x["limbs"])}); std::stable_sort(l.begin(), l.end(), [](auto& a, auto& b) { return a.time < b.time; }); if (!l.empty() && isId(k[i].text())) o.keys[k[i].text()] = l; }
    for (auto& x : j["shots"].list) if (auto at = triple(x["eye"])) o.shots.push_back({name(x), when(x), *at, x["yaw"].real(), x["pitch"].real(), std::clamp(x["fov"].real(45), 5.f, 120.f), x["glide"].yes()}); for (auto& x : j["lines"].list) o.lines.push_back({name(x), when(x), std::max(0.1, x["length"].number(3)), x["text"].text()}); for (auto& x : j["cues"].list) if (x["length"].number() > 0) o.cues.push_back({name(x), when(x), x["length"].number(), x["sound"].text(), x["title"].text(), std::clamp(x["volume"].real(1), 0.f, 8.f), x["who"].text()});
    auto sort = [](auto& l) { std::stable_sort(l.begin(), l.end(), [](auto& a, auto& b) { return a.time < b.time; }); }; sort(o.shots); sort(o.lines); sort(o.cues); return o;
}
std::vector<Story> Story::saved(const fs::path& folder) { std::vector<Story> o; std::error_code e; for (fs::directory_iterator i(folder, e), end; !e && i != end; i.increment(e)) if (lower(text(i->path().extension())) == ".json") try { auto d = readAll(i->path()); if (auto s = read(std::string(d.begin(), d.end()))) o.push_back(std::move(*s)); } catch (const std::exception&) {} std::sort(o.begin(), o.end(), [](auto& a, auto& b) { return std::pair(lower(a.title), a.id) < std::pair(lower(b.title), b.id); }); return o; }
void Story::save(const fs::path& folder) const { fs::create_directories(folder); auto s = write(); auto to = file(folder), next = fs::path(to) += ".new"; writeAll(next, Data(s.begin(), s.end())); fs::rename(next, to); }

// Changing ----------------------------------------------------------------------------
template <class T> static T* near_(std::vector<T>& l, double t) { for (auto& x : l) if (std::abs(x.time - t) < Story::close) return &x; return nullptr; } template <class T> static void order(std::vector<T>& l) { std::stable_sort(l.begin(), l.end(), [](auto& a, auto& b) { return a.time < b.time; }); }
void Story::put(Key k, const std::string& thing) { auto& l = keys[thing]; if (auto q = near_(l, k.time)) { k.id = q->id; k.time = q->time; *q = k; } else { if (k.id.empty()) k.id = newId(); l.push_back(k); order(l); } length = std::max(length, k.time); }
void Story::put(Shot s) { if (auto q = near_(shots, s.time)) { s.id = q->id; s.time = q->time; s.glide = q->glide; *q = s; } else { if (s.id.empty()) s.id = newId(); shots.push_back(s); order(shots); } }
void Story::remove(const std::string& i) { auto go = [&](auto& l) { l.erase(std::remove_if(l.begin(), l.end(), [&](auto& x) { return x.id == i; }), l.end()); }; for (auto k = keys.begin(); k != keys.end();) { go(k->second); k = k->second.empty() ? keys.erase(k) : std::next(k); } go(shots); go(lines); go(cues); }
void Story::move(const std::string& i, double t) { t = std::clamp(t, 0., length); auto go = [&](auto& l) { for (auto& x : l) if (x.id == i) { x.time = t; order(l); return; } }; for (auto& [w, l] : keys) go(l); go(shots); go(lines); go(cues); }
double Story::last() const { double o = 1; auto go = [&](auto& l) { for (auto& x : l) o = std::max(o, x.time); }; for (auto& [w, l] : keys) go(l); go(shots); go(lines); go(cues); return o; }

// Playing -----------------------------------------------------------------------------
static std::string still(const std::string& a) { return a == "walk" || a == "run" ? "stand" : a; }
static Vec3 curve(double t, const std::vector<double>& times, const std::vector<Vec3>& v, size_t i) {
    float h = float(times[i + 1] - times[i]); if (h <= 0.001f) return v[i + 1]; float u = float(t - times[i]) / h, u2 = u * u, u3 = u2 * u; auto slope = [&](size_t j) { if (!j || j + 1 >= v.size() || apart(v[j], v[j - 1]) <= 0.02f || apart(v[j], v[j + 1]) <= 0.02f) return Vec3{}; return (v[j + 1] - v[j - 1]) * (1 / std::max(0.01f, float(times[j + 1] - times[j - 1]))); };
    return v[i] * (2 * u3 - 3 * u2 + 1) + slope(i) * (h * (u3 - 2 * u2 + u)) + v[i + 1] * (3 * u2 - 2 * u3) + slope(i + 1) * (h * (u3 - u2));
}
Story::State Story::state(const Added& t, double time) const {
    auto whole = [](const std::map<std::string, Quat>& l) { std::map<std::string, std::pair<Quat, float>> o; for (auto& [n, q] : l) o[n] = {q, 1.f}; return o; }; auto found = keys.find(t.id); State o; if (found == keys.end() || found->second.empty()) { o.at = t.at; o.turn = t.turn; o.now.legs = still(t.act); o.limbs = whole(t.limbs); return o; }
    auto& k = found->second; int n = int(k.size()); auto& first = k.front(); if (time <= first.time) { o.at = first.at; o.turn = first.turn; o.now.legs = still(first.act); o.now.since = first.time; o.limbs = whole(first.limbs); return o; }
    auto yaw = [&](int i) -> std::optional<float> { if (i < 0 || i + 1 >= n) return {}; Vec3 d = k[size_t(i) + 1].at - k[size_t(i)].at; float l = level(d), h = float(k[size_t(i) + 1].time - k[size_t(i)].time); if (l > 0.3f && l / std::max(h, 0.01f) > 0.2f) return yawOf(d); return {}; };
    auto stance = [&](int i, double at) { int from = i; while (from > 0 && k[size_t(from) - 1].act == k[size_t(i)].act && !yaw(from - 1)) from--; Stance s; s.since = k[size_t(from)].time; auto& a = k[size_t(i)].act; if (!yaw(i)) { s.legs = still(a); return s; }
        float gone = 0; for (int j = i - 1; yaw(j); j--) gone += apart(k[size_t(j)].at, k[size_t(j) + 1].at); float d = apart(k[size_t(i)].at, k[size_t(i) + 1].at); double h = k[size_t(i) + 1].time - k[size_t(i)].time; gone += d * float(std::clamp((at - k[size_t(i)].time) / h, 0., 1.)); s.legs = a == "run" || d / h > 2.6 ? "run" : "walk"; if (a != "stand" && a != "walk" && a != "run") s.upper = a; s.gone = gone; s.moving = true; return s; };
    int i = 0; while (i + 1 < n && k[size_t(i) + 1].time <= time) i++; auto &a = k[size_t(i)], &b = i + 1 < n ? k[size_t(i) + 1] : k.back(); double h = b.time - a.time; float u = h > 0.001 ? float((time - a.time) / h) : 1, s = float(time - a.time), left = float(b.time - time), e = ease(u);
    o.at = a.at; o.turn = a.turn; o.now = stance(i, time); if (i > 0 && s < 0.28f) { o.before = stance(i - 1, a.time); o.fade = 1 - ease(s / 0.28f); }
    // Limbs set by hand glide from one key to the next, and back to the animation where only one key sets them.
    std::set<std::string> names; for (auto& [m, q] : a.limbs) names.insert(m); for (auto& [m, q] : b.limbs) names.insert(m); for (auto& m : names) { auto x = a.limbs.find(m), y = b.limbs.find(m); if (x != a.limbs.end() && y != b.limbs.end()) o.limbs[m] = {mix(x->second, y->second, e), 1.f}; else if (x != a.limbs.end()) o.limbs[m] = {x->second, 1 - e}; else o.limbs[m] = {y->second, e}; } if (i + 1 >= n) return o;
    std::vector<double> times; std::vector<Vec3> v; for (auto& x : k) { times.push_back(x.time); v.push_back(x.at); } auto way = yaw(i);
    if (t.kind == Added::Kind::person) { o.at = a.at + (b.at - a.at) * u; if (way) { o.turn = bend(yaw(i - 1).value_or(a.turn), *way, ease(s / 0.35f)); if (!yaw(i + 1) && left < 0.35f) o.turn = bend(b.turn, o.turn, ease(left / 0.35f)); o.moving = true; } else o.turn = bend(a.turn, b.turn, e); return o; }
    o.at = curve(time, times, v, size_t(i)); if (t.kind != Added::Kind::car) { o.turn = bend(a.turn, b.turn, u); o.moving = !alike(a.at, b.at); return o; } if (!way) { o.turn = bend(a.turn, b.turn, e); return o; }
    o.moving = true; double x = std::max(a.time, std::min(b.time - 0.12, time - 0.06)); Vec3 d = curve(x + 0.12, times, v, size_t(i)) - curve(x, times, v, size_t(i)); float y = iv::length(d) > 1e-5f ? yawOf(d) : *way;
    // A car told to go somewhere behind it backs up instead of spinning round.
    if (std::cos(*way - a.turn) < -0.5f && std::cos(b.turn - a.turn) > 0) y += pi; if (!yaw(i - 1)) y = bend(a.turn, y, ease(s / std::min(1.4f, float(h) / 2))); if (!yaw(i + 1)) y = bend(b.turn, y, ease(left / std::min(1.f, float(h) / 2))); o.turn = y;
    float gone = 0; const int parts = 16; for (int j = 0; j < parts; j++) gone += apart(curve(a.time + double(u) * h * j / parts, times, v, size_t(i)), curve(a.time + double(u) * h * (j + 1) / parts, times, v, size_t(i))); o.now.gone = gone; return o;
}
std::optional<Story::Look> Story::view(double t) const {
    if (shots.empty()) return {}; size_t i = 0; while (i + 1 < shots.size() && shots[i + 1].time <= t) i++; auto& a = shots[i]; if (i + 1 >= shots.size() || !shots[i + 1].glide || t <= a.time) return Look{a.eye, a.yaw, a.pitch, a.fov}; auto& b = shots[i + 1]; float line = float((t - a.time) / std::max(0.001, b.time - a.time)), u = ease(line);
    // A run of glides is one smooth move.
    size_t lo = i, hi = i + 1; while (lo > 0 && shots[lo].glide) lo--; while (hi + 1 < shots.size() && shots[hi + 1].glide) hi++; std::vector<double> times; std::vector<Vec3> v; for (size_t j = lo; j <= hi; j++) { times.push_back(shots[j].time); v.push_back(shots[j].eye); } float w = v.size() == 2 ? u : line; Vec3 at = v.size() == 2 ? a.eye + (b.eye - a.eye) * u : curve(t, times, v, i - lo); return Look{at, bend(a.yaw, b.yaw, w), a.pitch + (b.pitch - a.pitch) * w, a.fov + (b.fov - a.fov) * w};
}
std::string Story::line(double t) const { std::string o; for (auto& l : lines) if (l.time <= t && t < l.time + l.length) o = l.text; return o; }
} // namespace iv
