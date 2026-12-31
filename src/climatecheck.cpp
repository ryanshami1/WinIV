// Tries the sliders on the game's own tables, without changing them. `--out <folder>` keeps what they would become.
#include "climate.h"
#include "town.h"
#include <chrono>
#include <iostream>
using namespace iv;
int main(int n, char** a) {
    if (n < 2) { std::cout << "winiv-climatecheck <game folder> [--out <folder>]\n"; return 2; } int bad = 0; auto say = [&](bool ok, const std::string& s) { bad += !ok; std::cout << (ok ? "ok   " : "BAD  ") << s << "\n"; };
    try { uint64_t memo = 0; Library lib(path(a[1]), memo); fs::path to = n > 3 ? path(a[3]) : fs::path(); say(Climate().writes(lib).empty(), "no sliders moved, nothing changed");
        for (auto& [name, c] : Climate::presets()) { auto w = c.writes(lib); bool same = Climate::read(c.write()) == c, fine = !w.empty(); for (auto& x : w) { for (auto& i : lib.items) if (!i.entry && i.name == x.name) { auto d = i.load(); auto lines = [](const Data& q) { return std::count(q.begin(), q.end(), uint8_t(10)); }; fine = fine && lines(d) == lines(*x.data); } if (!to.empty()) { auto f = to / path(name) / path(lower(x.name)); fs::create_directories(f.parent_path()); writeAll(f, *x.data); } } say(fine && same, name + ": " + std::to_string(w.size()) + " tables, saved and read back"); }
        // The same corner as it is, and as a ghost town.
        Depot depot(lib); auto fill = [&](const Climate* c) { Town t(depot, "", {}, 5); t.eye = {30, 480, 16}; t.hour = 14; if (c) { auto g = [&](Climate::Table q) { return c->apply(q, depot.loose(Climate::file(q))); }; t.living(g(Climate::Table::light), g(Climate::Table::streets)); } auto from = std::chrono::steady_clock::now(); int k = 0; for (int i = 0; i < 4000 && k < 5; i++) { t.step(0.005f); t.cast(0); std::this_thread::sleep_for(std::chrono::milliseconds(3)); if (std::chrono::steady_clock::now() - from > std::chrono::seconds(20)) break; k = t.settled() && i > 400 ? k + 1 : 0; } return std::tuple{t.cars.size(), t.walkers.size(), t.cycle->at(14, Weather::clear)}; };
        auto [c0, p0, d0] = fill(nullptr); auto [c1, p1, d1] = fill(&Climate::presets()[1].second); auto [c2, p2, d2] = fill(&Climate::presets()[2].second); say(c1 * 4 < c0 && p1 * 3 < p0 && c0 > 8, std::to_string(c0) + " cars and " + std::to_string(p0) + " people, as a ghost town " + std::to_string(c1) + " and " + std::to_string(p1)); say(length(d2.sun) > length(d0.sun) * 1.3f && d1.fogStart < d0.fogStart, "the light in the picture follows the sliders");
    } catch (const std::exception& e) { say(false, e.what()); } std::cout << (bad ? "something is wrong\n" : "all good\n"); return bad ? 1 : 0;
}
