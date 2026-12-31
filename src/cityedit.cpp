#include "cityedit.h"
#include "angles.h"
#include "shape.h"
#include "story.h"
#include <set>

namespace iv {
static Json list(Vec3 p) { return Json::many({p.x, p.y, p.z}); }
static Json list(Quat q) { return Json::many({q.x, q.y, q.z, q.w}); }
static std::optional<Vec3> spotOf(const Json& j) { if (j.list.size() != 3) return {}; for (auto& x : j.list) if (x.is != Json::Is::number) return {}; Vec3 p{j.list[0].real(), j.list[1].real(), j.list[2].real()}; if (length(p) > 1e5f) return {}; return p; }
static Quat turnOf(const Json& j) { if (j.list.size() != 4) return {}; Quat q{j.list[0].real(), j.list[1].real(), j.list[2].real(), j.list[3].real()}; float n = dot(q, q); if (std::abs(n - 1) < 1e-4f) return q; return n > 1e-4f && n < 1e4f ? unit(q) : Quat{}; }
std::string CityEdit::write() const {
    auto j = Json::object(), m = Json::object(); for (auto& [k, x] : moved) { auto o = Json::object(); o.put("object", x.object).put("at", list(x.at)).put("turn", list(x.turn)).put("gone", x.gone); m.put(k, o); } j.put("moved", m);
    auto a = Json::many(); for (auto& x : added) { auto o = Json::object(); o.put("id", x.id).put("object", x.object).put("at", list(x.at)).put("turn", list(x.turn)); a.list.push_back(o); } j.put("added", a);
    auto d = Json::many(); for (auto& x : made) { auto o = Json::object(); o.put("name", x.name).put("low", list(x.low)).put("high", list(x.high)).put("reach", x.reach); d.list.push_back(o); } j.put("made", d); return j.write();
}
CityEdit CityEdit::read(const std::string& s) {
    CityEdit o; auto j = Json::read(s); if (!j) return o; for (auto& [k, x] : (*j)["moved"].map) if (auto p = spotOf(x["at"]); p && !x["object"].text().empty()) o.moved[k] = {lower(x["object"].text()), *p, turnOf(x["turn"]), x["gone"].yes()};
    for (auto& x : (*j)["added"].list) if (auto p = spotOf(x["at"]); p && !x["object"].text().empty()) { auto id = x["id"].text(); o.added.push_back({id.empty() ? newId() : id, lower(x["object"].text()), *p, turnOf(x["turn"])}); }
    // The names become files, so nothing but plain ones gets in.
    for (auto& x : (*j)["made"].list) { auto n = x["name"].text(); auto a = spotOf(x["low"]), b = spotOf(x["high"]); if (a && b && !n.empty() && n.size() < 40 && std::all_of(n.begin(), n.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; })) o.made.push_back({n, *a, *b, std::clamp(x["reach"].real(100), 10.f, 3000.f)}); } return o;
}
std::shared_ptr<const World::Changes> CityEdit::changes(const World& w) const {
    auto c = std::make_shared<World::Changes>(); for (auto& m : made) { MapObject o; o.name = m.name; o.txd = "null"; o.farthest = m.reach; c->own[joaat(m.name)] = o; } for (auto& a : added) c->extra.push_back({joaat(a.object), a.at, a.turn, -1});
    for (auto& [k, m] : moved) { int n = w.find(k); if (n < 0 || w.placed[size_t(n)].object != joaat(m.object)) continue; auto old = w.placed[size_t(n)]; Quat by = m.turn * back(old.turn);
        for (int depth = 0; n >= 0 && depth < 5; depth++) { auto p = w.placed[size_t(n)]; if (m.gone) c->now[n] = std::nullopt; else { p.at = m.at + turn(by, p.at - old.at); p.turn = unit(by * p.turn); c->now[n] = p; } n = w.above(n); } } return c;
}
template <class T> static void put(Data& d, size_t o, T x) { std::memcpy(d.data() + o, &x, sizeof x); }
template <class T> static T get(const Data& d, size_t o) { T x; std::memcpy(&x, d.data() + o, sizeof x); return x; }
std::vector<Write> CityEdit::writes(const World& w, const Library& lib, const fs::path& models) const {
    struct Sheet { Data now, was; size_t count() const { return get<uint32_t>(now, 4); } }; std::map<size_t, Sheet> sheets; std::map<size_t, std::set<size_t>> cut; std::vector<Write> out; const size_t head = 0x44, row = 48;
    auto open = [&](size_t s) -> Sheet& { auto i = sheets.find(s); if (i != sheets.end()) return i->second; auto d = w.sheets[s].file->load(); if (d.size() < head || get<uint32_t>(d, 0) != 3 || head + row * size_t(get<uint32_t>(d, 4)) > d.size()) throw Problem(w.sheets[s].file->name + " couldn't be read."); return sheets[s] = {d, d}; };
    // Outdoor objects are stored turned the other way round from whole interiors.
    auto place = [&](Data& d, size_t o, Vec3 at, Quat q, bool room) { if (!room) q = back(q); float l[] = {at.x, at.y, at.z, q.x, q.y, q.z, q.w}; for (size_t k = 0; k < 7; k++) put(d, o + 4 * k, l[k]); }; auto c = changes(w);
    for (auto& [n, p] : c->now) { auto [s, i] = w.listed(n); auto& t = open(s); if (i >= t.count()) throw Problem("The city has changed since. Start over with these changes."); size_t o = head + row * i; if (p) place(t.now, o, p->at, p->turn, w.isRoom(p->object));
        // Lists in archives are read piece by piece and nothing counts on their numbers. In the others, the detailed things name their stand-ins by number, so there it goes far below the sea instead.
        else if (w.sheets[s].file->entry) cut[s].insert(i); else put(t.now, o + 8, -3000.f); }
    std::map<std::string, std::vector<const Made*>> lines; std::set<std::string> brought;
    for (auto& a : added) {
        const Made* own = nullptr; for (auto& m : made) if (m.name == a.object) own = &m; uint32_t h = joaat(a.object); if (!own && !w.objects.count(h)) throw Problem("The game has no object called " + a.object + ". Take it out of the changes first.");
        // Listed where its neighbours are, so that it comes and goes with them.
        int near_ = w.neighbour(a.at); if (near_ < 0) throw Problem("There's no part of the city near " + a.object + " that could hold it."); auto [s, i] = w.listed(near_); int like = own ? -1 : w.example(h); Data e(row);
        if (like >= 0) { auto [g, j] = w.listed(like); auto& q = open(g).was; std::copy_n(q.begin() + ptrdiff_t(head + row * j), row, e.begin()); } else { auto& q = open(s).was; std::copy_n(q.begin() + ptrdiff_t(head + row * i), row, e.begin()); put(e, 32, uint32_t(384)); put(e, 44, -1.f); }
        put(e, 28, h); put(e, 36, 0xFFFFFFFFu); put(e, 40, 0xFFFFFFFFu); place(e, 0, a.at, a.turn, false); auto& t = open(s); size_t n = t.count(); t.now.insert(t.now.begin() + ptrdiff_t(head + row * n), e.begin(), e.end()); put(t.now, 4, uint32_t(n + 1));
        if (own && brought.insert(own->name).second) { auto& img = w.sheets[s].file->archive; lines[img].push_back(own); out.push_back({img, own->name + ".wdr", readAll(models / path(own->name + ".wdr"))}); }
    }
    for (auto& [s, l] : cut) { auto& t = sheets.at(s); for (auto i = l.rbegin(); i != l.rend(); ++i) { auto o = t.now.begin() + ptrdiff_t(head + row * *i); t.now.erase(o, o + ptrdiff_t(row)); put(t.now, 4, uint32_t(t.count() - 1)); } }
    for (auto& [img, l] : lines) {
        auto want = lower(img); want = want.substr(0, want.rfind('.')) + ".ide"; const Item* f = nullptr; for (auto& i : lib.items) if (!i.entry && lower(i.name) == want) f = &i; auto d = f ? f->load() : Data{}; std::string t(d.begin(), d.end()); auto at = lower(t).find("objs"); if (at == t.npos || t.find_first_not_of(" \t\r\n") != at) throw Problem("The list of objects for this part of the city couldn't be read.");
        std::string end = t.find("\r\n") == t.npos ? "\n" : "\r\n", more; for (auto m : l) { Vec3 mid = (m->low + m->high) * 0.5f; more += end + m->name + ", null, " + std::to_string(int(m->reach)) + ", 0, 0"; for (float x : {m->low.x, m->low.y, m->low.z, m->high.x, m->high.y, m->high.z, mid.x, mid.y, mid.z, length(m->high - m->low) / 2}) { char b[40]; snprintf(b, sizeof b, ", %g", double(x)); more += b; } more += ", null"; }
        t.insert(at + 4, more); out.push_back({"", f->name, Data(t.begin(), t.end())}); }
    for (auto& [s, t] : sheets) if (t.now != t.was) { auto f = w.sheets[s].file; out.push_back({f->entry ? f->archive : "", f->name, t.now}); } return out;
}
CityEdit::Made CityEdit::make(const fs::path& from, const std::string& name, const World& w, const Library& lib, const fs::path& models, const std::function<Rgba(const fs::path&)>& load) {
    const Item* base = nullptr; for (auto n : {"cj_bin_1.wdr", "bm_nybin1.wdr", "gb_bin01.wdr"}) if (!base) base = w.file(n);
    if (!base) { std::vector<std::string> l; for (auto& [n, f] : w.all()) if (n.size() > 4 && n.substr(n.size() - 4) == ".wdr" && n.find("lod") == n.npos && f->entry && f->entry->size < 60000) l.push_back(n); std::sort(l.begin(), l.end()); for (auto& n : l) { auto r = Resource::open(w.file(n)->load()); if (!r || r->type != 110) continue; auto m = meshes(*r, 0); if (m.size() == 1 && !m[0].skinned && Skeleton::read(*r, 0).bones.empty()) { base = w.file(n); break; } } } if (!base) throw Problem("There's no object to go by.");
    const Item* like = nullptr; for (auto& i : lib.items) if (extension(i.name) == "wtd") { bool guns = lower(i.archive).find("weapons.img") != std::string::npos; if (!like || guns) like = &i; if (guns) break; }
    auto s = Shape::read(from); if (!s.triangles()) throw Problem("There's nothing in that model."); auto b = s.bounds(); Vec3 c{(b.low.x + b.high.x) / 2, (b.low.y + b.high.y) / 2, b.low.z}; s.change([&](Vec3 p) { return p - c; }); auto r = replaceModel(base->load(), 0, s, like ? like->load() : Data{}, [](auto&) { return false; }, load); fs::create_directories(models); writeAll(models / path(name + ".wdr"), r.data); b = s.bounds(); return {name, b.low, b.high, std::clamp(length(b.high - b.low) * 25, 80.f, 300.f)};
}
} // namespace iv
