#include "town.h"
#include "angles.h"
#include "more.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace iv {

// Rails ------------------------------------------------------------------------------
std::optional<Rails::Track> Rails::Track::read(const std::string& text, bool loop) {
    Track t; t.loop = loop; std::istringstream in(text); std::string l; std::getline(in, l); while (std::getline(in, l)) { std::istringstream w(l); Vec3 p; std::string stop; if (!(w >> p.x >> p.y >> p.z >> stop)) continue; float d = t.points.empty() ? 0 : apart(t.points.back(), p); if (!t.points.empty() && d < 0.01f) continue; t.along.push_back(t.length() + d); t.points.push_back(p); if (stop != "0") t.stops.push_back(t.length()); }
    if (t.points.size() < 4) return {}; if (float d = apart(t.points[0], t.points.back()); loop && d > 0.01f) { t.along.push_back(t.length() + d); t.points.push_back(t.points[0]); } return t;
}
float Rails::Track::wrap(float s) const { if (!loop) return std::clamp(s, 0.f, length()); float r = std::fmod(s, length()); return r < 0 ? r + length() : r; }
Vec3 Rails::Track::at(float s) const { s = wrap(s); size_t b = size_t(std::upper_bound(along.begin(), along.end(), s) - along.begin()); b = std::clamp<size_t>(b, 1, along.size() - 1); return points[b - 1] + (points[b] - points[b - 1]) * ((s - along[b - 1]) / std::max(0.001f, along[b] - along[b - 1])); }
/// A car stands on two points of the rail, so it follows bends and slopes by itself.
Rails::Car Rails::Track::car(float s, float h) const { Vec3 a = at(s + h), b = at(s - h), d = a - b; return {(a + b) * 0.5f, yawOf(d), std::atan2(d.z, std::max(0.01f, level(d)))}; }
std::pair<float, float> Rails::Track::nearest(Vec3 p) const { std::pair<float, float> o{0, INFINITY}; for (size_t i = 1; i < points.size(); i++) { Vec3 d = points[i] - points[i - 1]; float l = iv::length(d), t = std::clamp(dot(p - points[i - 1], d) / std::max(0.001f, l * l), 0.f, 1.f), q = apart(p, points[i - 1] + d * t); if (q < o.second) o = {along[i - 1] + l * t, q}; } return o; }
float Rails::Track::ahead(float s) const { float o = INFINITY; for (float x : stops) if (float d = wrap(x - s); d > 0.05f) o = std::min(o, d); return o; }
/// Trains spread evenly over the lines.
std::vector<Rails::Train> Rails::timetable() const { std::vector<Train> o; for (int i = 0; i < int(tracks.size()); i++) { auto& t = tracks[size_t(i)]; if (!t.loop) { o.push_back({i, 1, i % 2 ? t.length() : 0, 0, 0, i % 2 == 1}); continue; } int n = std::max(2, int(t.length() / 1500)); for (int k = 0; k < n; k++) o.push_back({i, 4, t.length() * (float(k) + 0.35f) / float(n)}); } return o; }
static void pull(Rails::Train& r, float left, float top, float force, float dt) { float want = std::min(top, std::isfinite(left) ? std::sqrt(2 * force * std::max(0.f, left)) + 0.2f : top); r.speed = std::max(0.f, r.speed + std::clamp(want - r.speed, -force * 1.6f * dt, force * dt)); }
void Rails::ride(Train& r, const Track& t, float dt, float room) {
    if (r.wait > 0) { r.wait -= dt; r.speed = 0; return; } float halt = r.clear > 0 ? INFINITY : t.ahead(r.s), was = r.speed; r.clear = std::max(0.f, r.clear - r.speed * dt); pull(r, std::max(0.f, std::min(halt, room)), 17, 1.2f, dt); float by = r.speed * dt; if (halt < std::max(0.5f, by)) { r.s = t.wrap(r.s + halt); r.speed = 0; r.wait = 11; r.clear = 30; } else r.s = t.wrap(r.s + (was + r.speed) / 2 * dt);
}
void Rails::step(std::vector<Train>& all, float dt) const {
    for (size_t i = 0; i < all.size(); i++) { auto& r = all[i]; auto& t = tracks[size_t(r.track)];
        if (!t.loop) { if (r.wait > 0) { r.wait -= dt; continue; } float left = r.back ? r.s : t.length() - r.s; pull(r, left, 6, 0.8f, dt); r.s += (r.back ? -1.f : 1.f) * r.speed * dt; if (left < 0.4f) { r.speed = 0; r.wait = 14; r.back = !r.back; r.s = std::clamp(r.s, 0.f, t.length()); } continue; }
        float room = INFINITY; for (size_t j = 0; j < all.size(); j++) if (j != i && all[j].track == r.track) room = std::min(room, t.wrap(all[j].s - r.s) - float(r.cars) * size - 30); ride(r, t, dt, room); }
}

// Looks and acts ---------------------------------------------------------------------
std::string Look::key() const { std::string k = std::string(1, kind) + "|" + episode + model + "|" + std::to_string(style); for (int p : paint) k += "," + std::to_string(p); return k; }
const std::vector<Act>& Act::all() { static const std::vector<Act> l{{"stand", "move_m@generic", "idle", "move_f@generic", "idle"}, {"walk", "move_m@generic", "walk", "move_f@generic", "walk"}, {"run", "move_m@generic", "run", "move_f@generic", "run"}, {"dance", "amb@dance_maleidl_a", "loop_a", "amb@dance_femidl_a", "loop_a"}, {"phone", "amb@phone_m_a", "idle_quick_call", "amb@phone_f", "idle_quick_call"}, {"text", "amb@phone_m_a", "stand_text", "amb@phone_f", "stand_text"}, {"smoke", "amb@smoking", "stand_smoke", "amb@smoking", "stand_smoke"}, {"lean", "amb@lean_idles", "lean_idle_a", "amb@lean_idles", "lean_idle_a"}, {"sit", "amb@beg_sitting", "beggar_sit", "amb@beg_sitting", "beggar_sit"}, {"cheer", "gestures@male", "we_can_do_it", "gestures@male", "we_can_do_it"}}; return l; }
bool Act::her(const std::string& m) { auto n = lower(m); if (!n.compare(0, 2, "f_") || n.find("_f_") != std::string::npos) return true; for (std::string s : {"ig_mallorie", "ig_michelle", "ig_kate_mc", "ig_gracie", "ig_alex", "ig_ilyena"}) if (!n.compare(0, s.size(), s)) return true; return false; }

static Figure build(Depot& d, const Look& l, bool simple) {
    Figure f; if (l.kind == 'o') { auto& w = d.world(l.episode); auto o = w.objects.find(joaat(l.model)); f.thing = o == w.objects.end() ? d.get(l.model, l.episode) : d.get(o->second, l.episode); }
    else { std::vector<Wear> wear; if (int n = l.style; l.kind == 'p' && n && l.model != "player") wear = {{0, n % 2, n / 2 % 3}, {1, n / 3 % 3, n / 5 % 3}, {2, n / 7 % 3, n / 11 % 3}}; if (l.kind == 'p' && l.model == "player") wear = d.worn(l.episode); f.thing = d.get(l.model, l.episode, wear, l.paint, {}, simple ? 1 : 0); }
    auto& t = *f.thing; if (t.empty()) return f; auto& b = t.bones.bones; f.size = t.box.high - t.box.low; for (int i = 0; i < int(b.size()); i++) { auto n = lower(b[size_t(i)].name); if (!n.compare(0, 5, "wheel")) f.wheels.push_back(i); else if (!n.compare(0, 6, "forks_")) f.forks.push_back(i); else if (n == "seat_dside_f") f.seat = i; else if (n == "seat_f") f.saddle = i; else if (n == "rudder") f.boat = true; if (n.find("_rotor") != std::string::npos) f.bladed = true; }
    // A car stands on its wheels, everything else on its lowest solid point.
    float low = INFINITY; bool rolls = false; if (l.kind == 'c') for (auto& m : t.meshes) if (std::find(f.wheels.begin(), f.wheels.end(), m.bone) != f.wheels.end() && !m.skinned) { rolls = true; for (auto& v : m.vertices) low = std::min(low, v.at.z); }
    if (!rolls) for (auto& m : t.meshes) if (m.material.bucket != 1 || l.kind == 'o') for (auto& v : m.vertices) low = std::min(low, v.at.z); f.foot = std::isfinite(low) ? low : 0; if (f.boat && l.kind == 'c') f.foot *= 0.15f; return f;
}

// Threads ----------------------------------------------------------------------------
void Town::work(std::function<void()> f) const { { std::lock_guard g(lock); jobs.push_back(std::move(f)); busy++; } bell.notify_one(); }
void Town::hands() { for (;;) { std::function<void()> f; { std::unique_lock g(lock); bell.wait(g, [&] { return stop || !jobs.empty(); }); if (stop) return; f = std::move(jobs.front()); jobs.pop_front(); } try { f(); } catch (const std::exception& e) { std::lock_guard g(lock); fresh.wrong = e.what(); } std::lock_guard g(lock); busy--; } }
const Figure* Town::figure(const Look& l, bool simple) const {
    auto k = l.key(), s = k + "~"; std::lock_guard g(lock); if (auto i = figures.find(simple ? s : k); i != figures.end()) return i->second.get();
    if (auto& q = simple ? s : k; asked.insert(q).second) { jobs.push_back([this, l, simple, q] { auto f = std::make_shared<Figure>(build(depot, l, simple)); if (hooks.thing && !f->thing->empty()) hooks.thing(f->thing); std::lock_guard g2(lock); if (asked.count(q)) figures[q] = f; }); busy++; bell.notify_one(); }
    // The other version will do until this one is there.
    auto i = figures.find(simple ? k : s); return i == figures.end() ? nullptr : i->second.get();
}
void Town::letGo(const Look& l) { for (auto& t : things) if (lookOf(t).key() == l.key()) return; std::lock_guard g(lock); for (auto k : {l.key(), l.key() + "~"}) { figures.erase(k); asked.erase(k); } }
const Clip* Town::clip(const Look& who, const std::string& act) const { if (auto i = act.rfind('/'); i != std::string::npos) return clip(act.substr(0, i), act.substr(i + 1)); for (auto& a : Act::all()) if (act == a.id) return Act::her(who.model) ? clip(a.herFile, a.herClip) : clip(a.file, a.clip); return nullptr; }
const Clip* Town::clip(const std::string& file, const std::string& name) const {
    auto k = file + "/" + name; std::lock_guard g(lock); if (auto i = clips.find(k); i != clips.end()) return i->second.get();
    if (asked.insert("clip " + k).second) { jobs.push_front([this, k, file, name] { std::shared_ptr<const Clip> c; if (auto f = depot.lib.find(file + ".wad", episode)) for (auto& x : Clip::open(f->load())) if (lower(x.name) == name) c = std::make_shared<Clip>(x); std::lock_guard g2(lock); clips[k] = c; }); busy++; bell.notify_one(); } return nullptr;
}

Town::Town(Depot& d, const std::string& e, Hooks h, uint32_t seed) : depot(d), episode(e), hooks(std::move(h)), dice(seed) {
    streets = Roads(Roads::files(d.lib, e)); sea_ = Roads(Roads::files(d.lib, e), true); people = Population(d.loose("common/data/popcycle.dat"), d.loose("common/data/pedgrp.dat"), d.loose("common/data/cargrp.dat"));
    std::map<uint32_t, std::string> words; for (auto& i : d.lib.items) if (!i.entry && lower(i.name) == "common/text/american.gxt") if (auto w = Words::open(i.load())) for (auto& t : w->tables) for (auto& l : t.lines) words.emplace(l.key, l.text); zones_ = iv::zones(d.loose("common/data/info.zon"), [&](const std::string& s) { auto i = words.find(joaat(s)); return i == words.end() ? std::string() : i->second; });
    for (std::string x : {"", "TLAD/", "TBoGT/"}) { std::istringstream in(lower(d.loose(x + "common/data/vehicles.ide"))); for (std::string l; std::getline(in, l);) { std::vector<std::string> w; std::istringstream q(l); for (std::string s; std::getline(q, s, ',');) { size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r"); w.push_back(a == std::string::npos ? "" : s.substr(a, b - a + 1)); } if (w.size() < 6) continue; static const std::map<std::string, Sort> all{{"car", Sort::car}, {"bike", Sort::bike}, {"boat", Sort::boat}, {"train", Sort::train}, {"heli", Sort::heli}, {"plane", Sort::plane}}; auto s = all.find(w[2]); if (s == all.end()) continue; kinds.emplace(w[0], Kind{s->second, w[5]}); if ((s->second == Sort::car || s->second == Sort::bike) && (x.empty() || x == e)) models[joaat(w[0])] = w[0]; } }
    for (std::string n : {"TracksBronx", "TracksBronx2", "TracksQueens", "TracksQueens2"}) if (auto t = Rails::Track::read(d.loose("common/data/paths/" + n + ".dat"), true)) rails.tracks.push_back(*t); for (std::string n : {"CableCar_northern", "CableCar_southern"}) if (auto t = Rails::Track::read(d.loose("common/data/paths/" + n + ".dat"), false)) rails.tracks.push_back(*t); trains = rails.timetable();
    cycle = d.cycle(e); Play::sea = d.sea; if (auto l = farStreets(d.loose("pc/data/paths/distantlights.dat")); !l.empty()) distant = std::make_shared<const std::vector<Four>>(std::move(l)); for (int i = 0; i < 3; i++) crew.emplace_back([this] { hands(); }); for (auto& a : Act::all()) { clip(a.file, a.clip); clip(a.herFile, a.herClip); }
}
void Town::living(const std::string& light, const std::string& busy) { if (auto c = TimeCycle::read(light)) cycle = c; if (busy.empty()) return; Population p(busy, "", ""); p.people = std::move(people.people); p.cars = std::move(people.cars); people = std::move(p); mix = people.mix(where(), hour); lived = true; }
Town::~Town() { stop = true; { std::lock_guard g(lock); jobs.clear(); } bell.notify_all(); for (auto& t : crew) t.join(); }

// The camera -------------------------------------------------------------------------
View Town::view() const { return {eye, around({0, 0, 1}, yaw) * around({1, 0, 0}, pitch), fov}; }
void Town::turn(float dx, float dy) { yaw -= dx * 0.004f; pitch = std::clamp(pitch - dy * 0.004f, -1.55f, 1.55f); }
void Town::walk(bool on) { walking = on; fall = 0; keys = {}; if (on) drop(); }
void Town::jump() { if (walking && fall == 0) fall = 4.6f; }
void Town::drop() { if (!floor || std::max(std::abs(eye.x - floor->middle.x), std::abs(eye.y - floor->middle.y)) > Ground::reach - 6) { dropWanted = true; return; } auto z = floor->below(eye + Vec3{0, 0, 1}); if (!z) z = floor->below(eye + Vec3{0, 0, 300}, 600); if (z) eye.z = std::max(*z, -0.5f) + 1.7f; }
void Town::go(float x, float y) { float z = 10, best = INFINITY; for (int n : streets.around({x, y, 20}, 160)) { auto& q = streets.nodes[size_t(n)]; float d = level(q.at - Vec3{x, y, 0}); if (q.count && d < best) { best = d; z = q.at.z; } } eye = {x, y, std::max(z, 0.f) + (walking ? 3 : 40)}; pitch = walking ? 0 : -0.35f; keys = {}; if (walking) dropWanted = true; loadedAt.reset(); empty(); }
void Town::onFoot(float dt) {
    if (!floor) return; Vec3 f = heading(yaw), r = Roads::right(f), w = f * float(keys.ahead - keys.back) + r * float(keys.right - keys.left); auto& g = *floor;
    if (float n = length(w); n > 0) { Vec3 d = w * (1 / n), by = d * (3.4f * (keys.fast ? 4 : 1) * dt); float l = length(by); auto open = [&](Vec3 q) { for (float z : {-0.9f, -0.1f}) if (g.hit(eye + Vec3{0, 0, z}, q, l + 0.35f)) return false; return true; }; if (open(d)) eye = eye + by; else for (Vec3 a : {Vec3{d.x > 0 ? 1.f : -1.f, 0, 0}, Vec3{0, d.y > 0 ? 1.f : -1.f, 0}}) if (float k = dot(by, a); k > 0.0001f && open(a)) { eye = eye + a * k; break; } }
    auto z = g.below(eye + Vec3{0, 0, -0.7f}, 60); auto wet = water(eye); float low = std::max(z.value_or(-INFINITY), wet ? *wet - 0.6f : -INFINITY) + 1.7f; if (!std::isfinite(low)) return;
    if (fall != 0 || eye.z > low + 0.55f) { fall -= 9.8f * dt; eye.z += fall * dt; if (eye.z <= low) { eye.z = low; fall = 0; } } else eye.z += (low - eye.z) * soon(dt * 14);
}
std::optional<float> Town::water(Vec3 p) const { if (!Play::sea) return {}; auto& w = *Play::sea; for (size_t i = 0; i + 5 < w.size(); i += 6) { auto &a = w[i], &b = w[i + 5]; if (p.x >= std::min(a[0], b[0]) && p.x <= std::max(a[0], b[0]) && p.y >= std::min(a[1], b[1]) && p.y <= std::max(a[1], b[1])) return a[2]; } return {}; }

// The city around the camera ---------------------------------------------------------
void Town::stream() {
    { std::lock_guard g(lock); if (!fresh.wrong.empty()) { trouble = fresh.wrong; fresh.wrong.clear(); } if (fresh.ready) { fresh.ready = false; loading = false; auto old = place; place = fresh.place; bool moved = fresh.floor != floor; floor = fresh.floor; parkedAt.reset(); loadedAt = fresh.at; if (moved) floorAt = fresh.at; if (fresh.version != version) { loadedAt.reset(); floorAt.reset(); } else if (!holding) { ghost = false; if (settling) dropBrick(); } fresh.place.reset(); fresh.floor.reset(); if (old && hooks.gone) hooks.gone(*old); old.reset();
        // What was only in the old place can go.
        jobs.push_back([this] { if (hooks.tidy) hooks.tidy(); else depot.tidy(); }); busy++; bell.notify_one(); } }
    if (dropWanted && floor && apart(floor->middle, eye) < 60) { dropWanted = false; drop(); } if (loading || (loadedAt && apart(*loadedAt, eye) < 28)) return;
    loading = true; Vec3 e = eye; auto old = floor; bool again = !floor || !floorAt || apart(*floorAt, e) > 60; { std::lock_guard g(lock); jobs.push_front([this, e, old, again, c = shown, v = version] { try { auto p = std::make_shared<Place>(placeAround(depot, episode, {e}, 240, 2600, {}, &stop, nullptr, c.get())); if (stop) return; auto f = again ? std::make_shared<const Ground>(p->things, e) : old; if (hooks.place) hooks.place(*p); std::lock_guard g2(lock); fresh.place = p; fresh.floor = f; fresh.at = e; fresh.version = v; fresh.ready = true; } catch (const std::exception& x) { std::lock_guard g2(lock); fresh.wrong = x.what(); fresh.place = std::make_shared<Place>(); fresh.floor = old; fresh.at = e; fresh.version = v; fresh.ready = true; } }); busy++; } bell.notify_one();
}
bool Town::settled() { std::lock_guard g(lock); return !loading && !busy && !fresh.ready && loadedAt && apart(*loadedAt, eye) < 28; }
const std::vector<Standing>& Town::city(double) const { static const std::vector<Standing> none; return place ? place->things : none; }
const LampGrid* Town::lamps(double) const { return place ? &place->lamps : nullptr; }

Cloud Town::effects(double, const View& v, Weather w, float dt) const {
    std::vector<Speck> specks; for (auto i = burning.begin(); i != burning.end();) i = std::any_of(things.begin(), things.end(), [&](auto& t) { return t.id == i->first; }) ? std::next(i) : burning.erase(i);
    for (auto& t : things) { if (t.kind != Added::Kind::effect) continue; Vec3 at = t.at; float turned = t.turn; if (story) { auto s = story->state(t, time); at = s.at; turned = s.turn; } if (apart(at, v.eye) > 260) { burning.erase(t.id); continue; } auto m = iv::place(at, around({0, 0, 1}, turned)); auto& b = burning[t.id]; if (!b.second || b.first != t.episode + t.model) { auto e = depot.effects().find(t.model, t.episode); b = {t.episode + t.model, e ? std::make_unique<Playing>(e, m, uint32_t(dice()), true) : nullptr}; } if (!b.second) continue; b.second->world = m; b.second->step(std::min(dt, 0.1f)); b.second->show(v.eye, specks); }
    fell += dt; std::vector<Dot> drops; if (floor && apart(floor->middle, v.eye) < 140) { auto g = floor; drops = rain.dots(v.eye, fell, w, [&](Vec3 p) { return g->below(p, 200); }, g.get()); } return cloud(std::move(specks), drops); }

// Who and what -----------------------------------------------------------------------
Town::Sort Town::sort(const std::string& m) const { auto i = kinds.find(lower(m)); return i == kinds.end() ? Sort::car : i->second.sort; }
void Town::empty() { cars.clear(); boats.clear(); air.clear(); nextAir = 4; walkers.clear(); parked.clear(); parkedAt.reset(); filled = false; }
template <class T> static const T& any(Dice& d, const std::vector<T>& l) { return l[size_t(pick(d, int(l.size())))]; }
Look Town::newCar(bool still) {
    if (carPool.size() >= 26 && pick(dice, 12)) { std::vector<const Look*> l; for (auto& c : carPool) if (sort(c.model) == Sort::car || (!still && !pick(dice, 3))) l.push_back(&c); if (!l.empty()) return *any(dice, l); }
    static const std::vector<std::string> bikes{"faggio", "sanchez", "pcj", "nrg900", "zombieb", "bobber", "hellfury"}; auto n = !pick(dice, 9) ? "taxi" : !pick(dice, 16) ? "police" : Population::choose(mix, people.cars, dice); if (!still && (!pick(dice, 18) || (carPool.size() == 9 && std::none_of(carPool.begin(), carPool.end(), [&](auto& c) { return sort(c.model) == Sort::bike; })))) n = any(dice, bikes); if (!models.count(joaat(n)) || (still && sort(n) != Sort::car)) n = "admiral";
    Look l{'c', n, episode, {}, 0}; if (n != "taxi" && n != "police") { int a = pick(dice, int(std::max<size_t>(1, depot.colors.size()))); l.paint = {a, pick(dice, 2) ? a : pick(dice, int(std::max<size_t>(1, depot.colors.size())))}; } carPool.push_back(l);
    if (carPool.size() > 34) for (size_t i = 0; i < carPool.size() - 1; i++) { auto k = carPool[i].key(); if (std::any_of(cars.begin(), cars.end(), [&](auto& c) { return c.look.key() == k; }) || std::any_of(parked.begin(), parked.end(), [&](auto& c) { return c.look.key() == k; })) continue; letGo(carPool[i]); carPool.erase(carPool.begin() + ptrdiff_t(i)); break; } return l;
}
std::optional<Look> Town::newPerson() {
    if (mix.groups.empty()) mix = people.mix(where(), hour);
    auto old = [&]() -> std::optional<Look> { if (pedPool.empty()) return {}; return any(dice, pedPool); }; if (pedPool.size() >= 18 && pick(dice, 7)) return old(); auto n = Population::choose(mix, people.people, dice); if (n.empty() || !depot.lib.find(n + ".wdd", "")) return old(); Look l{'p', n, episode, {}, pick(dice, 10000)}; pedPool.push_back(l);
    if (pedPool.size() > 24) for (size_t i = 0; i < pedPool.size() - 1; i++) { auto k = pedPool[i].key(); auto drives = [&](auto& c) { return c.driver && c.driver->key() == k; }; if (std::any_of(walkers.begin(), walkers.end(), [&](auto& w) { return w.look.key() == k; }) || std::any_of(cars.begin(), cars.end(), drives) || std::any_of(air.begin(), air.end(), drives) || std::any_of(boats.begin(), boats.end(), drives) || std::any_of(sent.begin(), sent.end(), [&](auto& q) { return drives(q.second); })) continue; letGo(pedPool[i]); pedPool.erase(pedPool.begin() + ptrdiff_t(i)); break; } return l;
}

// Cars -------------------------------------------------------------------------------
void Town::grow(Car& c) {
    auto& r = c.sort == Sort::boat ? sea_ : streets; if (c.link < 0) return;
    while (int(c.ways.size()) - c.i < 7 && c.link >= 0) { int n = r.next(c.link, dice); if (n < 0) { c.link = -1; return; } int k = r.lane(c.link, c.lane, n); float t = r.corner(c.link, n); auto& l = r.links[size_t(c.link)];
        // The street before was laid without knowing the turn, so shorten its end now.
        if (t > 1.5f && int(c.ways.size()) > c.i) { Vec3 d = r.along(c.link), a = r.nodes[size_t(l.from)].at; float s = dot(c.ways.back().at - a, d), to = std::max(l.length * 0.55f, l.length - t); if (s > to) c.ways.back().at = c.ways.back().at - d * (s - to); }
        for (auto& w : r.points(n, k, 0, t, 0)) c.ways.push_back(w); c.link = n; c.lane = k; }
    if (c.i > 12) { c.ways.erase(c.ways.begin(), c.ways.begin() + (c.i - 4)); c.i = 4; }
}
std::optional<Town::Car> Town::start(const Look& t, int link, int lane, float s) {
    auto k = sort(t.model); auto& r = k == Sort::boat ? sea_ : streets; auto w = r.points(link, lane, s, 0, 0); if (w.size() < 2) return {}; if (apart(w[0].at, w[1].at) < 0.5f) w.erase(w.begin() + 1); Car c; c.look = t; c.at = w[0].at; c.yaw = yawOf(r.along(link)); c.ways = w; c.link = link; c.lane = lane; c.sort = k; c.id = ++ids; c.top = k == Sort::boat ? between(dice, 7, 13) : between(dice, 10.5f, 14); if (t.model == "tuga" || t.model == "reefer" || t.model == "marquis") c.top *= 0.55f; grow(c); if (c.ways.size() < 3) return {}; return c;
}
/// Where the car will be a little further on.
Vec3 Town::ahead(const Car& c, float d) const {
    if (c.i >= int(c.ways.size())) return c.at + heading(c.yaw) * d; Vec3 p = c.at, a = c.ways[size_t(c.i - 1)].at, b = c.ways[size_t(c.i)].at; float l = apart(a, b); if (l > 0.01f) p = a + (b - a) * std::clamp(dot(c.at - a, b - a) / (l * l), 0.f, 1.f); for (size_t i = size_t(c.i), n = 0; i < c.ways.size() && n < 400; n++) { Vec3 q = c.ways[i].at; float s = apart(p, q); if (s >= d) return p + (q - p) * (d / std::max(s, 0.001f)); d -= s; p = q; if (++i == c.ways.size() && c.loop) i = 0; } return p;
}
void Town::drive(Car& c, float dt, const std::vector<Other>& others) {
    auto reached = [&] { Vec3 a = c.ways[size_t(c.i - 1)].at, d = c.ways[size_t(c.i)].at - a; float l = d.x * d.x + d.y * d.y; return l < 0.05f || (d.x * (c.at.x - a.x) + d.y * (c.at.y - a.y)) / l >= 1; }; for (int n = 0; c.i < int(c.ways.size()) && n < 400 && reached(); n++) if (++c.i == int(c.ways.size()) && c.loop) c.i = 1;
    if (c.i >= int(c.ways.size())) { c.done = true; c.speed = std::max(0.f, c.speed - 7 * dt); c.at = c.at + heading(c.yaw) * (c.speed * dt); settle(c, dt); return; }
    Vec3 f = heading(c.yaw), aim = ahead(c, 3.4f + c.speed * 0.42f) - c.at; aim.z = 0; float bend = half(yawOf(aim) - c.yaw), top = c.yields ? 1.5f : c.top;
    // Slow down for what the road does next, then for lights and for whoever is in the way.
    for (float k : {7.f, 13.f, 20.f}) { Vec3 d = ahead(c, k + 3) - ahead(c, k); float l = level(d); if (l > 0.1f) if (float t = (d.x * f.x + d.y * f.y) / l; t < 0.95f) top = std::min(top, std::max(4.2f, 5 + (t + 0.2f) * 5) + (k - 7) * 0.35f); } if (std::abs(bend) > 0.35f) top = std::min(top, std::max(3.f, 8 - std::abs(bend) * 5));
    float halt = INFINITY, gone = apart(c.at, c.ways[size_t(c.i)].at); for (int i = c.i; i < std::min(int(c.ways.size()), c.i + 4); i++) { if (i > c.i) gone += apart(c.ways[size_t(i - 1)].at, c.ways[size_t(i)].at); if (gone > 32) break; auto& w = c.ways[size_t(i)]; if (w.light) { int k = signal(w.light, clock); if (k == 0 || (k == 1 && gone > 9)) { halt = std::min(halt, gone - 1.5f); break; } } } float red = halt;
    // Someone who has waited too long squeezes past crossing cars, but never through the queue in front.
    { std::vector<std::pair<float, Vec3>> path; for (float s = 3; s <= 5 + c.speed * 1.7f; s += 1.6f) path.push_back({s, ahead(c, s)}); for (auto& o : others) { Vec3 d = o.at - c.at; if (dot(d, d) >= 1600 || std::abs(d.z) >= 3 || dot(d, f) <= 0) continue; if (c.push > 0 && (dot(o.going, o.going) < 1e-9f || dot(unit(o.going), f) < 0.6f)) continue; for (auto& [s, q] : path) if (level(q - o.at) < o.wide + 1.15f) { /* follow someone going the same way instead of stopping */ halt = std::min(halt, s - 3.2f - o.wide + std::max(0.f, dot(o.going, f)) * 1.3f); break; } } } if (c.push > 0) c.push -= dt;
    if (!c.loop && c.link < 0) { float left = apart(c.at, c.ways[size_t(c.i)].at); for (size_t i = size_t(c.i) + 1; i < c.ways.size() && left < 40; i++) left += apart(c.ways[i - 1].at, c.ways[i].at); halt = std::min(halt, left); }
    float want = std::min(top, std::isfinite(halt) ? std::sqrt(2 * 3.8f * std::max(0.f, halt - 0.6f)) : top); c.braking += ((want < c.speed - 0.3f || want < 0.1f ? 1.f : 0.f) - c.braking) * soon(dt * 8); c.speed += std::max(-9 * dt, std::min(3.1f * dt, want - c.speed)); if (c.speed < 0.05f && want < 0.1f) c.speed = 0;
    // Two cars waiting for each other: one of them goes after a while.
    bool held = c.speed < 0.3f && red > 40; c.stood = held ? c.stood + dt : std::max(0.f, c.stood - dt * 2); if (held) { c.waited += dt; if (c.waited > 7) { c.push = 2.5f; c.waited = between(dice, -4, 0); } } else c.waited = std::min(c.waited, 0.f);
    float reach = std::max(3.f, length(aim)), most = c.sort == Sort::boat ? 0.055f : 0.2f, curve = std::clamp(2 * std::sin(std::clamp(bend, -1.5f, 1.5f)) / reach, -most, most); c.steer += (std::clamp(std::atan(curve * 2.7f), -0.6f, 0.6f) - c.steer) * soon(dt * 9);
    if (c.sort == Sort::bike || c.sort == Sort::boat) { float lean = c.sort == Sort::bike ? -std::atan(c.speed * c.speed * curve / 9.8f) : -c.speed * curve * 0.3f; c.roll += (std::clamp(lean, -0.7f, 0.7f) - c.roll) * soon(dt * 4); } c.yaw += c.speed * curve * dt; c.at = c.at + heading(c.yaw) * (c.speed * dt); settle(c, dt);
    // Where the ground isn't loaded, the street's own height has to do.
    Vec3 a = c.ways[size_t(std::max(0, c.i - 1))].at, b = c.ways[size_t(std::min(c.i, int(c.ways.size()) - 1))].at; float l = apart(a, b), z = l > 0.01f ? a.z + (b.z - a.z) * std::clamp(dot(c.at - a, b - a) / (l * l), 0.f, 1.f) : b.z; if (c.sort != Sort::boat && !under(c.at)) c.at.z += (z - c.at.z) * soon(dt * 5);
}
std::optional<float> Town::under(Vec3 p) const { if (!floor || std::max(std::abs(p.x - floor->middle.x), std::abs(p.y - floor->middle.y)) >= Ground::reach - 6) return {}; return floor->below(p + Vec3{0, 0, 1.3f}, 4); }
/// Puts all four wheels on the road.
void Town::settle(Car& c, float dt) {
    if (c.sort == Sort::boat) { float t = float(clock) + float(c.id), up = c.speed / 13 * 0.055f; c.at.z = water(c.at).value_or(0) + std::sin(t * 1.3f) * 0.06f; c.pitch += (up + std::sin(t * 1.1f) * 0.012f - c.pitch) * soon(dt * 2); return; }
    c.spin = std::fmod(c.spin - c.speed * dt / 0.34f, 2 * pi); Vec3 f = heading(c.yaw), r = Roads::right(f); if (c.speed <= 0.01f && c.pitch != 0) return; auto a = under(c.at + f * 1.4f), b = under(c.at - f * 1.4f); if (!a || !b) return; float k = soon(dt * 11), mid = (*a + *b) / 2; if (std::abs(mid - c.at.z) < 1.2f) { c.at.z += (mid - c.at.z) * k; c.pitch += (std::atan2(*a - *b, 2.8f) - c.pitch) * k; } if (c.sort == Sort::car) { auto l = under(c.at - r * 0.8f), q = under(c.at + r * 0.8f); if (l && q && std::abs(*l - *q) < 0.5f) c.roll += (std::atan2(*l - *q, 1.6f) - c.roll) * k; }
}

// People -----------------------------------------------------------------------------
/// Finds the pavement beside a street by feeling for the kerb.
std::optional<float> Town::pavement(Vec3 from, Vec3 out) {
    if (!floor) return {}; auto& g = *floor; auto z = g.below(from + Vec3{0, 0, 2.5f}, 6); if (!z) return {}; float last = *z;
    for (float k = 1; k < 17; k += 0.5f) { Vec3 p = from + out * k; auto q = g.below({p.x, p.y, last + 1}, 3); if (!q) return {}; float up = *q - last; if (up > 0.06f && up < 0.45f) if (auto e = g.below(Vec3{p.x, p.y, *q + 1} + out * 1.4f, 2); e && std::abs(*e - *q) < 0.3f && !g.hit({p.x, p.y, *q + 0.9f}, out, 1.8f)) return k + between(dice, 0.7f, 1.6f); if (std::abs(up) > 0.7f) return {}; last = *q; } return {};
}
static std::tuple<Vec3, Vec3, float> path(const Roads& r, const Town::Walker& w) { Vec3 a = r.nodes[size_t(w.from)].at, d = r.nodes[size_t(w.to)].at - a; d.z = 0; float l = std::max(0.1f, length(d)); return {a, d * (1 / l), l}; }
void Town::onward(Walker& w) {
    auto& r = streets; auto [a0, d, l0] = path(r, w); auto& n = r.nodes[size_t(w.to)]; struct Go { int to, link; float turn, off; }; std::vector<Go> ways;
    // Mostly keep to this pavement and round the corner; now and then go straight over the road. Only where there is pavement to go to.
    for (int l = n.first; l < n.first + n.count; l++) { if (r.links[size_t(l)].to == w.from) continue; int end = r.links[size_t(l)].to, last = l; float len = r.links[size_t(l)].length;
        while (len < 18) { auto& e = r.nodes[size_t(end)]; int best = -1; float most = 0.85f; for (int q = e.first; q < e.first + e.count; q++) if (r.links[size_t(q)].to != r.links[size_t(last)].from) if (float s = dot(r.along(q), r.along(l)); s > most) { most = s; best = q; } if (best < 0) break; len += r.links[size_t(best)].length; end = r.links[size_t(best)].to; last = best; }
        Vec3 e = r.nodes[size_t(end)].at - n.at; e.z = 0; float size = length(e); if (size <= 3) continue; e = e * (1 / size); Vec3 at = Roads::right(e) * w.side; float mine = dot(w.at - n.at, at), s = std::min(size - 1, std::max(dot(w.at - n.at, e) + 4, 9.f)); auto k = pavement(n.at + (r.nodes[size_t(end)].at - n.at) * (s / size), at); if (!k || std::abs(*k - mine) >= 5) continue; float t = std::atan2(dot(e, Roads::right(d)), dot(e, d)); ways.push_back({end, l, w.side < 0 ? -t : t, *k}); }
    if (ways.empty()) { std::swap(w.from, w.to); w.side = -w.side; return; } auto round = std::max_element(ways.begin(), ways.end(), [](auto& a, auto& b) { return a.turn < b.turn; }), on = std::min_element(ways.begin(), ways.end(), [](auto& a, auto& b) { return std::abs(a.turn) < std::abs(b.turn); }); auto x = pick(dice, 10) < 7 ? *round : *on; w.from = w.to; w.to = x.to; w.link = x.link; w.want = x.off; w.off = dot(w.at - r.nodes[size_t(w.from)].at, Roads::right(std::get<1>(path(r, w))) * w.side);
}
bool Town::turning(const Walker& w) const { auto& n = streets.nodes[size_t(w.to)]; if (n.count < 3) return false; Vec3 d = std::get<1>(path(streets, w)); for (int l = n.first; l < n.first + n.count; l++) if (streets.links[size_t(l)].to != w.from && dot(streets.along(l), Roads::right(d)) * w.side > 0.6f) return true; return false; }
void Town::stroll(Walker& w, float dt) {
    auto c = clip(w.look, w.act); if (!c) return; auto end = c->vector(float(c->frames - 1), track::moverPosition); float speed = (end ? length(*end) : 1.4f) / std::max(0.3f, c->duration); w.off += std::clamp(w.want - w.off, -dt, dt); auto [a, d, l] = path(streets, w); float s = dot(w.at - a, d); if (s > l - 0.6f || (s > l - w.off && turning(w))) { onward(w); std::tie(a, d, l) = path(streets, w); s = dot(w.at - a, d); }
    Vec3 to = a + d * std::min(l, std::max(-w.off, s) + 2.6f) + Roads::right(d) * (w.side * w.off) - w.at; float by = half(yawOf(to) - w.yaw); w.yaw += std::clamp(by, -dt * 2.8f, dt * 2.8f); Vec3 f = heading(w.yaw);
    // Something in the way: sidestep to whichever side is open.
    if (clock > w.next) { w.next = clock + 0.35; if (floor && floor->hit(w.at + Vec3{0, 0, 0.8f}, f, 1.5f)) { Vec3 r = Roads::right(d) * w.side; w.stuck++; w.want += !floor->hit(w.at + Vec3{0, 0, 0.8f} + r * 0.9f, f, 1.6f) ? 0.9f : -0.9f; if (w.stuck > 5) { std::swap(w.from, w.to); w.side = -w.side; w.stuck = 0; } } else w.stuck = std::max(0, w.stuck - 1); }
    Vec3 n = w.at + f * (speed * dt * (std::abs(by) > 1 ? 0.35f : 1)); w.at.x = n.x; w.at.y = n.y; if (auto z = under(n)) w.at.z += (*z - w.at.z) * soon(dt * 10);
}

// Filling the streets ----------------------------------------------------------------
bool Town::inView(Vec3 p) const { Vec3 d = p - eye; float l = length(d); return l < 1 || dot(d, iv::turn(view().turn, {0, 1, 0})) / l > 0.55f; }
void Town::fill() {
    if (!floor || apart(floor->middle, eye) >= 70 || eye.z >= 160) return; auto& r = streets; auto& g = *floor; bool first = !filled; filled = true; mix = people.mix(where(), hour); size_t nCars = size_t(std::clamp(int(float(mix.cars) * 4.2f), lived ? 0 : 10, 84)), nPeople = size_t(std::clamp(mix.people * 14 / 10, lived ? 0 : 3, 44));
    cars.erase(std::remove_if(cars.begin(), cars.end(), [&](auto& c) { float d = apart(c.at, eye); return d > 185 || c.done || (c.stood > 14 && (!inView(c.at) || d > 90)) || c.stood > 40; }), cars.end()); walkers.erase(std::remove_if(walkers.begin(), walkers.end(), [&](auto& w) { float d = apart(w.at, eye); return d > 125 || (std::abs(w.at.z - eye.z) > 60 && d > 90); }), walkers.end());
    auto open = [](const Roads& q, int n) { std::vector<int> o; auto& k = q.nodes[size_t(n)]; for (int l = k.first; l < k.first + k.count; l++) if (q.links[size_t(l)].out > 0) o.push_back(l); return o; };
    if (cars.size() < nCars) { std::vector<int> close; for (int n : r.around(eye, first ? 150 : 165)) if (!open(r, n).empty()) close.push_back(n);
        // Streets close by, in view and with more lanes fill up first.
        auto worth = [&](int n) { Vec3 p = r.nodes[size_t(n)].at; int most = 0; for (int l : open(r, n)) most = std::max(most, r.links[size_t(l)].out); return apart(p, eye) * (inView(p) ? 0.55f : 1) - float(most) * 14; };
        for (int k = 0; k < (first ? 420 : 5) && cars.size() < nCars && !close.empty(); k++) { int n = any(dice, close); for (int q = 0; q < 2; q++) if (int m = any(dice, close); worth(m) < worth(n)) n = m; int l = any(dice, open(r, n)), lane = pick(dice, r.links[size_t(l)].out); float s = between(dice, 0, 0.8f) * r.links[size_t(l)].length; Vec3 p = r.nodes[size_t(n)].at + r.along(l) * s + Roads::right(r.along(l)) * r.side(l, lane); float d = apart(p, eye);
            if (d < 9 || (!first && (d < 45 || (d < 95 && inView(p)))) || std::abs(p.z - eye.z) > 80 || std::any_of(cars.begin(), cars.end(), [&](auto& c) { float q = apart(c.at, p); return q < 10 || (!first && c.speed < 0.5f && q < 26); })) continue;
            auto c = start(newCar(false), l, lane, s); if (!c) continue; c->speed = first ? 6 : 9; c->driver = newPerson(); if (auto z = under(c->at)) c->at.z = *z; cars.push_back(*c); } }
    if (walkers.size() < nPeople) { std::vector<int> close, idle; for (int n : r.around(eye, 105)) { auto& q = r.nodes[size_t(n)]; if (q.count) close.push_back(n); else if (first && !q.boat && apart(q.at, eye) < 90) idle.push_back(n); }
        for (int k = 0; k < (first ? 120 : 1) && walkers.size() < nPeople; k++) {
            if (!idle.empty() && walkers.size() < nPeople / 4 && pick(dice, 2)) { Vec3 p = r.nodes[size_t(any(dice, idle))].at; auto z = under(p); auto t = z && std::abs(*z - p.z) < 1 ? newPerson() : std::nullopt; if (t) { p.z = *z; if (std::any_of(walkers.begin(), walkers.end(), [&](auto& w) { return apart(w.at, p) < 1.2f; }) || r.lane(p, nullptr, 2.5f)) continue; Walker w; w.look = *t; w.at = p; w.yaw = between(dice, 0, 6.28f); w.act = std::vector<std::string>{"stand", "phone", "text", "smoke", "stand"}[size_t(pick(dice, 5))]; w.age = between(dice, 0, 20); walkers.push_back(w); continue; } }
            if (close.empty()) break; int n = any(dice, close); auto& q0 = r.nodes[size_t(n)]; int l = q0.first + pick(dice, q0.count); if (r.links[size_t(l)].length <= 6) continue; auto t = newPerson(); if (!t) continue; float side = pick(dice, 2) ? 1.f : -1.f; Vec3 d = r.along(l), q = q0.at + d * between(dice, 2, r.links[size_t(l)].length - 2); float e = apart(q, eye); if (!first && (e < 28 || (e < 75 && inView(q)))) continue;
            auto off = pavement(q, Roads::right(d) * side); if (!off) continue; Vec3 p = q + Roads::right(d) * (side * *off); auto z = g.below({p.x, p.y, q.z + 1.6f}, 3); if (!z) continue; p.z = *z; if (std::any_of(walkers.begin(), walkers.end(), [&](auto& w) { return apart(w.at, p) < 1; })) continue; bool run = !pick(dice, 18); Walker w; w.look = *t; w.at = p; w.yaw = yawOf(d); w.link = l; w.from = r.links[size_t(l)].from; w.to = r.links[size_t(l)].to; w.side = side; w.off = w.want = *off; w.act = run ? "run" : "walk"; if (!run) w.above = std::vector<std::string>{"", "", "", "", "", "phone", "text"}[size_t(pick(dice, 7))]; w.age = between(dice, 0, 20); walkers.push_back(w); } }
    // Cars parked at the kerb, in the game's own spaces.
    if (parkedAt && apart(*parkedAt, eye) <= 25) return; parkedAt = eye; auto old = std::move(parked); parked.clear(); std::vector<const Parking*> l; for (auto& p : depot.world(episode).parking) if (apart(p.at, eye) < 170) l.push_back(&p); std::sort(l.begin(), l.end(), [&](auto a, auto b) { return apart(a->at, eye) < apart(b->at, eye); }); if (l.size() > 84) l.resize(84);
    for (auto s : l) { auto o = std::find_if(old.begin(), old.end(), [&](auto& q) { return level(q.at - s->at) < 0.5f; }); if (o != old.end()) { parked.push_back(*o); continue; } if (int(std::abs(s->at.x) * 7 + std::abs(s->at.y) * 3) % 9 == 0) continue; bool own = s->model && s->model != 0xFFFFFFFF; auto m = models.find(s->model); if (own && m == models.end()) continue; if (r.lane(s->at, nullptr, 1.9f)) continue; Look t; if (own) t = {'c', m->second, episode, {}, 0}; else { std::vector<const Look*> q; for (auto& c : carPool) if (c.model != "taxi" && c.model != "police" && sort(c.model) == Sort::car) q.push_back(&c); t = q.empty() ? newCar(true) : *any(dice, q); } /* some spaces are written down metres above the street */ Vec3 p = s->at; if (std::max(std::abs(p.x - g.middle.x), std::abs(p.y - g.middle.y)) >= Ground::reach - 6) continue; auto z = g.below(p + Vec3{0, 0, 1.3f}, 9); if (!z) continue; p.z = *z; parked.push_back({p, s->way, t}); }
}
/// Keeps a few boats on the water around.
void Town::sail() {
    boats.erase(std::remove_if(boats.begin(), boats.end(), [&](auto& b) { return apart(b.at, eye) > 620 || b.done || b.stood > 30; }), boats.end()); if (boats.size() >= 7 || (lastBoat > 0 && clock - lastBoat < 0.4)) return; bool first = boats.empty(); lastBoat = clock; auto& w = sea_; std::vector<int> close; auto open = [&](int n) { std::vector<int> o; auto& k = w.nodes[size_t(n)]; for (int l = k.first; l < k.first + k.count; l++) if (w.links[size_t(l)].out > 0) o.push_back(l); return o; }; for (int n : w.around(eye, 520)) if (!open(n).empty()) close.push_back(n); if (close.empty()) return; static const std::vector<std::string> fleet{"jetmax", "squalo", "tropic", "dinghy", "jetmax", "squalo", "tropic", "dinghy", "marquis", "predator", "reefer", "tuga"};
    for (int k = 0; k < (first ? 14 : 1) && boats.size() < std::min<size_t>(7, 1 + close.size() / 5); k++) { int n = any(dice, close), l = any(dice, open(n)); Vec3 p = w.nodes[size_t(n)].at; float d = apart(p, eye); if (std::any_of(boats.begin(), boats.end(), [&](auto& b) { return apart(b.at, p) < 45; }) || (!first && ((inView(p) && d < 380) || d < 90))) continue; if (boatPool.size() < 5) boatPool.push_back({'c', any(dice, fleet), episode, {pick(dice, int(std::max<size_t>(1, depot.colors.size()))), 1}, 0}); auto c = start(any(dice, boatPool), l, 0, 0); if (!c) continue; c->speed = c->top * 0.7f; c->driver = newPerson(); c->at.z = water(c->at).value_or(0); boats.push_back(*c); }
}

// In the air -------------------------------------------------------------------------
/// The highest roof or ground around a place.
std::optional<float> Town::roof(Vec3 p, float wide) const { if (!floor || std::max(std::abs(p.x - floor->middle.x), std::abs(p.y - floor->middle.y)) >= Ground::reach - 4 - wide) return {}; float top = 0; for (Vec3 d : {Vec3{}, Vec3{wide, 0, 0}, Vec3{-wide, 0, 0}, Vec3{0, wide, 0}, Vec3{0, -wide, 0}}) top = std::max(top, floor->below({p.x + d.x, p.y + d.y, 600}, 700).value_or(0)); return top; }
void Town::chopper(Car& c, float dt) {
    // The rotor needs a moment to get going, and to stop.
    c.stood = std::clamp(c.stood + (c.done ? -dt / 5 : dt / 3.5f), 0.f, 1.f); c.spin = std::fmod(c.spin + dt * 34 * c.stood * c.stood, 2 * pi); if (c.done) { c.speed = 0; c.vel = {}; c.pitch *= 1 - soon(dt * 3); c.roll *= 1 - soon(dt * 3); return; } if (c.stood < 1) return; bool own = !c.ways.empty() || c.home, landing = false; Vec3 to;
    if (c.i < int(c.ways.size())) { to = c.ways[size_t(c.i)].at; bool last = c.i == int(c.ways.size()) - 1 && !c.loop; float away = level(to - c.at); if (last) { landing = away < 3 || (c.push > 0 && away < 7); c.push = landing ? 1.f : 0.f; } else if (away < 14) { if (++c.i == int(c.ways.size())) c.i = 0; } }
    else { if (!c.goal || level(*c.goal - c.at) < 30) { Vec3 o = c.home.value_or(eye); float a = between(dice, 0, 2 * pi), r = own ? between(dice, 60, 230) : between(dice, 150, 900); c.goal = Vec3{o.x + std::cos(a) * r, o.y + std::sin(a) * r, 0}; } to = *c.goal; }
    // Over whatever is below it now and in the next seconds, with room to spare.
    Vec3 flat{to.x - c.at.x, to.y - c.at.y, 0}; float away = level(flat); Vec3 way = away > 0.1f ? flat * (1 / away) : Vec3{}; float here = roof(c.at, 5).value_or(c.floor), need = here; c.floor = here; for (float k : {18.f, 36.f, 58.f, 84.f}) if (k < away + 20) need = std::max(need, roof(c.at + way * k, 7).value_or(own ? need : 130));
    float high = landing ? to.z : std::max(own ? 32.f : 75.f, need + 24), up = high - c.at.z, clear = landing ? 0 : std::clamp((c.at.z - need - 6) / 12, 0.f, 1.f), speed = std::min(c.top, away * 0.35f) * clear; Vec3 want{way.x * speed, way.y * speed, std::max(landing ? -2.4f : -5.f, std::min(8.f, up * 0.6f))}; if (landing) { float gap = c.at.z - to.z; want = {flat.x * 0.9f, flat.y * 0.9f, gap < 4 ? -std::max(0.5f, gap * 0.6f) : -2.4f}; if (gap < 0.06f) { c.at.z = to.z; c.done = true; c.push = 0; return; } }
    Vec3 push = want - c.vel; const float most = 4.2f; if (length(push) > most * dt) push = unit(push) * (most * dt); c.vel = c.vel + push; Vec3 force = push * (1 / std::max(dt, 1e-4f)); c.at = c.at + c.vel * dt;
    // Nose first, down while it speeds up, and into its turns.
    c.speed = level(c.vel); if (c.speed > 2.5f) c.steer += (std::clamp(half(yawOf({c.vel.x, c.vel.y, 0}) - c.yaw) * 1.3f, -0.75f, 0.75f) - c.steer) * soon(dt * 2); else c.steer *= 1 - soon(dt * 2); c.yaw += c.steer * dt; Vec3 f = heading(c.yaw), r = Roads::right(f); float nose = -(c.speed * 0.0065f + dot(force, f) * 0.045f), bank = dot(force, r) * 0.05f - c.steer * c.speed * 0.014f; c.pitch += (std::clamp(nose, -0.36f, 0.3f) - c.pitch) * soon(dt * 2.2f); c.roll += (std::clamp(bank, -0.42f, 0.42f) - c.roll) * soon(dt * 2.2f);
}
void Town::jet(Car& c, float dt) {
    // A take-off first, then round and round, or from point to point.
    bool down = c.home && c.at.z < c.home->z + 1; c.speed = std::min(c.top, c.speed + 7 * dt); if (down && c.speed < 46) { c.at = c.at + heading(c.yaw) * (c.speed * dt); return; } float want = 0, high = std::max(170.f, (c.home ? c.home->z : 0) + 150);
    if (!c.home) high = c.floor; else if (!c.ways.empty()) { Vec3 to = c.ways[size_t(c.i) % c.ways.size()].at; high = std::max(110.f, to.z + 90); if (level(to - c.at) < 190) c.i = (c.i + 1) % int(c.ways.size()); want = yawOf({to.x - c.at.x, to.y - c.at.y, 0}) - c.yaw; } else { Vec3 d = *c.home - c.at; float l = level(d), out = std::clamp((l - 520) / 260, -1.f, 1.f); want = l < 60 ? 0 : yawOf({d.x, d.y, 0}) - pi / 2 * (1 - out) - c.yaw; }
    want = half(want); bool up = !c.home || c.at.z > c.home->z + 35; c.steer += ((up ? std::clamp(want * 0.5f, -0.17f, 0.17f) : 0) - c.steer) * soon(dt * 0.9f); c.yaw += c.steer * dt; c.roll += (-c.steer * 3.1f - c.roll) * soon(dt * 1.4f); c.pitch += (std::clamp((high - c.at.z) * 0.008f, -0.1f, 0.2f) - c.pitch) * soon(dt * 0.8f); c.at = c.at + (heading(c.yaw) * std::cos(c.pitch) + Vec3{0, 0, std::sin(c.pitch)}) * (c.speed * dt);
}
/// Now and then a helicopter over the city, and a jet high above it.
void Town::sky(float dt) {
    for (auto& c : air) if (c.sort == Sort::plane) jet(c, dt); else chopper(c, dt); air.erase(std::remove_if(air.begin(), air.end(), [&](auto& c) { return level(c.at - eye) > (c.sort == Sort::plane ? 2300 : 1300); }), air.end()); if ((nextAir -= dt) >= 0) return; nextAir = between(dice, 14, 40); float a = between(dice, 0, 2 * pi); int jets = int(std::count_if(air.begin(), air.end(), [](auto& c) { return c.sort == Sort::plane; })); Vec3 side{std::cos(a), std::sin(a), 0}; Car c; c.id = ++ids;
    if (!jets && pick(dice, 2)) { Vec3 from = eye + side * 1900 + Vec3{-side.y, side.x, 0} * between(dice, -500, 500); c.look = {'o', pick(dice, 4) ? "cj_plane_1" : "ec_jet", episode, {}, 0}; c.yaw = yawOf(side * -1.f) + between(dice, -0.15f, 0.15f); c.sort = Sort::plane; c.top = c.speed = 78; c.floor = between(dice, 330, 520); c.at = {from.x, from.y, c.floor}; air.push_back(c); }
    else if (int(air.size()) - jets < 2) { static const std::vector<std::string> fleet{"maverick", "maverick", "polmav", "tourmav", "annihilator"}; Vec3 from = eye + side * 760; c.look = {'c', any(dice, fleet), episode, {}, 0}; c.at = {from.x, from.y, 150}; c.yaw = yawOf(side * -1.f); c.sort = Sort::heli; c.top = between(dice, 24, 34); c.stood = 1; c.vel = side * -c.top; c.floor = 100; c.i = 0; c.driver = newPerson(); c.goal = eye + Vec3{between(dice, -160, 160), between(dice, -160, 160), 0}; air.push_back(c); }
}

void Town::step(float dt) {
    dt = std::clamp(dt, 0.f, 0.1f); clock += dt; if (story && (keys.ahead || keys.back || keys.left || keys.right || keys.up || keys.down)) { if (playing) play(); through = false; } if (walking) onFoot(dt); else { Vec3 v{float(keys.right - keys.left), float(keys.ahead - keys.back), float(keys.up - keys.down)}; if (length(v) > 0) eye = eye + iv::turn(view().turn, unit(v)) * (pace * (keys.fast ? 4 : 1) * dt); } 
    if (story) { if (playing) { time += dt; if (time >= story->length) { time = story->length; playing = false; settleStory(); } } if (through) if (auto l = story->view(time)) { eye = l->eye; yaw = l->yaw; pitch = l->pitch; fov = l->fov; } }
    stream(); if (!floor) return; if (!started) { started = true; sendAll(); } if (!alive) { if (filled) empty(); } else if (!filled || clock - checked > 0.12) { checked = clock; fill(); } if (dt <= 0) return;
    // A car is long: two balls each. Only what is close matters to anyone, so everything is sorted into squares first.
    std::vector<Other> all; auto block = [&](int id, Vec3 at, float y, float v) { Vec3 f = heading(y); all.push_back({id, at + f * 1.2f, 0.95f, f * std::max(v, 0.01f)}); all.push_back({id, at - f * 1.3f, 0.95f, f * std::max(v, 0.01f)}); }; for (auto& c : cars) block(c.id, c.at, c.yaw, c.speed); for (auto& p : parked) block(0, p.at, yawOf(p.way), 0); { auto l = present(); for (auto& t : l) { auto c = onItsWay(t.id); if (t.kind == Added::Kind::car) block(c ? c->id : 0, t.at, t.turn, c ? c->speed : 0); else if (t.kind != Added::Kind::effect) all.push_back({0, t.at, t.kind == Added::Kind::person ? 0.5f : 0.8f, {}}); } } for (auto& w : walkers) all.push_back({0, w.at, 0.5f, {}}); if (walking) all.push_back({0, eye - Vec3{0, 0, 1.6f}, 0.6f, {}});
    const float size = 42; auto key = [&](float x, float y) { return int64_t(std::floor(x / size)) * 100003 + int64_t(std::floor(y / size)); }; std::unordered_map<int64_t, std::vector<size_t>> squares; for (size_t i = 0; i < all.size(); i++) squares[key(all[i].at.x, all[i].at.y)].push_back(i); auto round = [&](Vec3 p, int id) { std::vector<Other> o; for (int x = -1; x < 2; x++) for (int y = -1; y < 2; y++) if (auto s = squares.find(key(p.x + float(x) * size, p.y + float(y) * size)); s != squares.end()) for (size_t i : s->second) if (all[i].id != id || !id) if (Vec3 d = all[i].at - p; dot(d, d) < 1700) o.push_back(all[i]); return o; };
    for (auto& c : cars) { c.yields = false; c.over = 0; } for (size_t i = 0; i < cars.size(); i++) for (size_t j = 0; j < i; j++) { auto &a = cars[i], &b = cars[j]; Vec3 d = b.at - a.at, f = heading(a.yaw); if (dot(d, d) > 10 || dot(f, heading(b.yaw)) < 0.5f) continue; auto &back = dot(d, f) > 0 ? a : b, &front = &back == &a ? b : a; back.yields = true; front.over = back.id; }
    for (auto& c : cars) { grow(c); auto o = round(c.at, c.id); if (c.over) o.erase(std::remove_if(o.begin(), o.end(), [&](auto& q) { return q.id == c.over; }), o.end()); drive(c, dt, o); }
    for (auto& [id, c] : sent) { if (c.rail) ride(c, dt); else if (c.sort == Sort::heli) chopper(c, dt); else if (c.sort == Sort::plane) jet(c, dt); else { grow(c); drive(c, dt, round(c.at, c.id)); } } if (!story) for (auto& t : things) if (t.kind == Added::Kind::person && (t.act == "walk" || t.act == "run")) roam(t, dt);
    if (!alive) return; sky(dt); sail(); rails.step(trains, dt); std::vector<Other> ships; for (auto& b : boats) ships.push_back({b.id, b.at, 4, heading(b.yaw) * b.speed}); for (auto& b : boats) { std::vector<Other> o; for (auto& s : ships) if (s.id != b.id && apart(s.at, b.at) < 40) o.push_back(s); grow(b); drive(b, dt, o); } for (auto& w : walkers) { w.age += dt; if (w.link >= 0) stroll(w, dt); }
}

// Showing them -----------------------------------------------------------------------
Matrix Town::placed(const Car& c, float foot) const { return iv::place(c.at, around({0, 0, 1}, c.yaw) * around({1, 0, 0}, c.pitch) * around({0, 1, 0}, c.roll) * (c.sort == Sort::plane ? around({0, 0, 1}, pi) : Quat{})) * iv::place({0, 0, -foot}, {}); }
void Town::show(std::vector<Showing>& o, const Figure& f, const Matrix& at, const std::vector<Matrix>* pose) const { Showing s{f.thing, {}, spot(at)}; auto& b = f.thing->bones; if (!pose) s.skin.assign(std::max<size_t>(1, b.bones.size()), at); else { s.skin = b.skin(*pose); for (auto& m : s.skin) m = at * m; } o.push_back(std::move(s)); }
/// Turns and steers the wheels.
std::optional<std::vector<Matrix>> Town::wheels(const Figure& f, float spin, float steer) const {
    if (f.wheels.empty()) return {}; auto& b = f.thing->bones; auto p = b.bind; auto r = around({1, 0, 0}, spin), s = around({0, 0, 1}, steer);
    // A motorbike turns its whole fork, and the wheel goes round with it.
    if (!f.forks.empty()) { Vec3 o = spot(p[size_t(f.forks[0])]); auto t = iv::place(o, s) * iv::place(o * -1.f, {}); for (size_t i = 0; i < p.size(); i++) { auto n = lower(b.bones[i].name); Vec3 m = spot(p[i]); bool front = m.y > 0.3f; if (std::find(f.wheels.begin(), f.wheels.end(), int(i)) != f.wheels.end()) { auto w = iv::place(m, r * turnOf(b.bind[i])); p[i] = front ? t * w : w; } else if (!n.compare(0, 6, "forks_") || !n.compare(0, 6, "hbgrip") || (!n.compare(0, 9, "headlight") && front)) p[i] = t * p[i]; } return p; }
    for (int i : f.wheels) { auto& m = p[size_t(i)]; Vec3 c = spot(m); m = iv::place(c, (c.y > 0.3f ? s : Quat{}) * r * turnOf(b.bind[size_t(i)])); } return p;
}
void Town::seat(std::vector<Showing>& o, const Look& who, const Figure& car, const Matrix& at, const Car& c) const {
    int s = c.sort == Sort::bike ? car.saddle : car.seat; if (s < 0) return; auto g = figure(who, c.sort == Sort::car); if (!g || g->thing->empty() || g->thing->bones.bones.empty()) return; auto k = kinds.find(lower(c.look.model)); std::string set = k == kinds.end() ? "veh@std" : k->second.clips, id = who.model + " " + set; auto i = sat.find(id);
    if (i == sat.end()) { auto a = clip(c.sort == Sort::car ? "veh@std" : set, "sit_drive"); if (!a) a = clip(set, "still"); if (!a) a = clip("veh@std", "sit_drive"); if (!a) return; auto m = iv::place(a->vector(0, track::moverPosition).value_or(Vec3{}), a->rotation(0, track::moverRotation).value_or(Quat{})); auto p = g->thing->bones.pose({a}, 0); for (auto& x : p) x = m * x; i = sat.emplace(id, std::move(p)).first; }
    if (i->second.size() == g->thing->bones.bones.size()) show(o, *g, at * car.thing->bones.bind[size_t(s)], &i->second);
}
std::vector<Showing> Town::cast(double) const {
    std::vector<Showing> o; auto good = [](const Figure* f) { return f && !f->thing->empty(); }; if (brick && ghost) { Figure f; f.thing = brickThing(brick->name); if (good(&f)) show(o, f, iv::place(brick->at, brick->turn)); }
    for (auto& c : cars) { float d = apart(c.at, eye); auto f = figure(c.look, d > 38); if (!good(f)) continue; auto w = placed(c, f->foot); auto p = d < 110 ? wheels(*f, c.spin, c.steer) : std::nullopt; show(o, *f, w, p ? &*p : nullptr); if (c.driver && d < (c.sort == Sort::bike ? 130 : 45)) seat(o, *c.driver, *f, w, c); }
    for (auto& c : boats) { float d = apart(c.at, eye); auto f = figure(c.look, d > 90); if (!good(f)) continue; auto w = placed(c, f->foot); show(o, *f, w); if (c.driver && d < 120) seat(o, *c.driver, *f, w, c); }
    static const Look wagon{'c', "subway_hi", "", {}, 0}, cabin{'c', "cablecar", "", {}, 0};
    if (alive) for (auto& t : trains) { auto& k = rails.tracks[size_t(t.track)]; for (int i = 0; i < t.cars; i++) { Rails::Car q = k.loop ? k.car(t.s + (float(i) - float(t.cars - 1) / 2) * Rails::size) : Rails::Car{k.at(t.s), yawOf(k.points.back() - k.points[0]), 0}; float d = apart(q.at, eye); if (d >= 420) continue; auto f = figure(k.loop ? wagon : cabin, d > 90); if (!good(f)) continue; show(o, *f, iv::place(q.at, around({0, 0, 1}, q.yaw) * around({1, 0, 0}, q.pitch)) * iv::place({0, 0, k.loop ? -f->foot : 0}, {})); } }
    for (auto& c : air) { float d = apart(c.at, eye); auto f = figure(c.look, d > 160); if (!good(f)) continue; auto w = placed(c, f->foot); if (c.sort == Sort::plane) { show(o, *f, w); continue; }
        auto p = rotors(*f, c.spin, c.stood); show(o, *f, w, p ? &*p : nullptr); if (c.driver && d < 70) seat(o, *c.driver, *f, w, c); }
    for (auto& p : parked) { auto f = figure(p.look, apart(p.at, eye) > 38); if (good(f)) show(o, *f, iv::place(p.at - Vec3{0, 0, f->foot}, around({0, 0, 1}, yawOf(p.way)))); }
    for (auto& w : walkers) { auto f = figure(w.look, apart(w.at, eye) > 22); auto c = clip(w.look, w.act); if (!good(f) || !c || f->thing->bones.bones.empty()) continue; auto frame = [&](const Clip& q) { return float(std::fmod(w.age * 30, double(std::max(1, q.frames - 1)))); }; auto u = w.above.empty() ? nullptr : clip(w.look, w.above); float t = frame(*c); auto& sk = f->thing->bones; auto p = sk.pose({{c}, t, u, u ? frame(*u) : 0}, nullptr, 0, {}, apart(w.at, eye) < 14 ? face(w.look, sk, w.age) : std::vector<Skeleton::Shaping>{}); Vec3 by = c->vector(t, track::moverPosition).value_or(Vec3{}); if (w.link >= 0) by.y = 0; show(o, *f, iv::place(w.at - Vec3{0, 0, f->foot}, around({0, 0, 1}, w.yaw)) * iv::place(by, c->rotation(t, track::moverRotation).value_or(Quat{})), &p); }
    for (auto& t : things) { auto p = posed(t); if (!p) continue; show(o, *p->figure, p->world, p->pose.empty() ? nullptr : &p->pose); if (p->car && p->car->driver && apart(p->car->at, eye) < 130) seat(o, *p->car->driver, *p->figure, p->world, *p->car); }
    return o;
}
/// What the headlights close by throw on the street.
std::vector<SceneLight> Town::lights(double) const {
    float dark = TimeCycle::night(hour); std::vector<SceneLight> o; if (dark <= 0) return o; std::vector<const Car*> l; for (auto& c : cars) if (apart(c.at, eye) < 120) l.push_back(&c); for (auto& [id, c] : sent) if ((c.sort == Sort::car || c.sort == Sort::bike) && apart(c.at, eye) < 120) l.push_back(&c); std::sort(l.begin(), l.end(), [&](auto a, auto b) { return apart(a->at, eye) < apart(b->at, eye); }); if (l.size() > 20) l.resize(20);
    for (auto c : l) { auto f = figure(c->look, true); if (!f || f->thing->empty()) continue; Vec3 d = heading(c->yaw); o.push_back({c->at + Vec3{0, 0, std::clamp(f->foot + 0.12f, 0.5f, 0.95f)} + d * (std::clamp(f->size.y, 3.f, 12.f) / 2 - 0.1f), 24, Vec3{5.2f, 5, 4.1f} * dark, unit(d + Vec3{0, 0, -0.16f}), 0.8f}); } return o;
}
/// Head, tail and brake lights of everything that drives, and the red, green and white ones that aircraft carry.
std::vector<Glow> Town::beams(double) const {
    std::vector<Glow> o; auto lamp = [&](Vec3 p, Vec3 c, float s) { o.push_back({{p.x, p.y, p.z, 0.5f}, {c.x, c.y, c.z, s}, {0, 0, 0, 2}}); };
    std::vector<const Car*> all, up; for (auto& c : cars) all.push_back(&c); for (auto& c : air) up.push_back(&c); for (auto& [id, c] : sent) if (c.sort == Sort::car || c.sort == Sort::bike) all.push_back(&c); else if (c.sort == Sort::plane || (c.sort == Sort::heli && c.stood > 0)) up.push_back(&c);
    for (auto q : all) { auto& c = *q; if (apart(c.at, eye) >= 260 || o.size() > 400) continue; auto f = figure(c.look, true); if (!f || f->thing->empty()) continue; Vec3 d = heading(c.yaw), r = Roads::right(d), to = eye - c.at, up{0, 0, std::clamp(f->foot + 0.12f, 0.5f, 0.95f)}; float deep = std::clamp(f->size.y, 3.f, 12.f) / 2, wide = c.sort == Sort::bike ? 0.04f : std::clamp(f->size.x, 1.4f, 3.f) / 2 * 0.72f, face = std::min(1.f, std::abs(dot(unit(to), d)) * 1.6f); bool front = dot(to, d) > 0, halt = c.braking > 0.4f || c.speed < 0.1f; for (float k : {-1.f, 1.f}) lamp(c.at + up + r * (wide * k) + d * (front ? deep + 0.05f : -deep - 0.05f), front ? Vec3{8, 7.7f, 6.4f} : halt ? Vec3{9, 0.7f, 0.4f} : Vec3{3.4f, 0.22f, 0.12f}, (front ? 0.42f : halt ? 0.3f : 0.2f) * face); }
    for (auto q : up) { auto& c = *q; if (apart(c.at, eye) >= 1500) continue; auto f = figure(c.look, true); if (!f || f->thing->empty()) continue; bool plane = c.sort == Sort::plane; Vec3 d = heading(c.yaw), r = Roads::right(d), at = c.at + Vec3{0, 0, plane ? 0 : 1.4f}; float wide = std::max(1.2f, f->size.x / 2) * (plane ? 0.95f : 0.5f), big = plane ? 2.2f : 0.7f; lamp(at - r * wide, {9, 0.5f, 0.3f}, big * 0.6f); lamp(at + r * wide, {0.4f, 8, 1.4f}, big * 0.6f); if (std::fmod(clock + c.id * 0.1, 1.1) < 0.09) { lamp(at - d * (f->size.y * 0.45f), {14, 14, 14}, big * 1.3f); lamp(at + Vec3{0, 0, -0.8f}, {12, 0.6f, 0.4f}, big); } }
    return o;
}
} // namespace iv
