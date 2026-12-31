// WinIV: the light of the city by hour and weather, its street lamps and its water.
#pragma once
#include "anim.h"
#include <array>

namespace iv {
using Four = std::array<float, 4>;
enum class Weather { clear, sunny, windy, cloudy, rain, drizzle, fog, storm }; constexpr int weathers = 8; const char* title(Weather w);
/// How much of the sky is cloud, and how far one can see. The game's scripts hold these, not its tables.
float cover(Weather w); float sight(Weather w);
/// The light at one moment, in the game's own units. The defaults are a plain noon, for when there is no table.
struct Daylight {
    Vec3 ambient0{1.1f, 1.2f, 1.4f}, ambient1{0.5f, 0.5f, 0.5f}, sun{6, 5.6f, 5}, corona{1, 0.9f, 0.7f}, sky{0.12f, 0.24f, 0.45f}, west{0.5f, 0.6f, 0.7f}, east{0.5f, 0.6f, 0.7f}, edge{1, 1, 1}, cloud{0.7f, 0.7f, 0.7f}, correct{1, 1, 1};
    Four water{0.1f, 0.16f, 0.18f, 0.8f}; float sunSize = 0.1f, sunPower = 10, skyPower = 5, skyExposure = 1, azimuthHeight = 2.5f, azimuthStrength = 0.8f, fogStart = 100, exposure = 0.3f, threshold = 1, grey = 0.55f, bloom = 0.5f, least = 0.4f, most = 4;
    /// Strength of colour, contrast and gamma, close by and in the distance.
    Vec3 close{0.8f, 1, 1}, distant{0.8f, 1, 1}; float depth0 = 16, depth1 = 128;
};
/// Reads the game's own table (timecyc.dat).
class TimeCycle {
public:
    static std::shared_ptr<const TimeCycle> read(const std::string& text); Daylight at(float hour, Weather w) const;
    /// Which way the main light comes from: the sun from six to about eight in the evening, then the moon.
    static Vec3 sun(float hour);
    /// 1 while street lamps and windows are lit.
    static float night(float hour);
private:
    std::vector<std::vector<float>> rows;
};
/// The game's sheets of water (water.dat) as corners of triangles, carried on to the horizon.
std::vector<Four> water(const std::string& text);

/// Far streets by night (distantlights.dat): two for each stretch of road, where it begins and its length, where it ends and a number of its own.
std::vector<Four> farStreets(const std::string& file);

/// A lamp stored in a model.
struct Lamp { Vec3 at, aim, color; float range = 0, power = 0, corona = 0, cone = 0; bool spot = false, signal = false; };
std::vector<Lamp> lamps(const Resource& r, size_t drawable);
/// Lamps on things that break: each belongs to a piece.
std::vector<Lamp> pieceLamps(const Resource& r, const Skeleton& s);
/// A lamp where it stands. The last of each four: how far it reaches, how big it glows (from 100 on it burns by day too, from 1000 on it is a traffic light), and the edge of its cone (above 1: all round).
struct Glow { Four at{}, color{}, aim{}; static Glow of(const Lamp& l, const Matrix& m, bool always); };
/// The lamps of a neighbourhood sorted into squares, so that each spot only looks at the few that reach it.
struct LampGrid {
    static constexpr float cell = 16; static constexpr int side = 48, deep = 16; std::vector<Glow> lights; std::vector<uint16_t> cells; /* what all lamps together give a place: light thrown back by streets and walls */ std::vector<Four> haze; float x = 0, y = 0;
    LampGrid() = default; LampGrid(std::vector<Glow> all, Vec3 middle);
};
} // namespace iv
