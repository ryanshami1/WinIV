// WinIV: putting things in the city, and making scenes with them.
#include "angles.h"
#include "town.h"

namespace iv {
using Made = Added::Kind; static bool isJet(const std::string& m) { auto n = lower(m); return n == "cj_plane_1" || n == "ec_jet"; }
const Added* Town::picked() const { for (auto& t : things) if (t.id == chosen) return &t; return nullptr; }
Look Town::lookOf(const Added& a) const { return {a.kind == Made::car ? 'c' : a.kind == Made::person ? 'p' : 'o', a.model, a.episode, a.paint, a.style}; }
bool Town::flies(const Added& a) const { return isJet(a.model) || (a.kind == Made::car && sort(a.model) == Sort::heli); } bool Town::drives(const Added& a) const { return a.kind == Made::car || isJet(a.model); }
std::vector<Added> Town::present() const { auto o = things; if (story) return o; for (auto& t : o) { if (auto w = roams.find(t.id); w != roams.end()) { t.at = w->second.at; t.turn = w->second.turn; } if (auto c = sent.find(t.id); c != sent.end()) { t.at = c->second.at; t.turn = c->second.turned(); } } return o; }

// What there is to add ----------------------------------------------------------------
static std::string plain(std::string s) { std::replace(s.begin(), s.end(), '_', ' '); return s; }
std::string personName(const std::string& m) {
    auto n = lower(m); static const std::map<std::string, std::string> known{{"player", "niko"}, {"cs_philb", "phil bell"}, {"cs_rayb", "ray boccino"}, {"cs_jimmyp", "jimmy pegorino"}}; if (auto k = known.find(n); k != known.end()) return k->second; for (std::string p : {"ig_", "cs_", "csb_"}) if (!n.compare(0, p.size(), p)) return plain(n.substr(p.size()));
    if (n.size() > 4 && (n[0] == 'm' || n[0] == 'f') && n[1] == '_' && n[3] == '_') return plain(n.substr(4)) + (n[0] == 'm' ? " (man" : " (woman") + (n[2] == 'o' ? ", older)" : ")"); return plain(n);
}
std::vector<Choice> choices(Depot& d) {
    std::vector<Choice> o; std::set<std::string> seen; std::map<std::string, std::map<uint32_t, std::string>> words; for (auto& i : d.lib.items) if (!i.entry) for (std::string e : {"", "TLAD/", "TBoGT/"}) if (lower(i.name) == lower(e + "common/text/american.gxt")) if (auto w = Words::open(i.load())) for (auto& t : w->tables) for (auto& l : t.lines) words[e].emplace(l.key, l.text);
    for (std::string e : {"", "TLAD/", "TBoGT/"}) {
        std::string from = e.empty() ? "" : e == "TLAD/" ? "lost and damned" : "gay tony"; auto say = [&](const std::string& w) -> std::string { if (w.empty()) return ""; for (auto& x : {e, std::string()}) if (auto i = words[x].find(joaat(w)); i != words[x].end() && !i->second.empty()) return i->second; return ""; }; std::map<std::string, std::string> names; std::string text = d.loose(e + "common/data/vehicles.ide"); size_t p = 0;
        while (p < text.size()) { size_t q = text.find('\n', p); if (q == std::string::npos) q = text.size(); std::vector<std::string> w; std::string l = text.substr(p, q - p); p = q + 1; for (size_t a = 0; a <= l.size();) { size_t b = l.find(',', a); if (b == std::string::npos) b = l.size(); auto x = l.substr(a, b - a); size_t i = x.find_first_not_of(" \t\r"), j = x.find_last_not_of(" \t\r"); w.push_back(i == std::string::npos ? "" : x.substr(i, j - i + 1)); a = b + 1; } if (w.size() > 8) for (int k : {5, 4, 3}) if (auto s = say(w[size_t(k)]); !s.empty()) { names[lower(w[0])] = s; break; } }
        auto cars = lower(e + "pc/models/cdimages/vehicles.img"), people = lower(e + "pc/models/cdimages/componentpeds.img"); for (auto& i : d.lib.items) { auto a = lower(i.archive), n = lower(i.name), s = stem(n), x = extension(n); auto detail = s + (from.empty() ? "" : "   " + from);
            if (a == cars && x == "wft" && seen.insert("c" + s).second) o.push_back({Made::car, names.count(s) ? names[s] : s, detail, s, e}); if (a == people && x == "wdd" && (s.size() < 3 || s.compare(s.size() - 2, 2, "_p")) && seen.insert("p" + s).second) o.push_back({Made::person, personName(s), detail, s, e}); } }
    for (std::string e : {"", "TLAD/", "TBoGT/"}) if (std::any_of(d.lib.items.begin(), d.lib.items.end(), [&](auto& i) { return lower(i.archive) == lower(e + "pc/models/cdimages/playerped.rpf"); })) o.push_back({Made::person, e.empty() ? "niko" : e == "TLAD/" ? "johnny" : "luis", "player", "player", e});
    auto& w = d.world(""); for (auto& [h, x] : w.objects) if (x.name.compare(0, 3, "lod") && x.name.compare(0, 4, "slod") && x.name.find("_lod") == std::string::npos && (!x.dictionary.empty() || w.file(x.name + ".wdr") || w.file(x.name + ".wft"))) o.push_back({Made::object, plain(x.name), "", x.name, ""});
    std::set<std::string> fx; for (auto& e : d.effects().all) if (fx.insert(e->episode + e->name).second) o.push_back({Made::effect, plain(e->name), e->episode.empty() ? "" : e->episode == "TLAD/" ? "lost and damned" : "gay tony", e->name, e->episode});
    std::stable_sort(o.begin(), o.end(), [](auto& a, auto& b) { return std::pair(int(a.kind), lower(a.title)) < std::pair(int(b.kind), lower(b.title)); }); return o;
}
std::vector<std::string> allMoves(const Library& lib) {
    std::vector<const Item*> f; for (auto& i : lib.items) if (lower(i.archive) == "pc/anim/anim.img" && extension(i.name) == "wad") f.push_back(&i); std::vector<std::vector<std::string>> l(f.size()); together(f.size(), [&](size_t i) { try { for (auto& c : Clip::open(f[i]->load())) l[i].push_back(stem(lower(f[i]->name)) + "/" + lower(c.name)); } catch (const std::exception&) {} }); std::vector<std::string> o; for (auto& x : l) o.insert(o.end(), x.begin(), x.end()); std::sort(o.begin(), o.end()); return o;
}

// Changes -----------------------------------------------------------------------------
void Town::push() { past.push_back({present(), story}); if (past.size() > 100) past.erase(past.begin()); }
void Town::changed(const std::function<void()>& go) { if (playing) play(); push(); auto old = things; go(); record(old); changes++; }
void Town::edit(const std::function<void(Added&)>& go) { if (!picked()) return; changed([&] { things = present(); for (auto& t : things) if (t.id == chosen) { roams.erase(t.id); go(t); if (drives(t)) send(t); } }); }
void Town::undoLast() { if (past.empty()) { note = "nothing to undo"; return; } auto p = std::move(past.back()); past.pop_back(); things = p.things; if (story && p.story) { story = p.story; settleStory(); } else { roams.clear(); sendAll(); } if (!picked()) { chosen.clear(); posing = drawing = false; } changes++; }
void Town::removeChosen() { if (chosen.empty()) return; changed([&] { roams.erase(chosen); recall(chosen); things.erase(std::remove_if(things.begin(), things.end(), [&](auto& t) { return t.id == chosen; }), things.end()); }); chosen.clear(); drawing = posing = false; }
void Town::clearThings() { changed([&] { things.clear(); roams.clear(); sent.clear(); }); chosen.clear(); drawing = posing = false; }
void Town::load(std::vector<Added> l) { things = std::move(l); past.clear(); roams.clear(); sent.clear(); chosen.clear(); started = false; }
void Town::turnChosen(float by) { edit([&](Added& t) { t.turn += by; }); }
static std::vector<int> paintOf(Depot& d, Dice& dice) { int n = int(std::max<size_t>(1, d.colors.size())), a = pick(dice, n); return {a, pick(dice, 2) ? a : pick(dice, n)}; }
void Town::restyle() { edit([&](Added& t) { if (t.kind == Made::car) t.paint = paintOf(depot, dice); else t.style = 1 + pick(dice, 9999); }); }
void Town::copyChosen() { auto p = present(); for (auto t : p) if (t.id == chosen) { t.id = newId(); t.at = t.at + Vec3{std::cos(t.turn), std::sin(t.turn), 0} * (t.kind == Made::car ? 2.8f : 1.2f); if (t.kind == Made::person) t.style = 1 + pick(dice, 9999); t.route.clear(); if (t.drive == "path") t.drive = "auto"; changed([&] { things = present(); things.push_back(t); chosen = t.id; send(t); }); return; } }
std::string Town::add(Added::Kind k, const std::string& model, const std::string& ep, Vec3 at) {
    Added t; t.id = newId(); t.kind = k; t.model = model; t.episode = ep; t.at = at; t.turn = k == Made::person ? yaw + pi : yaw + pi / 2; if (k == Made::car) t.paint = paintOf(depot, dice); if (k == Made::person && model.size() > 1 && model[1] == '_') t.style = pick(dice, 10000);
    // A car lines up with its lane, a boat with its way, and a train stands on the rails.
    if (k == Made::car) { t.drive = "auto"; auto s = sort(model); Vec3 f = heading(t.turn); if (s == Sort::train) { if (auto r = rail(at)) { auto q = rails.tracks[size_t(r->first)].car(r->second); t.at = q.at; t.turn = q.yaw; } } else if (s == Sort::boat) { if (auto l = sea_.lane(at, &f, 60)) t.turn = yawOf(sea_.along(l->link)); } else if (auto l = streets.lane(at, &f, 5)) t.turn = yawOf(streets.along(l->link)); home[t.id] = {t.at, t.turn}; }
    changed([&] { things.push_back(t); chosen = t.id; send(t); }); return t.id;
}
void Town::driveBy(const std::string& how) { drawing = how == "path"; edit([&](Added& t) { t.drive = how; if (how == "path") { t.route.clear(); if (auto h = home.find(t.id); h != home.end()) { t.at = h->second.first; t.turn = h->second.second; } } }); }
void Town::finishPath() { drawing = false; if (auto t = picked()) send(*t); }
/// Every change to someone becomes a key at the moment being shown.
void Town::record(const std::vector<Added>& old) {
    if (!story) return; auto& f = *story; auto key = [](const Added& x, double t) { return Story::Key{"", t, x.at, x.turn, x.act, x.limbs}; };
    for (auto& x : things) { auto o = std::find_if(old.begin(), old.end(), [&](auto& q) { return q.id == x.id; }); if (o == old.end()) continue; auto a = *o; a.at = x.at; a.turn = x.turn; a.act = x.act; a.limbs = x.limbs; if (a == *o) continue; if (f.keys[x.id].empty() && time > Story::close) f.put(key(*o, 0), x.id); f.put(key(x, time), x.id); }
    auto here = [&](const std::string& id) { return std::any_of(things.begin(), things.end(), [&](auto& t) { return t.id == id; }); }; for (auto k = f.keys.begin(); k != f.keys.end();) k = here(k->first) && !k->second.empty() ? std::next(k) : f.keys.erase(k); for (auto& c : f.cues) if (!c.who.empty() && !here(c.who)) c.who.clear();
}

// Pointing ----------------------------------------------------------------------------
Vec3 Town::ray(float x, float y) const { float t = std::tan(fov * pi / 360); return unit(iv::turn(view().turn, {(x * 2 - 1) * t * aspect, 1, (1 - y * 2) * t})); }
/// Where a point of the city is in the picture, and how far off; nothing behind the camera.
std::optional<Vec3> Town::project(Vec3 p) const { Vec3 l = iv::turn(back(view().turn), p - eye); if (l.y < 0.15f) return {}; float t = std::tan(fov * pi / 360) * l.y; return Vec3{(l.x / (t * aspect) + 1) / 2, (1 - l.z / t) / 2, l.y}; }
std::optional<Vec3> Town::surface(float x, float y) const { Vec3 d = ray(x, y); auto h = floor ? floor->hit(eye, d, 260) : std::nullopt; float k = d.z < 0 && eye.z > 0 ? -eye.z / d.z : INFINITY; bool wet = k < 260 && water(eye + d * k).has_value(); if (h && (!wet || h->away < k + 0.2f)) return eye + d * h->away; if (wet) return eye + d * k; return {}; }
std::string Town::thingAt(float x, float y) const {
    Vec3 d = ray(x, y); auto h = floor ? floor->hit(eye, d, 260) : std::nullopt; float wall = (h ? h->away : 260) + 1.5f, best = INFINITY; std::string o;
    for (auto& t : present()) { float r = 0.5f, up = 0.5f; if (t.kind != Made::effect) { auto f = figure(lookOf(t)); if (!f || f->thing->empty()) continue; float big = std::max({f->size.x, f->size.y, f->size.z}) / 2; r = t.kind == Made::car ? 1.6f : t.kind == Made::person ? 0.65f : std::clamp(big * 0.75f, 0.3f, 6.f); up = t.kind == Made::car ? 0.8f : t.kind == Made::person ? 0.95f : f->size.z / 2; }
        // Cars are long: three balls along them.
        for (float k : {-1.6f, 0.f, 1.6f}) { if (k != 0 && t.kind != Made::car) continue; Vec3 c = t.at + Vec3{0, 0, up} + heading(t.turn) * k - eye; float a = dot(c, d), off = length(c - d * a); if (a > 0 && off < r && a - r < wall && a < best) { best = a; o = t.id; } } } return o;
}
std::vector<Vec3> Town::corners(const std::string& id) const {
    std::vector<Vec3> o; for (auto& t : present()) if (t.id == id) { Vec3 lo{-0.4f, -0.4f, 0}, hi{0.4f, 0.4f, 0.8f}; Matrix m = iv::place({t.at.x, t.at.y, t.at.z}, around({0, 0, 1}, t.turn)); if (t.kind == Made::person) hi.z = 1.85f; else if (t.kind != Made::effect) { auto p = posed(t); if (!p) return o; lo = p->figure->thing->box.low; hi = p->figure->thing->box.high; m = p->world; } for (int k = 0; k < 8; k++) o.push_back(m.point({k & 1 ? hi.x : lo.x, k & 2 ? hi.y : lo.y, k & 4 ? hi.z : lo.z})); } return o;
}
void Town::click(float x, float y) {
    if (drawing && picked()) { auto p = surface(x, y); if (!p) { note = "point at the ground"; return; } push(); recall(chosen); for (auto& t : things) if (t.id == chosen) t.route.push_back(*p); changes++; return; }
    if (posing) { for (auto& q : dots()) if (auto s = project(q.at); s && std::hypot((s->x - x) * aspect, s->y - y) < 0.022f) { joint = q.joint; return; } return; } auto t = thingAt(x, y); if (t != chosen) { chosen = t; posing = drawing = false; joint = nullptr; }
}
bool Town::grab(float x, float y) {
    if (posing) { float best = 0.022f; const Joint* j = nullptr; for (auto& q : dots()) if (auto s = project(q.at)) if (float d = std::hypot((s->x - x) * aspect, s->y - y); d < best) { best = d; j = q.joint; } if (!j) return false; if (playing) play(); joint = j; push(); pulling = true; return true; }
    if (drawing) return false; auto t = thingAt(x, y); if (t.empty()) return false; if (playing) play(); if (t != chosen) { chosen = t; posing = false; joint = nullptr; } grabbed = t; moved = false; return true;
}
void Town::carry(float x, float y) {
    if (pulling && joint) { for (auto& q : dots()) if (q.joint == joint) { Vec3 d = ray(x, y), f = iv::turn(view().turn, {0, 1, 0}); pull(*joint, eye + d * (dot(q.at - eye, f) / std::max(0.05f, dot(d, f)))); return; } return; }
    auto i = std::find_if(things.begin(), things.end(), [&](auto& t) { return t.id == grabbed; }); if (grabbed.empty() || i == things.end()) return; auto p = surface(x, y); if (!p) return; if (!moved) { moved = true; push(); } auto old = things; if (auto w = roams.find(grabbed); w != roams.end()) { i->turn = w->second.turn; roams.erase(w); } if (auto c = sent.find(grabbed); c != sent.end()) { i->turn = c->second.turned(); sent.erase(c); } Vec3 was = i->at; i->at = *p;
    // In a scene, someone sent across the street arrives facing the way they went.
    if (story) { std::optional<Vec3> from; auto k = story->keys.find(grabbed); if (k != story->keys.end() && !k->second.empty()) { for (auto& q : k->second) if (q.time < time - Story::close) from = q.at; } else if (time > Story::close) from = was; if (from && i->kind != Made::object && i->kind != Made::effect && apart(*from, *p) > 1) { float y2 = yawOf(*p - *from); if (i->kind == Made::person || std::cos(y2 - i->turn) > -0.5f) i->turn = y2; } record(old); }
}
void Town::letGo() { pulling = false; if (moved) { changes++; for (auto& t : things) if (t.id == grabbed) { if (t.kind == Made::car) home[t.id] = {t.at, t.turn}; send(t); } } grabbed.clear(); moved = false; }

// Cars that go by themselves ----------------------------------------------------------
void Town::sendAll() { sent.clear(); if (!story) for (auto& t : things) send(t); }
void Town::send(const Added& t) {
    recall(t.id); if (story || !drives(t) || (t.drive != "auto" && t.drive != "path") || (t.drive == "path" && drawing)) return; Vec3 f = heading(t.turn); auto s = isJet(t.model) ? Sort::plane : sort(t.model); Car c; c.look = lookOf(t); c.at = t.at; c.yaw = t.turn; c.sort = s; c.id = ++ids;
    if (s == Sort::heli || s == Sort::plane) { bool jet = s == Sort::plane; if (jet) c.yaw += pi; c.top = jet ? 62.f : 21.f; c.home = t.at; c.i = 0; if (t.drive == "path") { for (auto p : t.route) c.ways.push_back({p, 0}); if (!c.ways.empty()) c.loop = jet || (c.ways.size() > 2 && apart(c.ways.back().at, t.at) < 25); } if (!jet) c.driver = newPerson(); sent[t.id] = c; return; }
    if (t.drive == "path") { if (t.route.empty()) return; auto w = ways(t, s != Sort::boat); if (w.size() < 2) return; c.ways = w; c.loop = w.size() > 3 && apart(w.front().at, w.back().at) < 16; c.driver = newPerson(); sent[t.id] = c; return; }
    if (s == Sort::train) { auto r = rail(t.at); if (!r) { note = "that train is too far from its rails. Put it on or under them, or give it a path"; return; } c.rail = Rails::Train{r->first, 1, r->second, 0}; ride(c, 0); sent[t.id] = c; return; }
    auto& r = s == Sort::boat ? sea_ : streets; auto l = r.lane(t.at, &f, s == Sort::boat ? 90 : 14); if (!l) { note = s == Sort::boat ? "that boat is too far from where boats go. Give it a path instead" : "that car is too far from a road to drive by itself. Give it a path instead"; return; }
    auto q = start(c.look, l->link, l->lane, std::min(r.links[size_t(l->link)].length * 0.9f, l->along + (s == Sort::boat ? 20 : 8))); if (!q) return; q->at = t.at; q->yaw = t.turn; q->ways.insert(q->ways.begin(), Roads::Way{t.at, 0}); q->i = 1; q->driver = newPerson(); sent[t.id] = *q;
}
/// The line nearest to a place, and where on it that is.
std::optional<std::pair<int, float>> Town::rail(Vec3 p) const { float best = 40; std::optional<std::pair<int, float>> o; for (int i = 0; i < int(rails.tracks.size()); i++) if (auto [s, off] = rails.tracks[size_t(i)].nearest(p); off < best) { best = off; o = {i, s}; } return o; }
void Town::ride(Car& c, float dt) { auto& k = rails.tracks[size_t(c.rail->track)]; if (k.loop) Rails::ride(*c.rail, k, dt, INFINITY); c.speed = c.rail->speed; auto q = k.car(c.rail->s); c.at = q.at; c.yaw = q.yaw; c.pitch = q.pitch; }
/// The player's points joined up: by road where both ends are on one, otherwise in a smooth line.
std::vector<Roads::Way> Town::ways(const Added& t, bool roads) const {
    std::vector<Vec3> p{t.at}; p.insert(p.end(), t.route.begin(), t.route.end()); std::vector<Roads::Way> o{{p[0], 0}}; if (p.size() < 2) return o; Vec3 f = length(p[1] - p[0]) > 0.1f ? unit(p[1] - p[0]) : heading(t.turn);
    for (size_t i = 1; i < p.size(); i++) { Vec3 a = p[i - 1], b = p[i]; float d = apart(a, b); if (d < 0.5f) continue; bool done = false;
        if (roads && d > 26) if (auto x = streets.lane(a, &f, 7)) { auto w = streets.route(*x, streets.lanes(b, 9)); float sum = 0; Vec3 q = a; for (auto& k : w) { sum += apart(q, k.at); q = k.at; } if (!w.empty() && sum < d * 3 + 60) { for (auto& k : w) if (apart(k.at, a) > 3 && apart(k.at, b) > 3) o.push_back(k); o.push_back({b, 0}); done = true; } }
        if (!done) { Vec3 e = i + 1 < p.size() ? p[i + 1] : b, z = i > 1 ? p[i - 2] : a - f * (d * 0.5f), m = (b - z) * 0.5f, n = (e - a) * 0.5f; int steps = std::max(2, int(d / 3)); for (int k = 1; k <= steps; k++) { float u = float(k) / float(steps), u2 = u * u, u3 = u2 * u; o.push_back({a * (2 * u3 - 3 * u2 + 1) + m * (u3 - 2 * u2 + u) + b * (3 * u2 - 2 * u3) + n * (u3 - u2), 0}); } }
        if (o.size() > 1) if (Vec3 q = o.back().at - o[o.size() - 2].at; length(q) > 0.01f) f = unit(q); } return o;
}
std::vector<Vec3> Town::pathOf(const Added& t) const { std::vector<Vec3> o; Added a = t; if (auto h = home.find(t.id); h != home.end()) a.at = h->second.first; if (flies(a)) { o.push_back(a.at); o.insert(o.end(), a.route.begin(), a.route.end()); return o; } for (auto& w : ways(a, sort(a.model) != Sort::boat)) o.push_back(w.at); return o; }

/// Someone told to walk wanders about, and turns away from walls, drops, steep steps, cars and other people.
void Town::roam(const Added& t, float dt) {
    auto c = clip(lookOf(t), t.act); if (!c || !floor) return; auto i = roams.emplace(t.id, Roaming{t.at, t.turn, t.turn, 0}).first; auto& w = i->second; auto& g = *floor; if (std::max(std::abs(w.at.x - g.middle.x), std::abs(w.at.y - g.middle.y)) > Ground::reach - 12) return; auto end = c->vector(float(c->frames - 1), track::moverPosition); float speed = (end ? length(*end) : 1.4f) / std::max(0.3f, c->duration), by = half(w.aim - w.turn); w.turn += std::clamp(by, -dt * 3, dt * 3); Vec3 f = heading(w.turn);
    if (clock > w.next) { w.next = clock + 0.18; auto z = g.below(w.at + f * 0.8f + Vec3{0, 0, 0.7f}, 4); bool wall = g.hit(w.at + Vec3{0, 0, 0.9f}, f, 1.1f).has_value(), full = false; for (auto& o : present()) { if (o.id == t.id) continue; Vec3 d = o.at - w.at; full = full || (length(d) < (o.kind == Made::car ? 3.f : 1.1f) && dot(d, f) > 0 && std::abs(d.z) < 2); } if (wall || full || !z || std::abs(*z - w.at.z) > 0.45f) { w.aim = w.turn + (pick(dice, 2) ? 1.f : -1.f) * between(dice, 0.9f, 2.6f); w.next = clock + 0.45; } else if (!pick(dice, 30)) w.aim += between(dice, -0.6f, 0.6f); }
    Vec3 n = w.at + f * (speed * dt * (std::abs(by) > 0.8f ? 0.25f : 1)); if (!g.hit(w.at + Vec3{0, 0, 0.9f}, f, 0.45f)) if (auto z = g.below(n + Vec3{0, 0, 0.7f}, 2.5f); z && std::abs(*z - w.at.z) < 0.6f) w.at = {n.x, n.y, w.at.z + (*z - w.at.z) * soon(dt * 10)};
}

// Showing them ------------------------------------------------------------------------
/// The still blades of a parked helicopter, or the turning ones of a flying one.
std::optional<std::vector<Matrix>> Town::rotors(const Figure& f, float spin, float stood) const { if (!f.bladed) return {}; auto& b = f.thing->bones; auto p = b.bind; bool fast = stood > 0.55f; for (size_t i = 0; i < p.size(); i++) { auto n = lower(b.bones[i].name); bool still = !n.compare(0, 12, "static_rotor"), moves = !n.compare(0, 12, "moving_rotor"); if (!still && !moves) continue; if ((!fast && moves) || (fast && still)) { for (auto& r : p[i].m) for (float& v : r) v = 0; continue; } Vec3 at = spot(p[i]); bool rear = n.back() == '2'; p[i] = iv::place(at, around(rear ? Vec3{1, 0, 0} : Vec3{0, 0, 1}, rear ? spin * 1.7f : spin) * turnOf(b.bind[i])); } return p; }
/// The clips that shape a face: how they usually look, and what they are saying.
std::vector<Skeleton::Shaping> Town::face(const Look& who, const Skeleton& s, double t, const std::string& id) const {
    std::vector<Skeleton::Shaping> o; bool fine = s.fineFace(), her = Act::her(who.model); std::string set = std::string(her ? "f" : "m") + (fine ? "_hi" : "_lo"); auto get = [&](const std::string& f, const char* n) { auto c = clip(f + "@" + set, n); return c || !her || !fine ? c : clip(f + "@m_hi", n); };
    if (auto m = get("facials", fine ? "plyr_mood_normal" : "mood_normal")) o.push_back({m, float(std::fmod(t * 30 + who.style % 97, double(std::max(1, m->frames - 1)))), 1}); static const char* shapes[] = {"a", "e", "ouwq", "lth", "s", "fv", "mbp"};
    if (auto l = lips.find(id); !id.empty() && l != lips.end()) { float sum = 0; for (float v : l->second) sum += v; if (sum > 0.02f) { for (auto& x : o) x.weight = std::max(0.f, 1 - sum); for (size_t i = 0; i < 7 && i < l->second.size(); i++) if (l->second[i] > 0.01f) if (auto c = get("visemes", shapes[i])) o.push_back({c, 0, l->second[i]}); } } return o;
}
std::optional<Town::Posed> Town::posed(const Added& t) const {
    if (t.kind == Made::effect) return {}; auto look = lookOf(t); auto f = figure(look); if (!f || f->thing->empty()) return {}; Posed p; p.figure = f;
    if (auto s = sent.find(t.id); s != sent.end()) { auto& c = s->second; p.car = &c; p.world = placed(c, f->foot); auto q = c.sort == Sort::heli ? rotors(*f, c.spin, c.stood) : c.sort == Sort::plane ? std::nullopt : wheels(*f, c.spin, c.steer); if (q) p.pose = *q; return p; } if (story) return acting(t, *f);
    Vec3 at = t.at; float turned = t.turn; Matrix body; auto& b = f->thing->bones; if (auto w = roams.find(t.id); w != roams.end()) { at = w->second.at; turned = w->second.turn; }
    if (t.kind == Made::person && !b.bones.empty()) if (auto c = clip(look, t.act)) { float fr = float(std::fmod(clock * 30 + t.style % 60, double(std::max(1, c->frames - 1)))); std::map<std::string, std::pair<Quat, float>> limbs; for (auto& [n, q] : t.limbs) limbs[n] = {q, 1.f}; p.pose = b.pose({{c}, fr}, nullptr, 0, limbs, apart(at, eye) < 30 ? face(look, b, clock, t.id) : std::vector<Skeleton::Shaping>{});
        // Clips keep the whole body's own shift and turn apart from its bones. Walking forward is done by `roam`.
        Vec3 by = c->vector(fr, track::moverPosition).value_or(Vec3{}); if (t.act == "walk" || t.act == "run") by.y = 0; body = iv::place(by, c->rotation(fr, track::moverRotation).value_or(Quat{})); }
    if (t.kind == Made::car) if (auto r = rotors(*f, 0, 0)) p.pose = *r; p.world = iv::place(at - Vec3{0, 0, f->foot}, around({0, 0, 1}, turned)) * body; return p;
}
/// One of the scene's things as it is at the moment shown.
Town::Posed Town::acting(const Added& t, const Figure& f) const {
    auto s = story->state(t, time); Vec3 at = s.at; Posed p; p.figure = &f; auto look = lookOf(t); auto found = story->keys.find(t.id);
    // Whoever starts and ends on the ground stays on it in between.
    if (s.moving && t.kind != Made::object && found != story->keys.end() && floor) { auto& k = found->second; size_t i = 0; while (i + 1 < k.size() && k[i + 1].time <= time) i++; auto low = [&](Vec3 q) { auto z = floor->below(q + Vec3{0, 0, 0.6f}, 1.4f); return z && std::abs(*z - q.z) < 0.12f; }; if (i + 1 < k.size() && low(k[i].at) && low(k[i + 1].at)) if (auto z = floor->below(at + Vec3{0, 0, 0.9f}, 2)) at.z = *z; }
    if (t.kind == Made::car) { Car c; c.look = look; c.at = at; c.yaw = s.turn; c.sort = sort(t.model); c.spin = std::fmod(-s.now.gone / 0.34f, 2 * pi); Vec3 d = heading(s.turn);
        if (c.sort == Sort::heli) { auto z = floor ? floor->below(at + Vec3{0, 0, 0.5f}, 400) : std::nullopt; c.stood = s.moving || !z || at.z - *z > 0.6f ? 1.f : 0.f; p.world = placed(c, f.foot); if (auto r = rotors(f, c.stood * float(std::fmod(time * 34, 2. * pi)), c.stood)) p.pose = *r; return p; }
        if (s.moving && c.sort != Sort::boat && floor) { auto a = floor->below(at + d * 1.4f + Vec3{0, 0, 1}, 3), b = floor->below(at - d * 1.4f + Vec3{0, 0, 1}, 3); if (a && b && std::abs(*a - *b) < 1.6f) { c.pitch = std::atan2(*a - *b, 2.8f); c.at.z = (*a + *b) / 2; } } if (s.moving) { auto n = story->state(t, std::min(story->length, time + 0.15)); c.steer = std::clamp(std::atan(half(n.turn - s.turn) / std::max(0.3f, apart(n.at, s.at)) * 2.7f), -0.55f, 0.55f); }
        p.world = placed(c, f.foot); if (auto w = wheels(f, c.spin, c.steer)) p.pose = *w; return p; }
    auto base = iv::place(at - Vec3{0, 0, f.foot}, around({0, 0, 1}, s.turn)); p.world = base; auto& b = f.thing->bones; if (t.kind != Made::person || b.bones.empty()) return p;
    struct Layer { Skeleton::Doing doing; Matrix shift; }; auto layer = [&](const Story::Stance& x) -> std::optional<Layer> { auto c = clip(look, x.legs); if (!c) c = clip(look, "stand"); if (!c) return {}; auto frame = [&](const Clip& q) { return float(std::fmod(std::max(0., time - x.since) * 30, double(std::max(1, q.frames - 1)))); }; float fr = frame(*c); double n = std::max(1, c->frames - 1); if (x.moving) { auto e = c->vector(float(c->frames - 1), track::moverPosition); fr = float(std::fmod(double(x.gone / std::max(0.3f, e ? length(*e) : 1.4f)) * n, n)); } Vec3 by = c->vector(fr, track::moverPosition).value_or(Vec3{}); if (x.moving) by.y = 0; auto up = x.upper.empty() ? nullptr : clip(look, x.upper); return Layer{{{c}, fr, up, up ? frame(*up) : 0}, iv::place(by, c->rotation(fr, track::moverRotation).value_or(Quat{}))}; };
    auto a = layer(s.now); if (!a) return p; std::optional<Layer> old; if (s.fade > 0 && s.before && (s.before->legs != s.now.legs || s.before->upper != s.now.upper)) old = layer(*s.before); if (old) for (auto& r : {0, 1, 2}) a->shift.m[r][3] += (old->shift.m[r][3] - a->shift.m[r][3]) * s.fade;
    p.world = base * a->shift; p.pose = b.pose(a->doing, old ? &old->doing : nullptr, s.fade, s.limbs, apart(at, eye) < 30 ? face(look, b, time, t.id) : std::vector<Skeleton::Shaping>{}); return p;
}

// Limbs -------------------------------------------------------------------------------
/// `turns` is the bone a dot swings; `reach` also bends the limb above, so hands and feet go where they are put.
const std::vector<Town::Joint>& Town::joints() {
    static const std::vector<Joint> l{{"head", "Char_Head", "Char_Head", nullptr}, {"chest", "Char_Neck", "Char_Spine1", nullptr}, {"elbow L", "Char_L_Forearm", "Char_L_UpperArm", nullptr}, {"hand L", "Char_L_Hand", "Char_L_Forearm", "Char_L_UpperArm"}, {"fingers L", "Char_L_Finger2", "Char_L_Hand", nullptr}, {"knee L", "Char_L_Calf", "Char_L_Thigh", nullptr}, {"foot L", "Char_L_Foot", "Char_L_Calf", "Char_L_Thigh"}, {"toes L", "Char_L_Toe0", "Char_L_Foot", nullptr},
        {"elbow R", "Char_R_Forearm", "Char_R_UpperArm", nullptr}, {"hand R", "Char_R_Hand", "Char_R_Forearm", "Char_R_UpperArm"}, {"fingers R", "Char_R_Finger2", "Char_R_Hand", nullptr}, {"knee R", "Char_R_Calf", "Char_R_Thigh", nullptr}, {"foot R", "Char_R_Foot", "Char_R_Calf", "Char_R_Thigh"}, {"toes R", "Char_R_Toe0", "Char_R_Foot", nullptr}}; return l;
}
Vec3 Town::dotAt(const Joint& j, const Posed& p) const { auto& b = p.figure->thing->bones; int i = b.find(j.dot); if (i < 0 || size_t(i) >= p.pose.size()) return {INFINITY, 0, 0}; auto& m = p.pose[size_t(i)]; Vec3 o = spot(m); if (std::string(j.name) == "head") o = o + iv::turn(turnOf(m) * back(turnOf(b.bind[size_t(i)])), {0, 0, 0.16f}); return o; }
std::vector<Town::Handle> Town::dots() const { std::vector<Handle> o; auto t = picked(); if (!posing || !t || t->kind != Made::person) return o; auto p = posed(*t); if (!p || p->pose.empty()) return o; for (auto& j : joints()) if (Vec3 v = dotAt(j, *p); std::isfinite(v.x)) o.push_back({&j, p->world.point(v)}); return o; }
static Quat swing(Vec3 a, Vec3 c) { float l = length(a), m = length(c); if (l < 1e-4f || m < 1e-4f || dot(a, c) / l / m < -0.9995f) return {}; return between(a * (1 / l), c * (1 / m)); }
/// Pulls a dot towards a place in the city, as far as the body lets it.
void Town::pull(const Joint& j, Vec3 aim) {
    auto t = picked(); if (!t) return; auto q = posed(*t); if (!q || q->pose.empty()) return; auto& b = q->figure->thing->bones; auto at = [&](const char* n) -> std::optional<Vec3> { int i = b.find(n); if (i < 0) return {}; return spot(q->pose[size_t(i)]); }; Vec3 p = dotAt(j, *q), target = undo(q->world).point(aim); auto root = at(j.turns); if (!root || !std::isfinite(p.x)) return; auto s = j.reach ? at(j.reach) : std::nullopt; if (!s) { turnBones({{j.turns, swing(p - *root, target - *root)}}); return; }
    // Two bones: find where the elbow or knee has to go, bending the way it bends now.
    float a = apart(*s, *root), c = apart(*root, p); Vec3 way = target - *s; float l = length(way); if (l < 0.02f) return; Vec3 n = way * (1 / l); float r = std::max(std::abs(a - c) + 0.01f, std::min((a + c) * 0.999f, l)); target = *s + n * r; Vec3 side = (*root - *s) - n * dot(*root - *s, n); if (length(side) < 0.005f) { side = std::string(j.reach).find("Thigh") != std::string::npos ? Vec3{0, 1, 0} : Vec3{0, -1, 0}; side = side - n * dot(side, n); } side = unit(side);
    float along = (a * a + r * r - c * c) / (2 * r), out = std::sqrt(std::max(0.f, a * a - along * along)); Vec3 knee = *s + n * along + side * out; Quat first = swing(*root - *s, knee - *s); turnBones({{j.reach, first}, {j.turns, swing(iv::turn(first, p - *root), target - knee) * first}});
}
/// Rolls the limb of the last dot around itself.
void Town::twist(float by) { auto t = picked(); if (!joint || !t) return; auto q = posed(*t); if (!q || q->pose.empty()) return; int i = q->figure->thing->bones.find(joint->turns); Vec3 p = dotAt(*joint, *q); if (i < 0 || !std::isfinite(p.x)) return; Vec3 d = p - spot(q->pose[size_t(i)]); if (length(d) > 0.01f) { push(); turnBones({{joint->turns, around(unit(d), by)}}); } }
/// Turns bones by an amount given in the person's space and remembers them.
void Town::turnBones(const std::vector<std::pair<std::string, Quat>>& l) {
    auto i = std::find_if(things.begin(), things.end(), [&](auto& t) { return t.id == chosen; }); if (i == things.end()) return; auto p = posed(*i); if (!p) return; auto& b = p->figure->thing->bones; auto old = things; std::map<int, Quat> now; auto whole = [&](int k) { auto n = now.find(k); return n == now.end() ? turnOf(p->pose[size_t(k)]) : n->second; };
    for (auto& [n, r] : l) { int k = b.find(n); if (k < 0) continue; Quat q = unit(r * turnOf(p->pose[size_t(k)])); now[k] = q; int up = b.bones[size_t(k)].parent; i->limbs[n] = unit(up >= 0 ? back(whole(up)) * q : q); } record(old); changes++;
}
void Town::resetPose() { edit([](Added& t) { t.limbs.clear(); }); joint = nullptr; }

// Scenes ------------------------------------------------------------------------------
/// Starts a scene from what is in the city now, or opens a saved one.
void Town::open(std::optional<Story> s, const std::set<std::string>& taken) {
    if (story) closeStory(); if (walking) walk(false); before = present(); chosen.clear(); mark.clear(); note.clear(); drawing = posing = false; joint = nullptr; sent.clear(); roams.clear(); past.clear();
    if (s) { story = std::move(s); things = story->things; hour = story->hour; if (story->eye) { eye = *story->eye; yaw = story->yaw; pitch = story->pitch; } } else { Story n; n.id = newId(); n.things = *before; n.hour = hour; n.episode = episode; int i = 1; while (taken.count("scene " + std::to_string(i))) i++; n.title = "scene " + std::to_string(i); things = n.things; story = n; } seek(0); changes++;
}
void Town::closeStory() { if (!story) return; playing = through = posing = false; story.reset(); mark.clear(); chosen.clear(); joint = nullptr; things = before.value_or(std::vector<Added>{}); before.reset(); past.clear(); roams.clear(); fov = 55; sendAll(); changes++; }
Story Town::written() const { Story s = *story; s.things = things; s.hour = hour; s.episode = episode; s.eye = eye; s.yaw = yaw; s.pitch = pitch; return s; }
void Town::seek(double t) { if (!story) return; time = std::clamp(t, 0., story->length); through = !story->shots.empty(); settleStory(); }
/// Puts everyone where they are at this moment, ready to be moved.
void Town::settleStory() { if (!story) return; for (auto& t : things) { auto k = story->keys.find(t.id); if (k == story->keys.end() || k->second.empty()) continue; auto s = story->state(t, time); auto* a = &k->second.front(); for (auto& q : k->second) if (q.time <= time) a = &q; t.at = s.at; t.turn = s.turn; t.act = a->act; t.limbs.clear(); for (auto& [n, q] : s.limbs) if (q.second > 0.5f) t.limbs[n] = q.first; } }
void Town::play() { if (!story) return; if (playing) { playing = false; settleStory(); return; } if (time >= story->length - 0.05) time = 0; posing = false; joint = nullptr; through = !story->shots.empty(); playing = true; }
void Town::change(const std::function<void(Story&)>& go) { if (!story) return; if (playing) play(); push(); go(*story); time = std::min(time, story->length); settleStory(); changes++; }
void Town::keyHere() { auto t = picked(); if (!t) return; auto a = *t; change([&](Story& s) { s.put(Story::Key{"", time, a.at, a.turn, a.act, a.limbs}, a.id); }); }
void Town::shoot() { change([&](Story& s) { s.put(Story::Shot{"", time, eye, yaw, pitch, fov}); }); if (story) for (auto& s : story->shots) if (std::abs(s.time - time) < Story::close) mark = s.id; through = true; }
void Town::sayHere() { auto id = newId(); change([&](Story& s) { s.lines.push_back({id, time, 3, "new line"}); std::stable_sort(s.lines.begin(), s.lines.end(), [](auto& a, auto& b) { return a.time < b.time; }); }); mark = id; }
void Town::cueHere(const std::string& sound, const std::string& title, double length, float volume, const std::string& who, bool said, bool speech) {
    if (!story) return; auto id = newId(); double t = std::min(time, std::max(0., story->length - 0.2)); change([&](Story& s) { s.cues.push_back({id, t, length, sound, title, volume, who}); std::stable_sort(s.cues.begin(), s.cues.end(), [](auto& a, auto& b) { return a.time < b.time; }); if (speech) s.length = std::min(600., std::max(s.length, std::ceil(t + length))); if (said) { s.lines.push_back({newId(), t, std::max(1., length + 0.2), title}); std::stable_sort(s.lines.begin(), s.lines.end(), [](auto& a, auto& b) { return a.time < b.time; }); } }); mark = id;
}
void Town::dropMark() { if (mark.empty()) return; auto m = mark; change([&](Story& s) { s.remove(m); }); mark.clear(); }
void Town::slide(const std::string& id, double t) { if (!story) return; story->move(id, t); time = std::clamp(t, 0., story->length); settleStory(); changes++; }
std::optional<Motion> Town::movement() const {
    auto t = picked(); if (!t || t->kind != Made::person) return {}; auto f = figure(lookOf(*t)); if (!f || f->thing->bones.bones.empty()) return {}; auto& b = f->thing->bones; if (!story) { auto p = posed(*t); if (!p || p->pose.empty()) return {}; return Motion(b, {p->pose, p->pose}, 30); } auto& me = const_cast<Town&>(*this); double was = time; auto s = story->state(*t, 0); auto start = undo(iv::place(s.at, around({0, 0, 1}, s.turn))); std::vector<std::vector<Matrix>> l; for (int i = 0; i <= int(story->length * 30); i++) { me.time = i / 30.; auto p = acting(*t, *f); if (p.pose.empty()) break; auto m = start * p.world; for (auto& x : p.pose) x = m * x; l.push_back(std::move(p.pose)); } me.time = was; if (l.size() < 2) return {}; return Motion(b, l, 30);
}
} // namespace iv
