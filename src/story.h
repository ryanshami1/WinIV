// WinIV: cutscenes made by the player. Who is where and doing what at which moment, where the camera is, what is said and heard. Kept in the same files as MacIV's.
#pragma once
#include "anim.h"
#include "json.h"
#include <set>

namespace iv {
/// Something the player put in the city: a car, a person, an object or an effect.
struct Added {
    enum class Kind { car, person, object, effect }; std::string id; Kind kind = Kind::car; std::string model, episode; Vec3 at; float turn = 0; std::vector<int> paint; int style = 0; std::string act = "stand";
    /// How a car gets around: "park", "auto" (by itself, on the road) or "path", along `route`.
    std::string drive; std::vector<Vec3> route; /* limbs turned by hand: each bone's own rotation */ std::map<std::string, Quat> limbs; bool operator==(const Added& o) const; Json json() const; static std::optional<Added> read(const Json& j);
};
std::string newId();

struct Story {
    struct Key { std::string id; double time = 0; Vec3 at; float turn = 0; std::string act = "stand"; std::map<std::string, Quat> limbs; };
    /// `glide` moves the camera here from the shot before instead of cutting to it.
    struct Shot { std::string id; double time = 0; Vec3 eye; float yaw = 0, pitch = 0, fov = 45; bool glide = false; };
    struct Line { std::string id; double time = 0, length = 3; std::string text; };
    /// A sound: from someone in the scene, or over everything.
    struct Cue { std::string id; double time = 0, length = 1; std::string sound, title; float volume = 1; std::string who; };
    std::string id, title = "untitled scene", episode; double length = 10; float hour = 17.4f; int weather = 0; std::optional<Vec3> eye; float yaw = 0, pitch = 0; std::vector<Added> things; std::map<std::string, std::vector<Key>> keys; std::vector<Shot> shots; std::vector<Line> lines; std::vector<Cue> cues;
    std::string write() const; static std::optional<Story> read(const std::string& s); /* all in a folder, by title; files that can't be read are left out */ static std::vector<Story> saved(const fs::path& folder); void save(const fs::path& folder) const; fs::path file(const fs::path& folder) const { return folder / path(id + ".json"); }

    static constexpr double close = 0.04; void put(Key k, const std::string& thing); void put(Shot s); void remove(const std::string& id); void move(const std::string& id, double t); /* the last moment something happens */ double last() const;
    /// What a person does between two keys. Someone who has somewhere to go walks or runs there by themself, and does the rest with the upper body.
    struct Stance { std::string legs, upper; double since = 0; float gone = 0; bool moving = false; }; struct State { Vec3 at; float turn = 0; Stance now; std::optional<Stance> before; float fade = 0; std::map<std::string, std::pair<Quat, float>> limbs; bool moving = false; };
    State state(const Added& a, double t) const; struct Look { Vec3 eye; float yaw, pitch, fov; }; std::optional<Look> view(double t) const; std::string line(double t) const;
};
} // namespace iv
