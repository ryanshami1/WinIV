// Makes changed versions of the game's own files in memory and reads them back. It writes nothing into the game.
#include "edit.h"
#include "mods.h"
#include <atomic>
#include <cmath>
#include <iostream>
#include <thread>
using namespace iv;
int main(int n, char** a) {
    if (n < 2) { std::cout << "winiv-editcheck <game folder> [folder for a few written files]\n"; return 2; }
    try {
        uint64_t memo = 0; Library lib(path(a[1]), memo); std::vector<const Item*> pick; size_t t = 0; for (auto& i : lib.items) { auto e = extension(i.name); if (e == "gxt" || i.kind == Kind::text || (e == "wtd" && t++ % 60 == 0)) pick.push_back(&i); }
        std::atomic<size_t> next{0}, gxt{0}, texts{0}, other{0}, pics{0}, bad{0}, was{0}, now{0}; std::mutex say; double worst = 1e9, sum = 0; std::string which; std::vector<std::thread> crew; auto wrong = [&](const Item& i, const std::string& s) { bad++; std::lock_guard g(say); std::cout << "BAD  " << i.archive << "/" << i.name << ": " << s << "\n"; };
        for (unsigned c = 0; c < std::max(2u, std::thread::hardware_concurrency() - 1); c++) crew.emplace_back([&] { for (size_t q; (q = next++) < pick.size();) { auto& i = *pick[q]; try { Data d = i.load(); auto e = extension(i.name);
            if (e == "gxt") { gxt++; auto w = Words::open(d); if (!w) { wrong(i, "not read"); continue; } if (w->data() != d) wrong(i, "not the same when written again"); auto& l = w->tables.back().lines.back(); l.text = "changed \xC3\xA9 ~n~ and longer than it was before"; auto z = Words::open(w->data()); if (!z || z->tables.size() != w->tables.size() || z->tables.back().lines.back().text != l.text || z->tables[0].lines[0].text != w->tables[0].lines[0].text) wrong(i, "a changed line"); }
            else if (e == "wtd") { auto r = openTextures(i); size_t done = 0; for (auto& x : r) { if (done++ == 2) break; Rgba p{x.width, x.height, x.pixels()}; auto f = replaceTexture(d, x.name, p); was += d.size(); now += f.size(); auto s = Resource::open(f); if (!s) { wrong(i, "not read again"); break; } auto all = textures(*s); size_t same = 0; for (auto& [k, y] : all) { for (auto& o : r) if (o.name == y.name) { if (y.name == x.name) { auto g = y.pixels(); double err = 0; size_t m = 0; for (size_t k2 = 0; k2 < g.size(); k2++) { if (k2 % 4 != 3 && x.format == DXT1 && !p.dots[k2 | 3]) continue; double v = double(g[k2]) - p.dots[k2]; err += v * v; m++; } double db = 10 * std::log10(65025 / std::max(err / double(std::max<size_t>(m, 1)), 0.01)); pics++; std::lock_guard l(say); sum += db; if (db < worst) { worst = db; which = i.name + "/" + x.name + " " + x.formatName(); } } else same += y.data == o.data; } } if (same + 1 != r.size()) wrong(i, "another picture changed"); if (n > 2 && q % 40 == 0) writeAll(path(a[2]) / path(std::to_string(q) + ".wtd"), f); } }
            else { auto s = editable(d); if (!s) { other++; continue; } texts++; if (edited(d, *s) != d) wrong(i, "not the same when written again"); auto more = edited(d, "first\n" + *s + "\nlast"); if (more.size() < d.size() + 11) wrong(i, "a change"); }
        } catch (const std::exception& x) { wrong(i, x.what()); } } }); for (auto& c : crew) c.join();
        std::cout << gxt << " files of game text, " << texts << " text files, " << other << " that aren't text, " << pics << " pictures: on average " << sum / double(std::max<size_t>(pics, 1)) << " dB, worst " << worst << " (" << which << "), packed to " << double(now) / double(std::max<size_t>(was, 1)) << " of the size\n" << (bad ? "something is wrong\n" : "all good\n"); return bad ? 1 : 0;
    } catch (const std::exception& e) { std::cout << "BAD  " << e.what() << "\n"; return 1; }
}
