// WinIV: opens every page of the game's internet, runs its script, lays it out and draws it, all without changing anything.
//   winiv-webcheck "<game folder>" [--save <file>] [--from TLAD/] [--page <address> <picture.ppm> [link,link…]]
#include "web.h"
#include <chrono>
#include <fstream>
#include <iostream>
using namespace iv;
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void settle(Cafe& c, double& t) { for (int i = 0; i < 40; i++) { t += 0.1; c.step(t); if (!c.waiting && i > 5) break; } }
int main(int n, char** a) {
    if (n < 2) return 2; std::vector<std::string> w(a + 2, a + n); auto option = [&](const char* k) { auto i = std::find(w.begin(), w.end(), k); return i == w.end() || i + 1 == w.end() ? std::string() : i[1]; }; uint64_t memo = 0; auto lib = std::make_shared<Library>(path(a[1]), memo); Data save; if (auto s = option("--save"); !s.empty()) save = readAll(path(s)); auto kept = save.empty() ? nullptr : &save;
    if (auto i = std::find(w.begin(), w.end(), "--page"); i != w.end() && w.end() - i > 2) {
        auto world = std::make_shared<WebWorld>(lib, option("--from")); Cafe c(world, kept, 7); double t = 1; settle(c, t); if (i[1] != "desktop") c.visit(i[1]); settle(c, t); if (w.end() - i > 3 && i[3].compare(0, 2, "--")) { std::string l; for (char k : i[3] + ",") if (k == ',') { std::cout << (l == "end" ? c.key(Cafe::Key::end), true : c.follow(l) ? true : false) << " " << l << "\n"; settle(c, t); l.clear(); } else l += k; }
        Photo p(1280, 720); double s = now(); c.draw(p); std::cout << c.address << ", drawn in " << int((now() - s) * 1000) << " ms, " << c.sheet.height << " high\n"; std::ofstream o(path(i[2]), std::ios::binary); o << "P6 1280 720 255\n"; for (size_t k = 0; k < p.rgba.size(); k += 4) o.write(reinterpret_cast<char*>(&p.rgba[k]), 3); for (auto& q : c.sheet.items) if (q.kind == WebSheet::Item::Kind::image && !world->picture(q.own)) std::cout << "no picture " << q.own << "\n"; return 0;
    }
    int bad = 0; for (std::string from : {"", "TLAD/", "TBoGT/"}) {
        if (!WebWorld::has(*lib, from)) continue; double s = now(), slow = 0; auto world = std::make_shared<WebWorld>(lib, from); auto c = std::make_unique<Cafe>(world, kept, 7); double t = 1; settle(*c, t); int pages = 0, scripts = 0, blank = 0; std::set<std::string> lost, dead; auto all = world->all(); Photo p(640, 360); if (world->letters.ready() == false) { std::cout << "no letters\n"; bad++; }
        for (auto& f : all) { auto ad = f + ".html"; auto q = world->page(ad); if (!q) { std::cout << "can't read " << f << "\n"; bad++; continue; } pages++; std::map<std::string, std::string> filled; if (auto x = world->script(ad, c->memory, {}, ad)) { scripts++; x->run(); x->run(); if (!x->trouble.empty()) { std::cout << f << ": " << x->trouble << "\n"; bad++; } filled = x->filled; c->memory->next(); } double b = now(); auto l = world->sheet(*q, ad, *c->memory, filled); l.draw(p, world->letters, [&](const std::string& k) { return world->picture(k); }, .75, .5625, 0, {80, 0, 480, 360}, ""); slow = std::max(slow, now() - b); if (l.items.empty()) blank++; for (auto& i : l.items) { if (i.kind == WebSheet::Item::Kind::image && !world->picture(i.own)) lost.insert(i.own); if (!i.link.empty() && isalpha(uint8_t(i.link[0])) && lower(i.link) != "back" && !world->exists(world->full(i.link, ad))) dead.insert(i.link); if (!std::isfinite(i.at.x + i.at.y + i.at.w + i.at.h)) { std::cout << f << ": a place that is no number\n"; bad++; break; } } }
        // Walking around, as a player would.
        int went = 0; for (auto start : {WebWorld::home, WebWorld::mail}) { c->visit(start); settle(*c, t); for (int i = 0; i < 12; i++) { std::vector<std::string> l; for (auto& k : c->sheet.items) if (!k.link.empty()) l.push_back(k.link); if (l.empty()) break; c->follow(l[size_t(i * 7) % l.size()]); settle(*c, t); went++; } } if (!c->can(-1)) { std::cout << "no way back\n"; bad++; }
        std::cout << (from.empty() ? "GTA IV" : from) << ": " << pages << " pages, " << scripts << " with a script, " << blank << " blank, " << lost.size() << " missing pictures, " << dead.size() << " links to nowhere, " << went << " clicks, " << c->memory->emails() << " emails, slowest page " << int(slow * 1000) << " ms, " << int(now() - s) << " s\n"; for (auto& k : lost) std::cout << "  no picture " << k << "\n"; if (std::count(w.begin(), w.end(), "--links")) for (auto& k : dead) std::cout << "  nowhere " << k << "\n";
    }
    std::cout << (bad ? "PROBLEMS" : "all good") << "\n"; return bad ? 1 : 0;
}
