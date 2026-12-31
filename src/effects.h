// WinIV: the game's own effects: smoke, fire, sparks, blood, water. Reading its files, and playing them. And the rain.
#pragma once
#include "anim.h"
#include "daylight.h"
#include <random>

namespace iv {
using Dice = std::mt19937; float between(Dice& d, float a, float b); int pick(Dice& d, int n);

/// One speck to draw. `at`: place, how much it adds light instead of covering. `size`: wide, tall, turned, brightness (below zero: lit by the surroundings). `way`: where it flies, 1 if it stretches along that. `cell`: its corner and size in the picture.
struct Dot { Four at{}, size{}, way{}, color{}, cell{0, 0, 1, 1}; };
/// All specks in view, those far off first, in runs that share a picture.
struct Cloud { struct Run { std::shared_ptr<const Texture> picture; uint32_t first = 0, count = 0; }; std::vector<Dot> dots; std::vector<Run> runs; };
struct Speck { float away; const std::shared_ptr<const Texture>* picture; Dot dot; };

/// A value that changes over time, as the game's effects keep it: points with a slope from each to the next.
struct FxTrack { struct Key { float at; Four value, slope; }; std::vector<Key> keys; FxTrack() = default; FxTrack(const Resource& r, size_t at); explicit FxTrack(Four v) : keys{{0, v, {}}} {} bool empty() const { return keys.empty(); } Four top() const; Four at(float t) const; };
/// Where specks start, or which way they go: a box, a ball or a pipe.
struct FxShape { int kind = 0; FxTrack place, turn, outer, inner; FxShape() = default; FxShape(const Resource& r, size_t at); Vec3 pick(float t, Dice& d) const; };
struct FxEmitter { std::string name; float length = 1; FxShape from, aim; FxTrack rate, along, life, speed, size, pull, slow, inherit; FxEmitter() = default; FxEmitter(const Resource& r, size_t at, size_t a, size_t b); };
/// What one speck looks like through its life.
struct FxParticle { std::string name, picture; std::shared_ptr<const Texture> own; FxTrack tint0, tint1, pull0, pull1, slow0, slow1, add, alpha, size, turn, spin, pace; float bright = 1; bool glows = false, addsAll = false, along = false, moves = false; int frame0 = 0, frame1 = 0, frame2 = 0, columns = 1, rows = 1; /* another effect that begins with each speck and follows it, and how big that is */ std::string starts; std::pair<float, float> startSize{1, 1}; FxParticle() = default; FxParticle(const Resource& r, size_t at); };
struct FxEvent { float start = 0; std::pair<float, float> length, rush, zoom; std::shared_ptr<const FxEmitter> emitter; std::shared_ptr<const FxParticle> particle; std::shared_ptr<const Texture> picture; std::weak_ptr<const struct Effect> starts; };
/// One whole effect: several kinds of specks that start together or one after another.
struct Effect { std::string name, episode; FxTrack tint0, tint1, zoom; bool loops = false; std::vector<FxEvent> events; /* when the last speck has started and faded */ float length() const; };

/// Every effect of the three games.
class Effects { public: explicit Effects(const Library& lib); /* one file only */ explicit Effects(const Data& file); std::shared_ptr<const Effect> find(const std::string& name, const std::string& episode = "") const; std::vector<std::shared_ptr<const Effect>> all; size_t bare = 0;
private: void add(const Data& d, const std::string& episode); std::map<std::string, std::map<std::string, std::shared_ptr<const Texture>>> pictures; std::map<std::string, std::map<std::string, std::shared_ptr<const Effect>>> named; void finish(); };

/// An effect while it plays.
class Playing {
public:
    Playing(std::shared_ptr<const Effect> e, Matrix at, uint32_t seed, bool again = false, int depth = 0, float size = 1); std::shared_ptr<const Effect> effect; /* where it is; it may move while it plays */ Matrix world; bool on = true;
    void step(float t); bool finished() const; size_t count() const; void show(Vec3 eye, std::vector<Speck>& out) const; /* the space most of it fills while it plays */ std::pair<Vec3, Vec3> reach(float time);
private:
    struct Bit { Vec3 at, go; float age = 0, life = 1; Four r{}, q{}; float grow = 1, pull = 0, slow = 0, angle = 0, frame = 0; Four tint{1, 1, 1, 1}; uint32_t child = 0; }; struct Part { const FxEvent* e; float clock = 0, owed = 0.999f, length = 1, rush = 1, zoom = 1; bool done = false; std::vector<Bit> bits; };
    std::vector<Part> parts; float time = 0; bool again; std::optional<Vec3> last; Dice dice; int depth; float scale; struct Child { uint32_t id; bool held; std::shared_ptr<Playing> run; }; std::vector<Child> children; uint32_t ids = 0; void start(); void tick(float dt);
};

/// Falling rain around the camera. Nothing falls under a roof.
class Rain {
public:
    Rain(); static float amount(Weather w); /* `time` only ever goes forward. `below` finds the first surface under a point; `ground` tells one floor from the next. */ std::vector<Dot> dots(Vec3 eye, double time, Weather w, const std::function<std::optional<float>(Vec3)>& below, const void* ground); static const std::shared_ptr<const Texture>& streak();
private:
    struct Drop { Vec3 at; float wide, tall, pace; }; std::vector<Drop> drops; std::unordered_map<int64_t, float> roofs; const void* over = nullptr;
};
Cloud cloud(std::vector<Speck> specks, const std::vector<Dot>& rain);
} // namespace iv
