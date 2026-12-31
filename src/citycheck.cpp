// Looks at the game's streets, neighbourhoods and ground without drawing. Nothing in the game changes.
#include "roads.h"
#include "mods.h"
#include <chrono>
#include <cmath>
#include <iostream>
using namespace iv;
static std::string slurp(const fs::path& p) { try { auto d = readAll(p); return {d.begin(), d.end()}; } catch (...) { return ""; } }
int main(int n, char** a) {
    if (n < 2) { std::cout << "winiv-citycheck <game folder>\n"; return 2; } int bad = 0; auto say = [&](bool ok, const std::string& s) { bad += !ok; std::cout << (ok ? "ok   " : "BAD  ") << s << std::endl; };
    auto now = [] { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }; auto num = [](double v) { char b[32]; snprintf(b, sizeof b, "%.1f", v); return std::string(b); };
    try {
        uint64_t memo = 0; Library lib(path(a[1]), memo); Dice d(4); double t = now(); auto f = Roads::files(lib, ""); Roads r(f), w(f, true); size_t lights = 0, stops = 0; for (auto& l : r.links) { lights += l.light != 0; stops += l.stops; }
        say(r.nodes.size() > 10000 && r.links.size() > 20000 && w.links.size() > 100 && r.spots.size() > 100 && stops > 100, std::to_string(r.nodes.size()) + " points, " + std::to_string(r.links.size()) + " streets, " + std::to_string(w.links.size()) + " ways for boats, " + std::to_string(stops) + " of " + std::to_string(lights) + " lights, " + std::to_string(r.spots.size()) + " places to hang around, " + num(now() - t) + " s");
        { int open = 0, ends = 0; for (int l = 0; l < int(r.links.size()); l++) if (r.links[size_t(l)].out) { open++; ends += r.next(l, d) < 0; } say(ends * 200 < open, std::to_string(ends) + " of " + std::to_string(open) + " lanes lead nowhere, like driveways"); }
        { int found = 0, tried = 0; double t1 = now(); while (tried < 12) { int x = pick(d, int(r.links.size())), y = pick(d, int(r.links.size())); if (!r.links[size_t(x)].out || !r.links[size_t(y)].out) continue; tried++; auto p = r.route({x, 0, 0}, {{y, 0, 1}}); found += p.size() > 1; } say(found >= 10, std::to_string(found) + " of 12 routes across town, " + num((now() - t1) * 1000 / 12) + " ms each"); }
        auto data = lib.root / "common" / "data"; Population p(slurp(data / "popcycle.dat"), slurp(data / "pedgrp.dat"), slurp(data / "cargrp.dat")); auto z = zones(slurp(data / "info.zon"), [](const std::string& s) { return s; }); say(p.zones() > 40 && p.people.size() > 20 && p.cars.size() > 20 && z.size() > 50, std::to_string(p.zones()) + " neighbourhoods, " + std::to_string(p.people.size()) + " groups of people, " + std::to_string(p.cars.size()) + " of cars, " + std::to_string(z.size()) + " zones");
        { auto m = p.mix("downtown", 12); size_t known = 0; for (int i = 0; i < 60; i++) { auto c = Population::choose(m, p.cars, d), q = Population::choose(m, p.people, d); known += lib.find(c + ".wft", "") && lib.find(q + ".wdd", ""); } say(known > 50, std::to_string(known) + " of 60 picks have models"); }
        { t = now(); Depot depot(lib); auto& world = depot.world(""); Vec3 eye{30, 480, 18}; std::vector<Standing> city; std::map<const MapObject*, std::vector<Matrix>> by; for (auto& i : world.around({eye}, 240, 300)) by[i.object].push_back(i.at); std::vector<std::pair<const MapObject*, std::vector<Matrix>>> l(by.begin(), by.end()); city.resize(l.size()); together(l.size(), [&](size_t i) { city[i] = {depot.get(*l[i].first, ""), l[i].second, false}; }); double t1 = now(); Ground g(city, eye); double t2 = now(); int on = 0, all = 0; float off = 0;
            for (int k : r.around(eye, 140)) { auto q = r.nodes[size_t(k)]; if (q.boat || !q.count) continue; all++; auto y = g.below(q.at + Vec3{0, 0, 2}, 5); if (y) { on++; off += std::abs(*y - q.at.z); } } say(all > 10 && on * 10 >= all * 9 && off / float(std::max(1, on)) < 0.4f, std::to_string(on) + " of " + std::to_string(all) + " street points have ground under them, " + num(off / float(std::max(1, on)) * 100) + " cm off, " + std::to_string(g.count()) + " triangles, sorted in " + num(t2 - t1) + " s"); }
    } catch (const std::exception& e) { say(false, e.what()); } std::cout << (bad ? "something is wrong\n" : "all good\n"); return bad ? 1 : 0;
}
