// WinIV: the streets. Where cars and boats can go, when the lights change, who lives where, and the ground under everything.
#pragma once
#include "cutscene.h"
#include <random>

namespace iv {
using Dice = std::mt19937; float between(Dice& d, float a, float b); int pick(Dice& d, int n);

/// The game's own map of its streets: points joined by links that know their lanes and traffic lights.
class Roads {
public:
    struct Node { Vec3 at; int first = 0, count = 0; bool boat = false; };
    /// `out` lanes lead from `from` to `to`, `back` lanes the other way. `light`: 0 none, 1 on a street running north-south, 2 east-west.
    struct Link { int from = 0, to = 0, out = 0, back = 0, light = 0; float length = 0; bool stops = false; };
    struct Way { Vec3 at; int light = 0; }; struct Lane { int link = 0, lane = 0; float along = 0; };
    Roads() = default;
    /// The files are nodes0.nod and so on, by number. With `boats`, the ways over the water instead of the streets.
    explicit Roads(const std::map<int, Data>& files, bool boats = false); static std::map<int, Data> files(const Library& lib, const std::string& episode);
    std::vector<Node> nodes; std::vector<Link> links; /* places the game keeps for people who hang around */ std::vector<int> spots;
    static constexpr float wide = 5.4f; static Vec3 right(Vec3 d) { return {d.y, -d.x, 0}; }
    int back(int l) const; std::vector<int> around(Vec3 p, float r) const; Vec3 along(int l) const;
    /// How far right of the line through the points a lane's middle is.
    float side(int l, int lane) const;
    /// The lane closest to a point, going the way `facing` points if there is a choice.
    std::optional<Lane> lane(Vec3 p, const Vec3* facing = nullptr, float within = 14) const;
    /// Every lane passing a point, one for each street and direction.
    std::vector<Lane> lanes(Vec3 p, float within) const;
    /// A sensible next street, mostly straight on. -1 at the end of the map.
    int next(int l, Dice& d) const; int lane(int from, int lane, int to) const;
    /// Points through a street, leaving room at both ends for the turn.
    std::vector<Way> points(int l, int lane, float from, float trim0, float trim1) const; float corner(int l, int m) const;
    /// The way by road between two lanes. Empty when there is none.
    std::vector<Way> route(Lane a, const std::vector<Lane>& ends) const;
private:
    static constexpr float cell = 50; std::unordered_map<int64_t, std::vector<int>> grid; static int64_t key(int x, int y) { return (int64_t(x) << 32) ^ uint32_t(y); } float ahead(int l) const;
};

/// Traffic lights take turns: north-south, then east-west. 0 red, 1 yellow, 2 green.
int signal(int light, double time);

/// The game's tables of how busy each neighbourhood is and which people and cars belong there.
class Population {
public:
    struct Mix { int people = 20, cars = 14; std::vector<std::pair<int, int>> groups; };
    Population() = default; Population(const std::string& cycle, const std::string& pedGroups, const std::string& carGroups);
    std::vector<std::vector<std::string>> people, cars; Mix mix(const std::string& place, float hour) const; static std::string choose(const Mix& m, const std::vector<std::vector<std::string>>& lists, Dice& d); size_t zones() const { return table.size(); }
private:
    std::map<std::string, std::vector<std::vector<int>>> table;
};

/// The neighbourhoods: a box and a name each.
struct Zone { float x0, y0, x1, y1; std::string name, area; }; std::vector<Zone> zones(const std::string& info, const std::function<std::string(const std::string&)>& words); std::string nearest(const std::vector<Zone>& z, float x, float y);

/// The solid surfaces around a point, sorted into squares, for finding what a click hits and where feet go.
class Ground {
public:
    static constexpr float reach = 170; Vec3 middle; Ground(const std::vector<Standing>& city, Vec3 eye); size_t count() const { return a.size(); }
    struct Hit { float away = 0; Vec3 normal; };
    /// The first surface along a line: how far, and which way it faces.
    std::optional<Hit> hit(Vec3 from, Vec3 dir, float most) const; std::optional<float> below(Vec3 p, float most = 400) const;
private:
    static constexpr float cell = 4; static constexpr int side = 86; std::vector<Vec3> a, b, c; std::vector<uint32_t> start, list; float x0 = 0, y0 = 0;
};
} // namespace iv
