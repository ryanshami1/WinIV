// Looks over a game folder and says what it found. It only reads.
#include "more.h"
#include <algorithm>
#include <atomic>
#include <fstream>
#include <iostream>
#include <thread>
int main(int n, char** a) {
    if (n < 2) { std::cout << "winiv-check <game folder> [script to write out]\n"; return 2; }
    try {
        uint64_t memo = 0; iv::Library lib(iv::path(a[1]), memo); iv::Names names(lib); auto model = [&](uint32_t h) { return names.model(h); }; auto word = [&](const iv::Item& i) { return [&names, e = i.episode](const std::string& w) { return names.word(w, e); }; };
        if (n > 2) { for (int k = 2; k < n; k++) { auto i = std::find_if(lib.items.begin(), lib.items.end(), [&](auto& x) { return iv::lower(x.name) == std::string(a[k]) + ".sco"; }); if (i == lib.items.end()) { std::cout << "no such script\n"; return 1; } std::cout << iv::readScript(i->load(), *lib.key, model, word(*i)).text << "\n"; } return 0; }
        size_t count[iv::kinds]{}; for (auto& i : lib.items) count[int(i.kind)]++; std::cout << lib.items.size() << " files in " << lib.archives.size() - 1 << " archives and the game folder, " << lib.problems.size() << " archives can't be read\n"; for (auto& p : lib.problems) std::cout << "  can't read " << p << "\n"; for (int k = 0; k < iv::kinds; k++) std::cout << "  " << iv::title(iv::Kind(k)) << " " << count[k] << "\n";
        std::vector<const iv::Item*> pick; size_t seen[iv::kinds]{}; for (auto& i : lib.items) { size_t every = i.kind == iv::Kind::model || i.kind == iv::Kind::texture ? 40 : i.kind == iv::Kind::audio ? 12 : 1; if (seen[int(i.kind)]++ % every == 0) pick.push_back(&i); }
        std::atomic<size_t> next{0}, models{0}, pictures{0}, triangles{0}, texts{0}, lines{0}, banks{0}, sounds{0}, ogg{0}, tracks{0}, seconds{0}, wrong{0}, scripts{0}, parts{0}, lost{0}, shapes{0}, faces{0}, bad{0}; std::mutex say; std::vector<std::thread> crew;
        for (unsigned t = 0; t < std::max(2u, std::thread::hardware_concurrency()); t++) crew.emplace_back([&] { for (size_t q; (q = next++) < pick.size();) { auto& i = *pick[q]; try {
            if (i.kind == iv::Kind::model) { auto m = iv::openModel(lib, i); models++; triangles += m.triangles(); } else if (i.kind == iv::Kind::texture) pictures += iv::openTextures(i).size();
            else if (iv::extension(i.name) == "gxt") { auto w = iv::Words::open(i.load()); if (!w) throw iv::Problem("no text"); texts++; for (auto& t : w->tables) lines += t.lines.size(); }
            else if (i.kind == iv::Kind::audio) { auto d = i.load(); if (auto b = iv::SoundBank::open(d)) { banks++; for (auto& e : b->entries) { if (e.ogg) { ogg++; continue; } b->decode(e); sounds++; } } else { int w = 0; auto s = iv::openTrack(d, iv::stem(i.name), &w); if (!s) throw iv::Problem("no sound"); tracks++; seconds += size_t(s->seconds()); wrong += size_t(w); } }
            else if (i.kind == iv::Kind::script) { auto s = iv::readScript(i.load(), *lib.key, model, word(i)); scripts++; parts += s.parts; lost += size_t(s.lost); } else if (i.kind == iv::Kind::collision) { faces += iv::openCollision(lib, i).triangles(); shapes++; }
        } catch (const std::exception& e) { bad++; std::lock_guard g(say); std::cout << "  " << i.archive << "/" << i.name << ": " << e.what() << "\n"; } } }); for (auto& c : crew) c.join();
        std::cout << models << " models with " << triangles << " triangles, " << pictures << " pictures\n" << texts << " text files with " << lines << " lines\n" << banks << " banks with " << sounds << " sounds and " << ogg << " in Ogg, " << tracks << " long sounds of " << seconds << " s, " << wrong << " pieces end wrong\n" << scripts << " scripts with " << parts << " parts, " << lost << " values lost\n" << shapes << " collision files with " << faces << " triangles\n" << bad << " problems\n"; return bad ? 1 : 0;
    } catch (const std::exception& e) { std::cout << e.what() << "\n"; return 1; }
}
