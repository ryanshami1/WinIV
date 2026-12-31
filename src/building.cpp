// WinIV: changing the city that is on screen.
#include "angles.h"
#include "town.h"

namespace iv {
void Town::rebuild(CityEdit e, const fs::path& models) { plan = std::move(e); own = models; brick.reset(); planPast.clear(); replan(); }
/// Loads the city again as the changes have it.
void Town::replan() { for (auto& m : plan.made) depot.own(m.name, own / path(m.name + ".wdr")); bool any = plan.count() || !plan.made.empty(); if (!any && !shown) return; shown = any ? plan.changes(depot.world(episode)) : nullptr; version++; loadedAt.reset(); floorAt.reset(); }
void Town::replan(const std::function<void(CityEdit&)>& go) { planPast.push_back(plan); if (planPast.size() > 200) planPast.erase(planPast.begin()); go(plan); planned++; replan(); }
void Town::undoPlan() { if (planPast.empty()) { note = "nothing to undo"; return; } auto made = plan.made; plan = planPast.back(); plan.made = made; planPast.pop_back(); brick.reset(); planned++; replan(); }
void Town::clearPlan() { brick.reset(); replan([](CityEdit& e) { e.moved.clear(); e.added.clear(); }); }
const MapObject* Town::objectOf(const std::string& n) const { auto& o = depot.world(episode).objects; auto h = joaat(n); if (auto i = o.find(h); i != o.end()) return &i->second; if (shown) if (auto i = shown->own.find(h); i != shown->own.end()) return &i->second; return nullptr; }
std::shared_ptr<const Thing> Town::brickThing(const std::string& n) const { auto o = objectOf(n); if (!o) return nullptr; auto t = depot.get(*o, episode); if (hooks.thing && !t->empty()) hooks.thing(t); return t; }
std::optional<std::pair<Town::Brick, float>> Town::brickAt(float x, float y) const {
    // The game's own things and the added ones, without what is indoors or only stands in for them from afar.
    Vec3 d = ray(x, y); std::optional<World::Item> best; float away = 400; for (auto& i : depot.world(episode).around({eye}, 240, 600, {}, shown.get())) {
        if (i.indoors || i.source == -1 || i.object->name.compare(0, 3, "lod") == 0) continue; auto t = depot.get(*i.object, episode); if (t->empty()) continue; Vec3 mid = (t->box.low + t->box.high) * 0.5f, o = i.at.point(mid) - eye; float r = length(t->box.high - t->box.low) / 2 + 0.05f, a = dot(o, d); if (a < -r || a - r > away || length(o - d * a) > r) continue;
        // The same line, seen from the model. Placements only turn and move, so going back is turning the other way.
        auto& m = i.at.m; auto undo = [&](Vec3 v) { return Vec3{m[0][0] * v.x + m[1][0] * v.y + m[2][0] * v.z, m[0][1] * v.x + m[1][1] * v.y + m[2][1] * v.z, m[0][2] * v.x + m[1][2] * v.y + m[2][2] * v.z}; }; Vec3 p = undo(eye - spot(i.at)), q = undo(d);
        for (auto& g : t->meshes) for (size_t k = 0; k + 2 < g.indices.size(); k += 3) { Vec3 v0 = g.vertices[g.indices[k]].at, e1 = g.vertices[g.indices[k + 1]].at - v0, e2 = g.vertices[g.indices[k + 2]].at - v0, h = cross(q, e2); float det = dot(e1, h); if (std::abs(det) < 1e-9f) continue; Vec3 s = p - v0; float u = dot(s, h) / det; if (u < 0 || u > 1) continue; Vec3 c = cross(s, e1); float v = dot(q, c) / det; if (v < 0 || u + v > 1) continue; float z = dot(e2, c) / det; if (z > 0.01f && z < away) { away = z; best = i; } } }
    if (!best) return {}; Brick b; b.name = best->object->name; if (best->source >= 0) { auto& w = depot.world(episode); b.source = best->source; b.at = w.placed[size_t(b.source)].at; b.turn = w.placed[size_t(b.source)].turn; if (shown) if (auto i = shown->now.find(b.source); i != shown->now.end() && i->second) { b.at = i->second->at; b.turn = i->second->turn; } } else { size_t k = size_t(-2 - best->source); if (k >= plan.added.size()) return {}; auto& a = plan.added[k]; b.id = a.id; b.at = a.at; b.turn = a.turn; } return std::pair{b, away};
}
void Town::brickClick(float x, float y) { auto b = brickAt(x, y); brick = b ? std::optional<Brick>(b->first) : std::nullopt; ghost = false; }
bool Town::brickPut(const std::string& name, Vec3 p) {
    auto t = brickThing(name); if (!t || t->empty()) { note = "the game has no model for that"; return false; } Brick b; b.id = newId(); b.name = lower(name); b.at = p - Vec3{0, 0, t->box.low.z}; b.turn = iv::around({0, 0, 1}, yaw); replan([&](CityEdit& e) { e.added.push_back({b.id, b.name, b.at, b.turn}); }); brick = b; ghost = true; return true;
}
bool Town::brickGrab(float x, float y) { if (!brick) return false; auto b = brickAt(x, y); /* only what was picked before, so that looking around stays easy */ if (!b || b->first.source != brick->source || b->first.id != brick->id) return false; Vec3 p = eye + ray(x, y) * b->second; heldBy = brick->at - p; heldAt = p.z; holding = true; return true; }
void Town::brickCarry(float x, float y) { if (!holding || !brick) return; Vec3 d = ray(x, y); if (std::abs(d.z) < 0.02f) return; float t = (heldAt - eye.z) / d.z; if (t <= 0 || t > 400) return; brick->at = eye + d * t + heldBy; ghost = true; }
void Town::brickLetGo() { if (!holding) return; holding = false; settleBrick(); }
void Town::settleBrick() {
    if (!brick) return; auto b = *brick; auto same = [&](Vec3 p, Quat q) { return apart(p, b.at) < 0.001f && std::abs(dot(q, b.turn)) > 0.99999f; };
    if (!b.id.empty()) { for (auto& a : plan.added) if (a.id == b.id && same(a.at, a.turn)) return; ghost = true; replan([&](CityEdit& e) { for (auto& a : e.added) if (a.id == b.id) { a.at = b.at; a.turn = b.turn; } }); return; }
    auto& w = depot.world(episode); auto k = w.key(b.source); auto& o = w.placed[size_t(b.source)]; if (auto i = plan.moved.find(k); i == plan.moved.end() ? same(o.at, o.turn) : same(i->second.at, i->second.turn)) return; ghost = true; replan([&](CityEdit& e) { if (same(o.at, o.turn)) e.moved.erase(k); else e.moved[k] = {b.name, b.at, b.turn, false}; });
}
void Town::nudge(Vec3 by) { if (!brick) return; brick->at = brick->at + by; settleBrick(); }
void Town::spin(float by, Vec3 axis) { if (!brick) return; brick->turn = unit(iv::around(unit(axis), by) * brick->turn); settleBrick(); }
void Town::tilt(float by) { spin(by, {std::cos(yaw), std::sin(yaw), 0}); }
/// The ground that is known may still have the thing itself in it, so this waits for the city to be loaded again.
void Town::dropBrick() { if (!brick) return; if (!loadedAt) { settling = true; return; } settling = false; auto t = brickThing(brick->name); float low = t && !t->empty() ? t->box.low.z : 0; auto z = floor ? floor->below(brick->at + Vec3{0, 0, low - 0.05f}, 200) : std::nullopt; if (!z) { note = "there's nothing below it"; return; } brick->at.z = *z - low; settleBrick(); }
void Town::copyBrick() { if (!brick) return; auto b = *brick; b.source = -1; b.id = newId(); b.at = b.at + Vec3{std::cos(yaw), std::sin(yaw), 0} * 1.5f; replan([&](CityEdit& e) { e.added.push_back({b.id, b.name, b.at, b.turn}); }); brick = b; ghost = true; }
void Town::removeBrick() { if (!brick) return; auto b = *brick; brick.reset(); ghost = false; if (!b.id.empty()) { dropAdded(b.id); return; } auto k = depot.world(episode).key(b.source); replan([&](CityEdit& e) { e.moved[k] = {b.name, b.at, b.turn, true}; }); }
void Town::putBack(const std::string& k) { brick.reset(); replan([&](CityEdit& e) { e.moved.erase(k); }); }
void Town::dropAdded(const std::string& id) { brick.reset(); replan([&](CityEdit& e) { e.added.erase(std::remove_if(e.added.begin(), e.added.end(), [&](auto& a) { return a.id == id; }), e.added.end()); }); }
void Town::see(Vec3 p) { walking = false; through = false; eye = p + Vec3{0, -14, 7}; yaw = 0; pitch = -0.4f; keys = {}; }
std::vector<Vec3> Town::brickCorners() const { std::vector<Vec3> o; if (!brick) return o; auto t = brickThing(brick->name); if (!t || t->empty()) return o; auto m = iv::place(brick->at, brick->turn); auto& b = t->box; for (int k = 0; k < 8; k++) o.push_back(m.point({k & 1 ? b.high.x : b.low.x, k & 2 ? b.high.y : b.low.y, k & 4 ? b.high.z : b.low.z})); return o; }
} // namespace iv
