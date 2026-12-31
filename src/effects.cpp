// WinIV: the game's own effects, and the rain.
#include "effects.h"
#include "world.h"
#include <algorithm>
#include <cmath>

namespace iv {
static const float pi = 3.14159265f;
static float mix1(float a, float b, float t) { return a + (b - a) * t; }
static Four mix4(const Four& a, const Four& b, float t) { Four o; for (size_t i = 0; i < 4; i++) o[i] = mix1(a[i], b[i], t); return o; }
static float some(Dice& d, float a, float b) { return a + (b - a) * between(d, 0, 1); }
static float some(Dice& d, std::pair<float, float> v) { return some(d, v.first, v.second); }

FxTrack::FxTrack(const Resource& r, size_t o) {
    auto p = r.ptr(o + 0x18); size_t n = r.v.u16(o + 0x1C); if (!p || n > 4095 || *p + 0x30 * n > r.v.size()) return;
    auto four = [&](size_t q) { Four v; for (size_t i = 0; i < 4; i++) { float f = r.v.f32(q + 4 * i); v[i] = std::isfinite(f) ? f : 0; } return v; }; for (size_t i = 0; i < n; i++) keys.push_back({r.v.f32(*p + 0x30 * i), four(*p + 0x30 * i + 16), four(*p + 0x30 * i + 32)});
}
Four FxTrack::top() const { Four o{}; for (auto& k : keys) for (size_t i = 0; i < 4; i++) o[i] = std::max(o[i], std::abs(k.value[i])); return o; }
Four FxTrack::at(float t) const { if (keys.empty()) return {}; const Key* k = &keys[0]; for (auto& q : keys) { if (q.at > t) break; k = &q; } Four o = k->value; float d = std::max(0.f, t - k->at); for (size_t i = 0; i < 4; i++) o[i] += k->slope[i] * d; return o; }

FxShape::FxShape(const Resource& r, size_t o) : kind(int(r.v.u32(o + 8))), place(r, o + 0x10), turn(r, o + 0x38), outer(r, o + 0x60), inner(r, o + 0x88) {}
Vec3 FxShape::pick(float t, Dice& d) const {
    auto u = [&] { return between(d, 0, 1); }; Four s = outer.at(t), i = inner.at(t); Vec3 p;
    if (kind == 1) { float z = u() * 2 - 1, a = u() * 2 * pi, c = std::sqrt(std::max(0.f, 1 - z * z)), big = s[0], hole = std::min(s[1], big), l = std::cbrt(hole * hole * hole + (big * big * big - hole * hole * hole) * u()); p = Vec3{c * std::cos(a), c * std::sin(a), z} * l; }
    else if (kind == 2) { float a = u() * 2 * pi, k = std::max(std::sqrt(u()), s[0] > 0 ? std::min(1.f, i[0] / s[0]) : 0); p = {std::cos(a) * k * s[0], (u() - 0.5f) * s[1], std::sin(a) * k * (s[2] == 0 ? s[0] : s[2])}; }
    else if (kind == 0) p = {(u() - 0.5f) * s[0], (u() - 0.5f) * s[1], (u() - 0.5f) * s[2]};
    if (!turn.empty()) { Four w = turn.at(t); if (w[0] != 0 || w[1] != 0 || w[2] != 0) p = iv::turn(around({0, 0, 1}, w[2] * pi / 180) * around({0, 1, 0}, w[1] * pi / 180) * around({1, 0, 0}, w[0] * pi / 180), p); } Four c = place.at(t); return p + Vec3{c[0], c[1], c[2]};
}
FxEmitter::FxEmitter(const Resource& r, size_t o, size_t a, size_t b) : name(r.str(o + 0x1E0)), length(std::max(0.001f, r.v.f32(o + 8))), from(r, a), aim(r, b), rate(r, o + 0x24), along(r, o + 0x4C), life(r, o + 0x9C), speed(r, o + 0xC4), size(r, o + 0xEC), pull(r, o + 0x114), slow(r, o + 0x13C), inherit(r, o + 0x18C) {
    // Some only start once the game's code sets how many there are: a few of them, then.
    Four k = rate.top(); if (!(k[0] > 0 || k[1] > 0)) rate = FxTrack(Four{4, 6, 0, 0});
}
FxParticle::FxParticle(const Resource& r, size_t o) : name(r.str(o + 0x124)) {
    auto way = r.str(o + 0x680); uint32_t flags = r.v.u32(o + 0x11C); auto t = [&](size_t q) { return FxTrack(r, o + q); }; tint0 = t(0x198); tint1 = t(0x1CC); pull0 = t(0x200); pull1 = t(0x234); slow0 = t(0x268); slow1 = t(0x29C); add = t(0x2D0); alpha = t(0x338); size = t(0x4A4); turn = t(0x50C); spin = t(0x574); pace = t(0x610);
    glows = way.find("unlit") != std::string::npos; addsAll = r.v.u32(o + 0x104) == 7; along = flags & 0x800; moves = flags & 0x1000; auto number = [&](size_t q) { return std::clamp(int(r.v.u32(o + q)), 0, 255); }; columns = std::clamp(number(0x17C), 1, 16); rows = std::clamp(number(0x180), 1, 16); frame0 = number(0x170); frame1 = number(0x174); frame2 = number(0x178);
    if (auto e = r.ptr(o + 0x80)) { starts = r.str(*e + 0xF8); float a = r.v.f32(o + 0x3C), b = r.v.f32(o + 0x6C); if (a > 0 && b > 0 && a < 1000 && b < 1000) startSize = {a / 100, b / 100}; }
    if (auto a = r.ptr(o + 0x68C)) for (size_t i = 0; i < std::min<size_t>(64, r.v.u16(o + 0x690)); i++) { auto v = r.ptr(*a + 4 * i); if (!v) continue; auto n = r.str(*v + 8); if (n == "DiffuseTex2") { picture = lower(r.str(*v + 0x24)); if (auto q = r.ptr(*v + 0x20)) if (auto x = texture(r, *q)) own = std::make_shared<const Texture>(std::move(*x)); } else if (n == "HDRIntensityMultiplier") { FxTrack k(r, *v + 0x28); if (!k.empty()) bright = k.at(0)[0]; } } bright = bright > 0 ? std::min(bright, 40.f) : 1;
}
float Effect::length() const { float o = 0; for (auto& e : events) o = std::max(o, e.start + e.emitter->length * std::max(e.length.first, e.length.second) + std::min(20.f, e.emitter->life.top()[1])); return events.empty() ? 1 : o; }

static const std::array<const char*, 3> stories{"", "TLAD/", "TBoGT/"};
Effects::Effects(const Library& lib) { const char* files[] = {"pc/data/effects/gta_core.wpfl", "TLAD/pc/data/effects/gta_ep1.wpfl", "TBoGT/pc/data/effects/gta_ep2.wpfl"}; for (size_t i = 0; i < 3; i++) for (auto& x : lib.items) if (!x.entry && lower(x.name) == lower(files[i])) { add(x.load(), stories[i]); break; } finish(); }
Effects::Effects(const Data& d) { add(d, ""); finish(); }
void Effects::add(const Data& d, const std::string& episode) {
    auto p = Resource::open(d); if (!p || p->type != 36) return; auto& r = *p; auto list = [&](size_t o) { std::vector<size_t> l; if (auto q = r.ptr(o)) if (auto a = r.ptr(*q + 0x18)) for (size_t i = 0; i < r.v.u16(*q + 0x14); i++) if (auto x = r.ptr(*a + 4 * i)) l.push_back(*x); return l; };
    std::map<size_t, std::shared_ptr<const FxEmitter>> em; std::map<size_t, std::shared_ptr<const FxParticle>> pt; std::map<std::string, std::shared_ptr<const FxEmitter>> emName; std::map<std::string, std::shared_ptr<const FxParticle>> ptName;
    for (size_t o : list(0x14)) { auto a = r.ptr(o + 0x14), b = r.ptr(o + 0x1C); if (!a || !b) continue; auto e = std::make_shared<const FxEmitter>(r, o, *a, *b); em[o] = e; emName.emplace(e->name, e); } for (size_t o : list(0xC)) { if (r.str(o + 0x67C).rfind("gta_rmptfx", 0) != 0) continue; auto e = std::make_shared<const FxParticle>(r, o); pt[o] = e; ptName.emplace(e->name, e); if (e->own) pictures[episode].emplace(e->picture, e->own); }
    for (size_t o : list(0x18)) {
        auto e = std::make_shared<Effect>(); e->name = r.str(o + 0xF8); e->episode = episode; auto a = r.ptr(o + 0x130); if (e->name.empty() || !a) continue; e->tint0 = FxTrack(r, o + 8); e->tint1 = FxTrack(r, o + 0x30); e->zoom = FxTrack(r, o + 0x58); e->loops = r.v.u32(o + 0x12C) == 0xFFFFFFFF;
        for (size_t i = 0; i < std::min<size_t>(256, r.v.u16(o + 0x134)); i++) { auto q = r.ptr(*a + 4 * i); if (!q) continue; FxEvent v; if (auto m = r.ptr(*q + 0x48)) if (auto k = em.find(*m); k != em.end()) v.emitter = k->second; if (!v.emitter) if (auto k = emName.find(r.str(*q + 0x40)); k != emName.end()) v.emitter = k->second; if (auto m = r.ptr(*q + 0x4C)) if (auto k = pt.find(*m); k != pt.end()) v.particle = k->second; if (!v.particle) if (auto k = ptName.find(r.str(*q + 0x44)); k != ptName.end()) v.particle = k->second; if (!v.emitter || !v.particle) continue;
            auto two = [&](size_t z) { std::pair<float, float> w{r.v.f32(*q + z), r.v.f32(*q + z + 4)}; return std::isfinite(w.first) && std::isfinite(w.second) ? w : std::pair<float, float>{1, 1}; }; float s = r.v.f32(*q + 8); v.start = std::isfinite(s) ? std::clamp(s, 0.f, 60.f) : 0; v.length = two(0x20); v.rush = two(0x28); v.zoom = two(0x30); e->events.push_back(std::move(v)); }
        if (!e->events.empty() && named[episode].emplace(lower(e->name), e).second) all.push_back(e); }
}
/// The episodes' effects borrow some pictures from the main game.
void Effects::finish() { for (auto& c : all) for (auto& v : const_cast<Effect&>(*c).events) { for (auto& e : {c->episode, std::string(stories[0]), std::string(stories[1]), std::string(stories[2])}) { auto i = pictures.find(e); if (i == pictures.end()) continue; auto k = i->second.find(v.particle->picture); if (k != i->second.end()) { v.picture = k->second; break; } } bare += !v.picture; if (!v.particle->starts.empty()) v.starts = find(v.particle->starts, c->episode); } }
std::shared_ptr<const Effect> Effects::find(const std::string& n, const std::string& episode) const { auto k = lower(n); for (auto& e : {episode, std::string(stories[0]), std::string(stories[1]), std::string(stories[2])}) if (auto i = named.find(e); i != named.end()) if (auto q = i->second.find(k); q != i->second.end()) return q->second; return nullptr; }

Playing::Playing(std::shared_ptr<const Effect> e, Matrix at, uint32_t seed, bool a, int deep, float size) : effect(std::move(e)), world(at), again(a), dice(seed), depth(deep), scale(size) { start(); }
void Playing::start() { Four z = effect->zoom.at(0); float whole = effect->zoom.empty() ? 1 : std::max(0.01f, some(dice, z[0], z[1]) / 100); whole *= scale; parts.clear(); for (auto& e : effect->events) { Part p; p.e = &e; p.length = std::max(0.001f, e.emitter->length * some(dice, e.length)); p.rush = std::max(0.05f, some(dice, e.rush)); p.zoom = some(dice, e.zoom) * whole; parts.push_back(std::move(p)); } time = 0; last.reset(); }
bool Playing::finished() const { return std::all_of(parts.begin(), parts.end(), [](auto& p) { return p.done && p.bits.empty(); }) && children.empty(); }
size_t Playing::count() const { size_t n = 0; for (auto& p : parts) n += p.bits.size(); for (auto& c : children) n += c.run->count(); return n; }
void Playing::step(float t) { t = std::min(t, 12.f); while (t > 0) { float d = std::min(t, 1 / 30.f); tick(d); t -= d; } }
void Playing::tick(float dt) {
    for (auto& c : children) c.held = false; time += dt; Vec3 here = spot(world), own; if (last) own = (here - *last) * (1 / dt); last = here;
    for (auto& p : parts) {
        auto& m = *p.e->emitter; auto& k = *p.e->particle; float step = dt * p.rush;
        for (size_t i = 0; i < p.bits.size();) { auto& b = p.bits[i]; b.age += step; if (b.age >= b.life) { if (i + 1 < p.bits.size()) b = p.bits.back(); p.bits.pop_back(); continue; }
            float t = b.age / b.life; Four a = mix4(k.pull0.at(t), k.pull1.at(t), b.r[0]), s = mix4(k.slow0.at(t), k.slow1.at(t), b.r[1]); b.go = b.go + Vec3{a[0], a[1], a[2]} * (b.pull * step); auto less = [&](size_t n) { return std::exp(-std::max(0.f, s[n] * b.slow) * step); }; b.go = {b.go.x * less(0), b.go.y * less(1), b.go.z * less(2)}; b.at = b.at + b.go * step; Four w = k.spin.at(t); b.angle += mix1(w[0], w[1], b.r[2]) * step; if (k.moves) { Four f = k.pace.at(t); b.frame += mix1(f[0], f[1], b.r[3]) * step; } if (b.child) for (auto& c : children) if (c.id == b.child) { c.held = true; c.run->world.m[0][3] = b.at.x; c.run->world.m[1][3] = b.at.y; c.run->world.m[2][3] = b.at.z; break; } i++; }
        if (p.done || time < p.e->start) continue; float t = std::min(1.f, p.clock / p.length); Four rate = m.rate.at(t); if (on) { p.owed += some(dice, rate[0], rate[1]) * step; float q = length(own); if (q > 0.05f && q < 80) { Four w = m.along.at(t); p.owed += some(dice, w[0], w[1]) * q * dt; } } p.clock += step;
        while (p.owed >= 1 && p.bits.size() < 1500) {
            p.owed -= 1; if (!(rate[0] > 0 || rate[1] > 0)) { p.owed = 0.999f; break; } Bit b; Four l = m.life.at(t), v = m.speed.at(t), z = m.size.at(t), a = m.pull.at(t), s = m.slow.at(t), h = m.inherit.at(t), g = k.turn.at(0); for (size_t i = 0; i < 4; i++) { b.r[i] = between(dice, 0, 1); b.q[i] = between(dice, 0, 1); }
            b.at = world.point(m.from.pick(t, dice) * p.zoom); b.go = world.turn(m.aim.pick(t, dice) * (some(dice, v[0], v[1]) * p.zoom)) + own * (some(dice, h[0], h[1]) / 100); b.life = std::max(0.01f, some(dice, l[0], l[1])); b.grow = some(dice, z[0], z[1]) / 100; b.pull = some(dice, a[0], a[1]) / 100; b.slow = some(dice, s[0], s[1]) / 100; b.angle = some(dice, g[0], g[1]) * pi / 180; int first = std::min(k.frame0, k.frame1), end = std::max(k.frame0, k.frame1); b.frame = float(first + pick(dice, end - first + 1)); if (!effect->tint0.empty()) b.tint = mix4(effect->tint0.at(t), effect->tint1.at(t), between(dice, 0, 1));
            if (auto next = depth < 2 && children.size() < 40 ? p.e->starts.lock() : nullptr) { b.child = ++ids; Matrix w = world; w.m[0][3] = b.at.x; w.m[1][3] = b.at.y; w.m[2][3] = b.at.z; children.push_back({b.child, true, std::make_shared<Playing>(next, w, dice(), false, depth + 1, some(dice, k.startSize) * p.zoom)}); } p.bits.push_back(b); }
        if (p.owed > 1) p.owed = 0; if (p.clock >= p.length) { if (effect->loops && on) p.clock = 0; else p.done = true; }
    }
    for (size_t i = 0; i < children.size();) { auto& c = children[i]; c.run->on = c.held; c.run->tick(dt); if (c.run->finished()) { if (i + 1 < children.size()) std::swap(c, children.back()); children.pop_back(); } else i++; }
    if (again && finished() && time > 0.6f) start();
}
void Playing::show(Vec3 eye, std::vector<Speck>& out) const {
    for (auto& p : parts) { auto& k = *p.e->particle; if (p.bits.empty() || !p.e->picture) continue; int cells = k.columns * k.rows;
        for (auto& b : p.bits) { float t = b.age / b.life; Four c = mix4(k.tint0.at(t), k.tint1.at(t), b.q[0]), a = k.alpha.at(t); float alpha = std::clamp(mix1(a[0], a[1], b.q[1]) * b.tint[3], 0.f, 1.f); if (alpha < 0.004f) continue;
            Four s = k.size.at(t), x = k.add.at(t); float w = mix1(s[0], s[2], b.q[2]) * b.grow * p.zoom, h = mix1(s[1], s[3], b.q[2]) * b.grow * p.zoom, add = k.addsAll ? 1 : std::clamp(mix1(x[0], x[1], b.q[3]), 0.f, 1.f); int end = k.moves && k.frame2 > k.frame1 ? std::min(k.frame2, cells - 1) : cells - 1, frame = std::clamp(int(b.frame), 0, end);
            Dot d; d.at = {b.at.x, b.at.y, b.at.z, add}; d.size = {w, h, b.angle, k.glows ? k.bright : -k.bright}; d.way = {b.go.x, b.go.y, b.go.z, k.along && length(b.go) > 1e-3f ? 1.f : 0.f}; d.color = {c[0] * b.tint[0], c[1] * b.tint[1], c[2] * b.tint[2], alpha}; d.cell = {float(frame % k.columns) / float(k.columns), float(frame / k.columns) / float(k.rows), 1 / float(k.columns), 1 / float(k.rows)}; bool whole = true; for (auto* f : {&d.at, &d.size, &d.way, &d.color}) for (float q : *f) whole = whole && std::isfinite(q); if (whole) out.push_back({length(b.at - eye), &p.e->picture, d}); } }
    for (auto& c : children) c.run->show(eye, out);
}
std::pair<Vec3, Vec3> Playing::reach(float most) {
    std::vector<Four> l; for (float t = 0; t < most; t += 0.1f) { for (int i = 0; i < 3; i++) tick(1 / 30.f); for (auto& p : parts) for (size_t i = 0; i < std::min<size_t>(120, p.bits.size()); i++) { auto& b = p.bits[i]; float u = b.age / b.life; Four a = p.e->particle->alpha.at(u), s = p.e->particle->size.at(u); if (std::max(a[0], a[1]) >= 0.05f) l.push_back({b.at.x, b.at.y, b.at.z, std::min(20.f, std::max(s[0], s[1]) * b.grow * p.zoom / 2)}); } std::vector<Speck> more; for (auto& c : children) c.run->show({}, more); for (size_t i = 0; i < std::min<size_t>(200, more.size()); i++) { auto& d = more[i].dot; if (d.color[3] > 0.05f) l.push_back({d.at[0], d.at[1], d.at[2], std::min(20.f, std::max(d.size[0], d.size[1]) / 2)}); } }
    if (l.size() < 4) return {{-1, -1, -1}, {1, 1, 1}}; float lo[3], hi[3]; for (size_t i = 0; i < 3; i++) { std::vector<float> a, b; for (auto& q : l) { a.push_back(q[i] - q[3] * 0.6f); b.push_back(q[i] + q[3] * 0.6f); } std::sort(a.begin(), a.end()); std::sort(b.begin(), b.end()); lo[i] = a[a.size() / 12]; hi[i] = b[b.size() - 1 - b.size() / 12]; } return {{lo[0], lo[1], lo[2]}, {hi[0], hi[1], hi[2]}};
}

Rain::Rain() { Dice d(5); for (int i = 0; i < 5200; i++) drops.push_back({{between(d, 0, 1), between(d, 0, 1), between(d, 0, 1)}, between(d, 0.012f, 0.03f), between(d, 0.7f, 1.5f), between(d, 21, 28)}); }
float Rain::amount(Weather w) { return w == Weather::rain ? 0.75f : w == Weather::storm ? 1.f : w == Weather::drizzle ? 0.3f : 0.f; }
const std::shared_ptr<const Texture>& Rain::streak() { static const std::shared_ptr<const Texture> s = [] { auto t = std::make_shared<Texture>(); t->name = "rain"; t->width = 8; t->height = 32; t->format = 21; t->data.assign(8 * 32 * 4, 255); for (int y = 0; y < 32; y++) for (int x = 0; x < 8; x++) t->data[size_t(y * 8 + x) * 4 + 3] = uint8_t(std::sin((float(x) + 0.5f) / 8 * pi) * std::sin((float(y) + 0.5f) / 32 * pi) * 255); return t; }(); return s; }
std::vector<Dot> Rain::dots(Vec3 eye, double time, Weather w, const std::function<std::optional<float>(Vec3)>& below, const void* ground) {
    size_t n = size_t(amount(w) * float(drops.size())); std::vector<Dot> out; if (!n) return out; if (ground != over || roofs.size() > 6000) { roofs.clear(); over = ground; } const float side = 30, high = 18, cell = 2; Vec3 low = eye - Vec3{side / 2, side / 2, high * 0.45f}; out.reserve(n); auto into = [](float v, float a, float box) { v -= a; return a + v - box * std::floor(v / box); };
    for (size_t i = 0; i < n; i++) { auto& d = drops[i]; float fallen = float(std::fmod(time * double(d.pace), double(high))); Vec3 at{into(d.at.x * side, low.x, side), into(d.at.y * side, low.y, side), into(d.at.z * high - fallen, low.z, high)};
        if (below) { int cx = int(std::floor(at.x / cell)), cy = int(std::floor(at.y / cell)); int64_t key = (int64_t(cx) << 32) ^ uint32_t(cy); auto r = roofs.find(key); if (r == roofs.end()) r = roofs.emplace(key, below({(float(cx) + 0.5f) * cell, (float(cy) + 0.5f) * cell, eye.z + 90}).value_or(-1e9f)).first; if (at.z < r->second + d.tall * 0.5f) continue; }
        Dot o; o.at = {at.x, at.y, at.z, 0}; o.size = {d.wide, d.tall, 0, -4}; o.way = {0.06f, 0.03f, -1, 1}; o.color = {0.85f, 0.88f, 0.92f, 0.42f}; out.push_back(o); } return out;
}
Cloud cloud(std::vector<Speck> l, const std::vector<Dot>& rain) {
    const size_t most = 12000; if (l.size() > most) { std::nth_element(l.begin(), l.begin() + ptrdiff_t(most), l.end(), [](auto& a, auto& b) { return a.away < b.away; }); l.resize(most); } std::stable_sort(l.begin(), l.end(), [](auto& a, auto& b) { return a.away > b.away; }); Cloud o; for (auto& s : l) { if (o.runs.empty() || o.runs.back().picture != *s.picture) o.runs.push_back({*s.picture, uint32_t(o.dots.size()), 0}); o.runs.back().count++; o.dots.push_back(s.dot); } if (!rain.empty()) { o.runs.push_back({Rain::streak(), uint32_t(o.dots.size()), uint32_t(rain.size())}); o.dots.insert(o.dots.end(), rain.begin(), rain.end()); } return o;
}
} // namespace iv
