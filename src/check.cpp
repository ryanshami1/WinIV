// Looks over a game folder and says what it found. It only reads.
#include "model.h"
#include <algorithm>
#include <iostream>
int main(int n, char** a) {
    if (n < 2) { std::cout << "winiv-check <game folder>\n"; return 2; }
    try {
        uint64_t memo = 0; iv::Library lib(iv::path(a[1]), memo); size_t count[iv::kinds]{}, bad = 0;
        for (auto& i : lib.items) count[int(i.kind)]++;
        std::cout << lib.items.size() << " files in " << lib.archives.size() - 1 << " archives and the game folder, " << lib.problems.size() << " archives can't be read\n";
        for (int k = 0; k < iv::kinds; k++) std::cout << "  " << iv::title(iv::Kind(k)) << " " << count[k] << "\n";
        size_t seen = 0, models = 0, pictures = 0, triangles = 0;
        for (auto& i : lib.items) {
            if (i.kind != iv::Kind::model && i.kind != iv::Kind::texture) continue; if (seen++ % 40) continue;
            try { if (i.kind == iv::Kind::model) { auto m = iv::openModel(lib, i); models++; triangles += m.triangles(); } else pictures += iv::openTextures(i).size(); }
            catch (const std::exception& e) { bad++; std::cout << "  " << i.archive << "/" << i.name << ": " << e.what() << "\n"; }
        }
        std::cout << models << " models with " << triangles << " triangles and " << pictures << " pictures opened, " << bad << " problems\n"; return bad ? 1 : 0;
    } catch (const std::exception& e) { std::cout << e.what() << "\n"; return 1; }
}
