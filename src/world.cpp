#include "world.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <sstream>
#include <unordered_set>

namespace iv {
static bool ends(const std::string& s, const char* e) { size_t n = std::strlen(e); return s.size() >= n && !s.compare(s.size() - n, n, e); }
static bool begins(const std::string& s, const std::string& e) { return !s.compare(0, e.size(), e); }
static std::string trim(const std::string& s) { size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n"); return a == std::string::npos ? "" : s.substr(a, b - a + 1); }
static std::optional<float> number(const std::string& s) { if (s.empty()) return {}; char* e; float f = std::strtof(s.c_str(), &e); if (*e) return {}; return f; }
static Quat turned(float x, float y, float z, float w) { Quat q{x, y, z, w}; return dot(q, q) < 1e-4f ? Quat{} : unit(q); }
static bool starts(uint32_t v, const Blob& b) { return b.size() >= 0x44 && b.u32(0) == v; }

World::World(const Library& lib, const std::string& episode) {
    std::vector<std::string> eps{""}; if (!episode.empty()) eps.push_back(episode); std::vector<const Archive*> imgs; std::vector<const iv::Item*> ides, wpls; auto own = [&](const std::string& n) { for (auto& i : lib.items) if (lib.is(i, n)) ides.push_back(&i); }; own("common/data/gtxd.ide"); own("common/data/default.ide");
    for (auto& a : lib.archives) if (lower(a.id) == "pc/data/cdimages/gtxd.img") imgs.push_back(&a);
    // An episode adds its own map files on top of the base game's.
    for (auto& e : eps) { auto base = lower(e + "pc/data/maps/"); for (auto& a : lib.archives) if (begins(lower(a.id), base) && ends(lower(a.id), ".img")) imgs.push_back(&a); for (auto& i : lib.items) if (!i.entry && begins(lower(i.name), base)) { if (ends(i.file, ".ide")) ides.push_back(&i); else if (ends(i.file, ".wpl")) wpls.push_back(&i); } }
    for (auto a : imgs) for (size_t i = a->first; i < a->first + a->count; i++) files[lower(lib.items[i].name)] = &lib.items[i];
    for (auto& e : eps) { auto base = lower(e + "pc/data/maps/"); for (auto& o : lib.over) if (begins(o.archive, base) && ends(o.archive, ".img")) files[lower(lib.items[o.item].file)] = &lib.items[o.item]; for (auto& i : lib.items) if (!i.entry && begins(lower(i.name), "update/" + base)) { if (ends(i.file, ".ide")) ides.push_back(&i); else if (ends(i.file, ".wpl") && lower(i.name).find(".img/") == std::string::npos) wpls.push_back(&i); } }
    // An episode's version of a map file replaces the base game's: their object numbers don't match.
    std::map<std::string, size_t> latest; for (size_t i = 0; i < wpls.size(); i++) latest[wpls[i]->file] = i; std::vector<std::string> streams; for (auto& [n, i] : files) if (ends(n, ".wpl")) streams.push_back(n); std::sort(streams.begin(), streams.end());
    for (auto i : ides) { auto d = i->load(); ide(std::string(d.begin(), d.end())); }
    for (size_t k = 0; k < wpls.size(); k++) {
        if (latest[wpls[k]->file] != k) continue; auto head = wpls[k]->file.substr(0, wpls[k]->file.size() - 4) + "_str"; std::vector<Blob> blobs; std::vector<const iv::Item*> from{wpls[k]}; blobs.emplace_back(wpls[k]->load()); for (auto& n : streams) if (begins(n, head)) { blobs.emplace_back(files[n]->load()); from.push_back(files[n]); }
        // Stand-ins are always in the static file, which comes first. The streamed ones refer to them by number.
        size_t first = placed.size(), stand = starts(3, blobs[0]) ? blobs[0].u32(4) : 0; std::vector<std::pair<size_t, size_t>> links;
        for (size_t bi = 0; bi < blobs.size(); bi++) if (auto& b = blobs[bi]; starts(3, b)) { auto l = placements(b); sheets.push_back({from[bi], placed.size(), l.size()}); for (size_t i = 0; i < l.size(); i++) { auto up = int32_t(b.u32(0x44 + i * 48 + 36)); if (up >= 0 && size_t(up) < stand && first + size_t(up) != placed.size()) links.push_back({placed.size(), first + size_t(up)}); placed.push_back(l[i]); }
            // Parking spaces come after the placements.
            size_t after = 0x44 + size_t(b.u32(4)) * 48; if (!b.u32(8) && !b.u32(12) && b.u32(16) < 4096) for (size_t i = 0; i < b.u32(16); i++) { size_t o = after + 56 * i; if (o + 56 > b.size()) break; Vec3 d{b.f32(o + 12), b.f32(o + 16), 0}; float n = length(d); if (n > 0.1f) parking.push_back({{b.f32(o), b.f32(o + 4), b.f32(o + 8)}, d * (1 / n), b.u32(o + 24)}); } }
        details.resize(placed.size()); standIn.resize(placed.size()); lod.resize(placed.size()); for (auto& [child, up] : links) if (up < placed.size()) { details[up].push_back(int(child)); standIn[child] = true; lod[up] = true; this->up[int(child)] = int(up); }
    }
    // The cargo ship at sea in the opening scenes. Scripts add it to the map, so it only appears when the camera is aboard.
    if (auto f = file("shipintro.wpl")) if (Blob b(f->load()); starts(3, b)) ship = placements(b);
}
std::vector<Placement> World::placements(const Blob& b) const {
    std::vector<Placement> o; size_t n = std::min<size_t>(b.u32(4), (b.size() - 0x44) / 48); for (size_t i = 0; i < n; i++) { size_t k = 0x44 + i * 48; uint32_t id = b.u32(k + 28); Quat q = turned(b.f32(k + 12), b.f32(k + 16), b.f32(k + 20), b.f32(k + 24));
        // Outdoor objects store their rotation the other way round from whole interiors and the things inside them.
        o.push_back({id, {b.f32(k), b.f32(k + 4), b.f32(k + 8)}, rooms.count(id) ? q : back(q), b.f32(k + 44)}); } return o;
}
void World::ide(const std::string& text) {
    std::istringstream in(text); std::string sec; std::optional<uint32_t> room; std::vector<Placement> list; bool reading = false;
    for (std::string l; std::getline(in, l);) {
        auto s = trim(l); if (s.empty() || s[0] == '#') continue; std::vector<std::string> w; { std::istringstream q(s); for (std::string x; std::getline(q, x, ',');) w.push_back(trim(x)); if (s.back() == ',') w.push_back(""); }
        if (w.size() < 2) { if (s == "mloroomstart" || s == "mloportalstart") reading = false; else if (s == "mloend") { if (room) rooms[*room] = list; room.reset(); list.clear(); reading = false; } else if (s == "end") sec.clear(); else if (!room) sec = s; continue; }
        bool timed = sec == "tobj" || sec == "tanm", moves = sec == "anim" || sec == "tanm";
        if (sec == "objs" || timed || moves) {
            MapObject o; o.name = lower(w[0]); o.txd = lower(w[1]); std::string d; if (sec == "objs") d = lower(w.back()); else for (auto& x : w) if (auto q = lower(x); x != w[0] && x != w[1] && files.count(q + ".wdd")) { d = q; break; } if (d != "null" && d != "0" && !number(d)) o.dictionary = d; o.farthest = number(w[std::min(w.size() - 1, size_t(moves ? 3 : 2))]).value_or(100); if (timed) if (auto h = number(w.back())) o.hours = uint32_t(std::strtoul(w.back().c_str(), nullptr, 10)) & 0xFFFFFF; objects[joaat(o.name)] = o;
        } else if (sec == "txdp") parents[lower(w[0])] = lower(w[1]);
        else if (sec == "mlo") { if (!room) { room = joaat(w[0]); reading = true; } else if (reading && w.size() >= 8 && !number(w[0])) { auto n = lower(w[0]); if (n.find("_lod") != std::string::npos || begins(n, "lod")) continue; float f[7]; for (size_t k = 0; k < 7; k++) f[k] = number(w[k + 1]).value_or(0); list.push_back({joaat(n), {f[0], f[1], f[2]}, turned(f[3], f[4], f[5], f[6]), -1}); } }
    }
}
std::vector<World::Item> World::around(const std::vector<Vec3>& eyes, float radius, float farthest, const Gone& gone, const Changes* c) const {
    std::vector<Item> out; std::unordered_set<std::string> seen;
    auto kind = [&](uint32_t h) -> const MapObject* { auto o = objects.find(h); if (o != objects.end()) return &o->second; if (c) if (auto q = c->own.find(h); q != c->own.end()) return &q->second; return nullptr; }; static const Placement none{0, {1e9f, 1e9f, 1e9f}, {}, 0};
    /// A placement as it is now.
    auto now = [&](size_t n) -> const Placement& { if (c && !c->now.empty()) if (auto i = c->now.find(int(n)); i != c->now.end()) return i->second ? *i->second : none; return placed[n]; };
    auto add = [&](uint32_t h, const Matrix& m, bool indoors, int source) { auto o = kind(h); if (!o) return; Vec3 c = spot(m); for (auto& [p, g] : gone) if (g == h && length(p - c) < 2) return;
        // Episode maps repeat some base placements; keep one of each.
        char k[80]; snprintf(k, sizeof k, "%x %ld %ld %ld", h, std::lround(c.x * 10), std::lround(c.y * 10), std::lround(c.z * 10)); if (seen.insert(k).second) out.push_back({o, m, indoors, source}); };
    auto nearest = [&](Vec3 p) { float d = 1e30f; for (auto& e : eyes) d = std::min(d, length(p - e)); return d; }; auto matrix = [](const Placement& p) { return place(p.at, p.turn); }; auto reach = [](const Placement& p, const MapObject& o) { return std::max(o.farthest, p.farthest) + 20; };
    // Whether a placement, or anything it stands in for, is close enough to be shown instead of its own stand-in.
    std::function<bool(int, int)> close = [&](int n, int depth) { auto& i = now(size_t(n)); auto& kids = details[size_t(n)]; float d = nearest(i.at); if (rooms.count(i.object)) return d < 90; auto o = kind(i.object); if (!o) return false; if (d < (kids.empty() ? radius : std::min(farthest, reach(i, *o)))) return true; if (depth < 4) for (int k : kids) if (close(k, depth + 1)) return true; return false; };
    // Shows either a stand-in or everything it stands in for: never both, and never neither.
    std::function<void(int, int)> show = [&](int n, int depth) { auto& kids = details[size_t(n)]; if (depth < 4 && std::any_of(kids.begin(), kids.end(), [&](int k) { return close(k, depth + 1); })) { for (int k : kids) show(k, depth + 1); return; } auto& i = now(size_t(n)); if (!rooms.count(i.object)) add(i.object, matrix(i), false, n); };
    std::function<bool(int, int)> inSight = [&](int n, int depth) { if (nearest(now(size_t(n)).at) < farthest) return true; if (depth < 4) for (int k : details[size_t(n)]) if (inSight(k, depth + 1)) return true; return false; };
    auto alone = [&](const Placement& i, int n) { float d = nearest(i.at); auto o = d < farthest ? kind(i.object) : nullptr; if (o && (begins(o->name, "lod") ? d > radius : d < std::min(radius, reach(i, *o)))) add(i.object, matrix(i), false, n); };
    auto interior = [&](const Placement& i) { auto r = rooms.find(i.object); if (r == rooms.end()) return false; if (nearest(i.at) < 90) { auto m = matrix(i); for (auto& x : r->second) add(x.object, m * matrix(x), true, -1); } return true; };
    for (size_t n = 0; n < placed.size(); n++) { auto& i = now(n); if (interior(i) || standIn[n]) continue; if (!lod[n]) alone(i, int(n)); else if (inSight(int(n), 0)) show(int(n), 0); }
    if (c) for (size_t k = 0; k < c->extra.size(); k++) alone(c->extra[k], -2 - int(k));
    if (std::any_of(ship.begin(), ship.end(), [&](auto& p) { return nearest(p.at) < 25; })) for (auto& i : ship) if (!interior(i)) alone(i, -1); return out;
}

std::pair<size_t, size_t> World::listed(int n) const { auto i = std::upper_bound(sheets.begin(), sheets.end(), size_t(n), [](size_t a, const Sheet& s) { return a < s.first; }); if (n < 0 || i == sheets.begin()) throw Problem("That isn't in the city."); size_t s = size_t(i - sheets.begin()) - 1; while (s && !sheets[s].count) s--; return {s, size_t(n) - sheets[s].first}; }
static std::string placeName(const iv::Item& i) { return i.entry ? i.archive + "/" + i.name : i.name; }
std::string World::key(int n) const { auto [s, i] = listed(n); return placeName(*sheets[s].file) + "#" + std::to_string(i); }
int World::find(const std::string& k) const { auto h = k.rfind('#'); if (h == k.npos || h + 1 == k.size() || k.size() - h > 9 || k.find_first_not_of("0123456789", h + 1) != k.npos) return -1; auto n = lower(k.substr(0, h)); size_t i = std::stoul(k.substr(h + 1)); for (auto& s : sheets) if (i < s.count && lower(placeName(*s.file)) == n) return int(s.first + i); return -1; }
int World::above(int n) const { auto i = up.find(n); return i == up.end() || details[size_t(i->second)].size() != 1 ? -1 : i->second; }
int World::neighbour(Vec3 p) const { float best = 500; int o = -1; for (auto& s : sheets) if (s.file->entry) for (size_t n = s.first; n < s.first + s.count; n++) if (!lod[n]) if (float d = length(placed[n].at - p); d < best) { best = d; o = int(n); } return o; }
int World::example(uint32_t h) const { for (size_t n = 0; n < placed.size(); n++) if (placed[n].object == h) return int(n); return -1; }

// Things -----------------------------------------------------------------------------
static const char* const slots[] = {"head", "uppr", "lowr", "suse", "hand", "feet", "jack", "hair", "sus2", "teef", "face"};
Depot::Depot(const Library& l) : lib(l) {
    for (std::string e : {"", "TLAD/", "TBoGT/"}) for (std::string a : {"pc/anim/cutsprops.img", "pc/models/cdimages/componentpeds.img", "pc/models/cdimages/vehicles.img", "pc/models/cdimages/pedprops.img", e.empty() ? "pc/models/cdimages/weapons.img" : e == "TLAD/" ? "pc/models/cdimages/weapons_e1.img" : "pc/models/cdimages/weapons_e2.img"}) for (auto& x : lib.archives) if (lower(x.id) == lower(e + a)) for (size_t i = x.first; i < x.first + x.count; i++) files.emplace(e + lower(lib.items[i].name), &lib.items[i]);
    for (std::string e : {"", "TLAD/", "TBoGT/"}) for (std::string a : {"pc/anim/cutsprops.img", "pc/models/cdimages/componentpeds.img", "pc/models/cdimages/vehicles.img", "pc/models/cdimages/pedprops.img", e.empty() ? "pc/models/cdimages/weapons.img" : e == "TLAD/" ? "pc/models/cdimages/weapons_e1.img" : "pc/models/cdimages/weapons_e2.img"}) for (auto& o : lib.over) if (o.archive == lower(e + a)) files[e + lower(lib.items[o.item].file)] = &lib.items[o.item];
    sea = std::make_shared<const std::vector<Four>>(water(loose("common/data/water.dat")));
    // Each game has its own player. Mods that come as an "update" folder go over the game's own files.
    for (std::string e : {"", "TLAD/", "TBoGT/"}) { auto from = lower(e + "pc/models/cdimages/playerped.rpf"); for (auto& i : lib.items) if (lower(i.archive) == from) wardrobe[e][lower(i.file)] = &i; for (auto& o : lib.over) if (o.archive == from) wardrobe[e][lower(lib.items[o.item].file)] = &lib.items[o.item]; }
    for (auto& i : lib.items) { if (lib.is(i, "common/data/carcols.dat")) { auto d = i.load(); std::istringstream in(std::string(d.begin(), d.end())); bool on = false; for (std::string s; std::getline(in, s);) { s = trim(s.substr(0, s.find('#'))); if (s == "col") { on = true; continue; } if (s == "end") { if (on) break; } if (!on) continue; for (auto& c : s) if (c == ',') c = ' '; std::istringstream q(s); Vec3 c; if (q >> c.x >> c.y >> c.z) colors.push_back(c * (1 / 255.f)); } } }
}
std::string Depot::loose(const std::string& n) const { for (auto& i : lib.items) if (lib.is(i, n)) { auto d = i.load(); return std::string(d.begin(), d.end()); } return ""; }
std::shared_ptr<const TimeCycle> Depot::cycle(const std::string& e) const { auto t = TimeCycle::read(loose(e + "pc/data/timecyc.dat")); return t || e.empty() ? t : cycle(""); }
const Item* Depot::find(const std::string& f, const std::string& e) const { auto i = files.find(e + f); if (i == files.end() && !e.empty()) i = files.find(f); return i == files.end() ? nullptr : i->second; }
void Depot::own(const std::string& n, const fs::path& f) { std::lock_guard g(lock); auto& i = mine[n]; if (i) return; i = std::make_unique<Item>(); i->name = i->file = n + ".wdr"; i->loose = f; }
const World& Depot::world(const std::string& e) { std::lock_guard g(lock); auto& w = worlds[e]; if (!w) w = std::make_unique<World>(lib, e); return *w; }
std::shared_ptr<const Thing> Depot::kept(const std::string& key, const std::function<void(Thing&)>& make) { { std::lock_guard g(lock); if (auto i = things.find(key); i != things.end()) return i->second; } auto t = std::make_shared<Thing>(); try { make(*t); } catch (const Problem&) {} std::lock_guard g(lock); return things.emplace(key, t).first->second; }
const Effects& Depot::effects() { std::call_once(fxOnce, [&] { fx = std::make_unique<Effects>(lib); }); return *fx; }
void Depot::tidy() { std::lock_guard g(lock); for (auto i = things.begin(); i != things.end();) i = i->second.use_count() == 1 ? things.erase(i) : std::next(i); for (auto i = shelves.begin(); i != shelves.end();) { bool used = i->second.use_count() > 1; if (!used) for (auto& [h, t] : *i->second) if (t.use_count() > 2) { used = true; break; } i = used ? std::next(i) : shelves.erase(i); } }
Depot::Shelf Depot::shelved(Textures t) { Shelf o; for (auto& [h, x] : t) { auto n = joaat(x.name); o[n] = std::make_shared<Texture>(std::move(x)); } return o; }
std::shared_ptr<const Depot::Shelf> Depot::shelf(const Item* i) { static const auto none = std::make_shared<const Shelf>(); if (!i) return none; { std::lock_guard g(lock); if (auto k = shelves.find(i); k != shelves.end()) return k->second; } auto r = Resource::open(i->load()); auto s = std::make_shared<const Shelf>(r ? shelved(textures(*r)) : Shelf{}); std::lock_guard g(lock); return shelves.emplace(i, s).first->second; }
void Depot::add(Thing& t, std::vector<Mesh> l, const Look& look, const std::vector<Vec3>& paint) const {
    for (auto& m : l) {
        if (m.vertices.empty() || m.indices.empty()) continue; auto d = m.material.textures.find(Material::diffuse); std::string n = d == m.material.textures.end() ? "" : d->second; if (d != m.material.textures.end() && n.empty() && m.material.shader.find("vehicle") == std::string::npos) continue; // helper shapes with no picture
        if (!m.skinned && m.bone > 0 && size_t(m.bone) < t.bones.bind.size()) for (auto& v : m.vertices) { auto& b = t.bones.bind[size_t(m.bone)]; v.at = b.point(v.at); v.normal = b.turn(v.normal); } for (auto& v : m.vertices) t.box.add(v.at);
        Vec3 c{1, 1, 1}; auto& s = m.material.shader; if (!paint.empty() && s.find("vehicle_paint") != std::string::npos) c = paint[paint.size() > 1 && (s.find("paint2") != std::string::npos || s.find("paint3") != std::string::npos) ? 1 : 0]; t.tints.push_back(c); t.pictures.push_back(n.empty() ? nullptr : look(n)); auto extra = [&](uint32_t h) -> std::shared_ptr<const Texture> { auto i = m.material.textures.find(h); return i == m.material.textures.end() || i->second.empty() ? nullptr : look(i->second); }; t.normals.push_back(extra(Material::bump)); t.shines.push_back(extra(Material::spec)); t.meshes.push_back(std::move(m));
    }
}
std::shared_ptr<const Thing> Depot::get(const std::string& name, const std::string& e, const std::vector<Wear>& wear, const std::vector<int>& paint, const std::vector<Prop>& worn, int level) {
    auto n = lower(name); std::string key = e + n; for (auto& w : wear) key += "|" + std::to_string(w.slot) + "," + std::to_string(w.drawable) + "," + std::to_string(w.texture); key += ";"; for (int p : paint) key += std::to_string(p) + ","; for (auto& p : worn) key += "|" + std::to_string(p.place) + ":" + std::to_string(p.index); if (level) key += "~" + std::to_string(level);
    return kept(key, [&](Thing& t) { t.name = n; if (n == "player") return player(t, e, wear); if (auto f = find(n + ".wdd", e)) return person(t, n, *f, e, wear, worn, level); if (auto f = find(n + ".wft", e)) return car(t, n, *f, e, paint, level);
        if (auto f = find(n + ".wdr", e)) if (auto r = Resource::open(f->load())) { t.bones = Skeleton::read(*r, 0); auto own = shelved(embedded(*r, 0)); auto ext = shelf(find(n + ".wtd", e)); add(t, meshes(*r, 0), [&](const std::string& x) { auto h = joaat(x); if (auto i = own.find(h); i != own.end()) return i->second; auto i = ext->find(h); return i == ext->end() ? nullptr : i->second; }); } });
}
/// Picks the texture letter chosen by the scene: head_diff_000_a_whi becomes head_diff_000_b_*.
static std::vector<std::string> cut(const std::string& s) { std::vector<std::string> o; std::istringstream q(s); for (std::string x; std::getline(q, x, '_');) o.push_back(x); return o; }
template <class M> static std::string variant(const std::string& name, int letter, const M& all) {
    auto p = cut(name); if (letter <= 0 || letter > 25 || p.size() != 5 || p[1] != "diff") return name; auto want = p[0] + "_diff_" + p[2] + "_" + char('a' + letter) + "_"; for (auto& w : {want + p[4], want}) for (auto& n : all) if (begins(n, w)) return n; return name;
}
void Depot::person(Thing& t, const std::string& n, const Item& f, const std::string& e, const std::vector<Wear>& wear, const std::vector<Prop>& worn, int level) {
    auto r = Resource::open(f.load()); if (!r) return; if (auto w = find(n + ".wft", e)) if (auto s = Resource::open(w->load())) if (auto d = s->ptr(0xB4)) t.bones = Skeleton::read(*s, *d); std::map<uint32_t, size_t> parts; for (auto& [h, d] : r->dictionary()) parts.emplace(h, d); auto tex = shelf(find(n + ".wtd", e)); std::vector<std::string> all; for (auto& [h, x] : *tex) all.push_back(x->name); std::sort(all.begin(), all.end());
    for (int i = 0; i < 11; i++) {
        const Wear* v = nullptr; for (auto& w : wear) if (w.slot == i) v = &w; auto part = [&](int k) -> std::optional<size_t> { for (auto x : {"u", "r", "m"}) { char b[24]; snprintf(b, sizeof b, "%s_%03d_%s", slots[i], k, x); if (auto q = parts.find(joaat(b)); q != parts.end()) return q->second; } return {}; };
        // A choice the model doesn't have must not leave someone without a head, chest or legs.
        auto d = part(v ? v->drawable : 0); if (!d && i < 3) d = part(0); if (!d) continue; auto own = shelved(embedded(*r, *d));
        add(t, meshes(*r, *d, {}, level), [&](const std::string& x) -> std::shared_ptr<const Texture> { auto q = variant(x, v ? v->texture : 0, all); if (auto k = own.find(joaat(q)); k != own.end()) return k->second; for (auto& z : {q, x}) if (auto k = tex->find(joaat(z)); k != tex->end()) return k->second;
            // A few files disagree on the last part of a name: head_diff_000_a_uni is stored as head_diff_000_a_whi.
            if (auto p = cut(x); p.size() == 5) for (auto& z : all) if (begins(z, p[0] + "_" + p[1] + "_" + p[2] + "_" + p[3] + "_")) return tex->at(joaat(z)); return nullptr; });
    }
    // Hats, glasses, earpieces and cigarettes: rigid pieces that follow the head. Watches are made to lie at the far end of the forearm. Someone who comes in several outfits, cs_mallorie_d and _j, has one set of things to wear for all of them.
    if (worn.empty()) return; static const char* const places[] = {"head", "eyes", "ears", "mouth", "lhand", "rhand", "lwrist", "rwrist"}; static const char* const holds[] = {"head", "head", "head", "head", "l_hand", "r_hand", "l_forearm", "r_forearm"}; auto p = cut(n); std::string base = n; const Item* w = find(n + "_p.wdd", e); if (!w && p.size() > 2 && p.back().size() == 1) { base = n.substr(0, n.size() - 2); w = find(base + "_p.wdd", e); } auto x = w ? Resource::open(w->load()) : nullptr; if (!x) return; std::map<uint32_t, size_t> bits; for (auto& [h, d] : x->dictionary()) bits.emplace(h, d); auto look = shelf(find(base + "_p.wtd", e));
    for (int k = 0; k < 8; k++) { const Prop* v = nullptr; for (auto& q : worn) if (q.place == k) v = &q; if (!v) continue; char b[32]; snprintf(b, sizeof b, "p_%s_%03d", places[k], v->index); auto d = bits.find(joaat(b)); int bone = -1; for (size_t i = 0; i < t.bones.bones.size() && bone < 0; i++) if (ends(lower(t.bones.bones[i].name), holds[k])) bone = int(i); if (d == bits.end() || bone < 0) continue; auto own = shelved(embedded(*x, d->second)); auto l = meshes(*x, d->second); for (auto& m : l) { m.bone = bone; m.skinned = false; } add(t, std::move(l), [&](const std::string& z) { auto h = joaat(z); if (auto i = own.find(h); i != own.end()) return i->second; auto i = look->find(h); return i == look->end() ? nullptr : i->second; }); }
}
void Depot::player(Thing& t, const std::string& e, const std::vector<Wear>& wear) {
    auto w = wardrobe.find(e); if (w == wardrobe.end()) w = wardrobe.find(""); if (w == wardrobe.end()) return; auto& all = w->second; auto file = [&](const std::string& n) -> const Item* { auto i = all.find(n); return i == all.end() ? nullptr : i->second; }; if (auto f = file("player.wft")) if (auto s = Resource::open(f->load())) if (auto d = s->ptr(0xB4)) t.bones = Skeleton::read(*s, *d); std::vector<std::string> names; for (auto& [n, i] : all) if (ends(n, ".wtd")) names.push_back(n.substr(0, n.size() - 4));
    for (int i = 0; i < 11; i++) { const Wear* v = nullptr; for (auto& x : wear) if (x.slot == i) v = &x; const Item* f = nullptr; for (auto x : {"u", "r", "m"}) { char b[32]; snprintf(b, sizeof b, "%s_%03d_%s.wdr", slots[i], v ? v->drawable : 0, x); if (!f) f = file(b); } auto r = f ? Resource::open(f->load()) : nullptr; if (!r) continue; auto own = shelved(embedded(*r, 0));
        add(t, meshes(*r, 0), [&](const std::string& x) -> std::shared_ptr<const Texture> { if (auto k = own.find(joaat(x)); k != own.end()) return k->second; auto q = variant(x, v ? v->texture : 0, names); auto s = shelf(file(lower(q) + ".wtd")); if (auto k = s->find(joaat(q)); k != s->end()) return k->second; return s->empty() ? nullptr : s->begin()->second; }); }
}
void Depot::car(Thing& t, const std::string& n, const Item& f, const std::string& e, const std::vector<int>& paint, int level) {
    auto r = Resource::open(f.load()); auto d = r ? r->ptr(0xB4) : std::nullopt; if (!d) return; t.bones = Skeleton::read(*r, *d); std::vector<std::string> chain{n}; for (auto p = lib.parents.find(n); p != lib.parents.end() && chain.size() < 6; p = lib.parents.find(chain.back())) chain.push_back(p->second); for (std::string s : {"vehshare", "vehshare_truck"}) if (std::find(chain.begin(), chain.end(), s) == chain.end()) chain.push_back(s); auto own = shelved(embedded(*r, *d)); std::vector<std::shared_ptr<const Shelf>> l; for (auto& c : chain) l.push_back(shelf(find(c + ".wtd", e)));
    Look look = [&](const std::string& x) -> std::shared_ptr<const Texture> { auto h = joaat(x); if (auto i = own.find(h); i != own.end()) return i->second; for (auto& s : l) if (auto i = s->find(h); i != s->end()) return i->second; return nullptr; }; std::vector<Vec3> cols; for (int p : paint.empty() ? std::vector<int>{1, 1} : paint) cols.push_back(p >= 0 && size_t(p) < colors.size() ? colors[size_t(p)] : Vec3{0.5f, 0.5f, 0.5f}); auto mats = materials(*r, *d); add(t, meshes(*r, *d, {}, level), look, cols);
    // Every wheel uses the shape of the first one. A helicopter's still blades are parts of their own.
    auto kids = r->ptr(0xD4); std::vector<Mesh> wheel; std::vector<int> at; if (kids) for (size_t i = 0; i < r->v.u8(0x1F3); i++) if (auto k = r->ptr(*kids + 4 * i)) { int b = r->v.u16(*k + 14); if (size_t(b) >= t.bones.bones.size()) continue; auto name = lower(t.bones.bones[size_t(b)].name); auto q = r->ptr(*k + 0x90); if (begins(name, "static_rotor") && q) { auto m = meshes(*r, *q, mats, level); for (auto& x : m) { x.bone = b; x.skinned = false; } add(t, std::move(m), look, cols); } if (!begins(name, "wheel")) continue; at.push_back(b); if (wheel.empty() && q) wheel = meshes(*r, *q, mats, level); } for (int b : at) { auto m = wheel; for (auto& x : m) { x.bone = b; x.skinned = false; } add(t, std::move(m), look, cols); }
}
std::shared_ptr<const Thing> Depot::get(const MapObject& o, const std::string& e) {
    auto& w = world(e); return kept("map:" + e + o.name, [&](Thing& t) {
        t.name = o.name; t.hours = o.hours; std::shared_ptr<Resource> r; size_t at = 0; auto f = o.dictionary.empty() ? nullptr : w.file(o.dictionary + ".wdd"); if (f && (r = Resource::open(f->load()))) { bool found = false; for (auto& [h, d] : r->dictionary()) if (h == joaat(o.name)) { at = d; found = true; break; } if (!found) r.reset(); }
        else { f = w.file(o.name + ".wdr"); if (!f) f = w.file(o.name + ".wft"); if (!f) { std::lock_guard g(lock); if (auto i = mine.find(o.name); i != mine.end()) f = i->second.get(); } if (f) r = Resource::open(f->load()); if (r && r->type == 112) at = r->ptr(0xB4).value_or(0); } if (!r) return; auto own = shelved(embedded(*r, at)); t.bones = Skeleton::read(*r, at); t.lamps = lamps(*r, at); if (r->type == 112) for (auto& q : pieceLamps(*r, t.bones)) t.lamps.push_back(q); auto l = meshes(*r, at); if (l.empty() && r->type == 112) if (auto kids = r->ptr(0xD4)) { auto mats = materials(*r, at); for (size_t i = 0; i < r->v.u8(0x1F3); i++) if (auto k = r->ptr(*kids + 4 * i)) if (auto q = r->ptr(*k + 0x90)) for (auto& m : meshes(*r, *q, mats)) { m.bone = r->v.u16(*k + 14); l.push_back(std::move(m)); } }
        add(t, std::move(l), [&](const std::string& x) -> std::shared_ptr<const Texture> { auto h = joaat(x); if (auto i = own.find(h); i != own.end()) return i->second; const std::string* c = &o.txd; for (int n = 0; c && n < 8; n++, c = w.parent(*c)) { auto s = shelf(w.file(*c + ".wtd")); if (auto i = s->find(h); i != s->end()) return i->second; } return nullptr; });
    });
}
} // namespace iv
