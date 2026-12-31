// WinIV: everything there is to hear. The names of the game's sounds, a mixer, mouths that move with a voice, and what can be heard from where the camera is.
#pragma once
#include "more.h"
#include "town.h"
#include <condition_variable>
#include <deque>
#include <list>
#include <mutex>
#include <random>

namespace iv {
/// The game's own sound tables: they give back the names that the sound archives only keep as number codes.
class SoundNames {
public:
    explicit SoundNames(const fs::path& root); std::unordered_map<uint32_t, std::string> words, banks; /* the sounds every car makes: engine loops, horn, doors */ std::map<std::string, std::vector<uint32_t>> cars;
    /// The recordings a named sound ends up playing.
    std::vector<uint32_t> waves(uint32_t h, int depth = 0) const; /* its bytes in the table, or nothing, and the other sounds it is made of */ const Data* made(uint32_t h) const { auto i = body.find(h); return i == body.end() ? nullptr : &i->second; } std::vector<uint32_t> parts(uint32_t h) const;
private:
    std::unordered_map<uint32_t, Data> body;
};
/// Something to hear: what the game's characters say, its music, places and effects, and the player's own files.
struct Noise { enum class Kind { line, voice, effect, place, music, mine }; std::string id, title, detail; Kind kind = Kind::line; double length = 0; /* its title is what is said */ bool said = false; };
class Shelf {
public:
    static constexpr int kinds = 6; using Opener = std::function<std::optional<Sound>(const fs::path&)>;
    /// `open` reads a sound file of the player's own, which are kept in `mine`.
    Shelf(const Library& lib, const fs::path& mine, Opener open); ~Shelf(); Shelf(const Shelf&) = delete;
    std::vector<Noise> lists[kinds]; /* what each person can say, by the name of their voice: places in the lists */ std::map<std::string, std::vector<Noise>> voices; const SoundNames names; std::vector<Noise> own() const { std::lock_guard g(lock); return lists[5]; }
    void readMine(); /* copies a sound file in, so that scenes keep working when the original moves */ Noise bring(const fs::path& p);
    /// The recording behind a name of the game, or nothing.
    std::string effect(const std::string& name) const; struct Engine { std::string idle, low, high, horn; }; Engine engine(const std::string& model) const; /* what this person can say, in their own voice where the game recorded one */ std::string voice(const std::string& model) const;
    std::shared_ptr<const Sound> read(const std::string& id); /* the sound if it is ready; otherwise it is read in the background */ std::shared_ptr<const Sound> fetch(const std::string& id); bool missing(const std::string& id) const { std::lock_guard g(lock); return gone.count(id) > 0; } void later(std::function<void()> f);
private:
    struct Spot { /* a copy, so that this may outlive the list of files */ std::shared_ptr<const Entry> entry; uint32_t hash = 0; bool bank = false; std::string name; }; std::string first(uint32_t h) const; void hands();
    std::unordered_map<std::string, Spot> spots; std::unordered_map<uint32_t, std::string> waveAt; fs::path mine; Opener opener; mutable std::mutex lock; mutable std::map<std::string, Engine> engines; mutable std::map<std::string, std::string> speaks, through; struct Kept { std::shared_ptr<const Sound> sound; std::list<std::string>::iterator at; }; std::unordered_map<std::string, Kept> kept; std::list<std::string> order; size_t held = 0; std::set<std::string> asked, gone; std::vector<std::thread> crew; std::deque<std::function<void()>> jobs; std::condition_variable bell; bool stop = false;
};

/// Adds up many sounds at once. The same code plays the city live and writes the sound of a saved video.
class Mixer {
public:
    static constexpr int rate = 48000; struct Aim { float left = 0, right = 0; double speed = 1; /* 1 is clear, less is muffled */ float clear = 1; };
    /// Starts a sound. `from` is in seconds; a negative one waits that long first. `soft` fades it in. Nought when there are too many.
    int start(std::shared_ptr<const Sound> s, Aim a, bool loop = false, bool mono = true, double from = 0, bool soft = false); void aim(int id, Aim a); void end(int id); void place(int id, double t); std::optional<double> time(int id) const; std::set<int> playing() const; size_t count() const { std::lock_guard g(lock); return voices.size(); } void clear() { std::lock_guard g(lock); voices.clear(); }
    std::atomic<float> volume{1}; void render(float* left, float* right, int n);
private:
    struct Voice { int id; std::shared_ptr<const Sound> sound; bool loop, mono; double at; Aim aim; float l, r; double speed; float a = 0, b = 0; bool dying = false, over = false; }; static void add(Voice& v, float* L, float* R, int n, float ease); std::vector<Voice> voices; int next = 1; float now = 1; mutable std::mutex lock;
};

/// How a mouth moves through a recording. The game's files don't say which sound is spoken when, so it is worked out by listening:
/// how loud the voice is opens the mouth, and how bright or dark it sounds picks one of the game's own mouth shapes: a, e, ouwq, lth, s, fv, mbp.
struct Mouth { static constexpr int shapes = 7; static constexpr double rate = 60; std::vector<std::array<float, 7>> steps; Mouth() = default; explicit Mouth(const Sound& s); std::vector<float> at(double t) const; };

/// What can be heard in a town: the city, everyone in it, and the sounds of a scene.
class Ears {
public:
    Ears(Town& t, std::shared_ptr<Shelf> s) : town(t), shelf(std::move(s)) {} std::shared_ptr<Shelf> shelf_() const { return shelf; } Mixer mixer; /* for saved videos: read every sound before going on, so that nothing is missing */ bool patient = false;
    void hear(double dt, Weather w); /* a sound chosen from the list, played on its own */ void test(std::shared_ptr<const Sound> s, const std::string& id); void hush(); std::string trying() const;
private:
    using Aim = Mixer::Aim; struct Motor { float rpm = 0.15f, speed = 0; Vec3 at; bool honked = false; int seen = 0; }; struct Walk { Vec3 at; float gone = 0; bool left = false; int seen = 0; }; struct Once { int voice; float gain; std::optional<Vec3> at; std::string who; float clear, reach; double speed; };
    Town& town; std::shared_ptr<Shelf> shelf; std::map<std::string, int> held; std::set<std::string> used; std::vector<Once> once; std::map<std::string, Motor> motors; std::map<std::string, Walk> walks; std::set<int> alive; std::map<std::string, Vec3> spots; int tick = 0; double bird = 1, chat = 3, thunder = 4, distant = 9, clock = 0, looked = -9; std::map<std::string, double> talking; struct Speaking { std::string sound; double from, length; }; std::map<std::string, Speaking> speaking; Vec3 eye, right{1, 0, 0}, front{0, 1, 0}; std::optional<float> toSea; Weather sky = Weather::clear; std::pair<std::string, int> trial{"", 0}; std::minstd_rand dice{7};
    struct Mouths { std::mutex lock; std::map<std::string, std::shared_ptr<Mouth>> done; std::set<std::string> asked; }; std::shared_ptr<Mouths> mouths = std::make_shared<Mouths>();
    float between(float a, float b) { return a + (b - a) * float(dice() % 100000) / 100000.f; } int one(int n) { return int(dice() % uint32_t(std::max(1, n))); } std::shared_ptr<const Sound> sound(const std::string& id) { return id.empty() ? nullptr : patient ? shelf->read(id) : shelf->fetch(id); }
    Aim aim(float g, std::optional<Vec3> p, float close = 5, float reach = 90, double speed = 1, float clear = 1) const; void hold(const std::string& key, const std::string& id, Aim a, std::optional<double> at = {}, bool loop = true, bool mono = true); void play(const std::string& id, float g, std::optional<Vec3> p, const std::string& who = "", float close = 4, float reach = 60, double speed = 1, float clear = 1, double wait = 0); void honk(const std::string& id, Vec3 p, float g, float close = 9, float reach = 160, float clear = 1);
    void air(double dt); void traffic(float dt, bool playing); void people(float dt); void talk(); std::shared_ptr<Mouth> mouth(const std::string& id);
};
} // namespace iv
