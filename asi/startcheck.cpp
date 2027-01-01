// Tries WinIVStart.asi's two changes on a made-up game: the same few instructions in the same places, around stand-ins for the game's functions.
#include "start.h"
#include <cstdio>
#include <initializer_list>
static int menuSaid = -1, scans = 0, answer = 0; static void __cdecl fakeMenu(int s) { menuSaid = s; } static int __cdecl fakeSaves() { scans++; return answer; }
static void put(uint8_t* p, std::initializer_list<uint8_t> l) { for (auto b : l) *p++ = b; }
static void jump(uint8_t* p, const void* to) { *p = 0xE9; auto d = int32_t(reinterpret_cast<intptr_t>(to) - reinterpret_cast<intptr_t>(p + 5)); std::memcpy(p + 1, &d, 4); }
int main() {
    int bad = 0; auto say = [&](bool ok, const char* s) { bad += !ok; std::printf("%s %s\n", ok ? "ok  " : "BAD ", s); }; const size_t size = 0x18B2000; auto g = static_cast<uint8_t*>(VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)); if (!g) return 2;
    say(!start::install(g, size) && !start::install(g, 0x1000), "another program is left alone");
    std::memcpy(g + start::menuAt, start::menuCode, sizeof start::menuCode); g[start::menuAt + sizeof start::menuCode] = 0xC3; std::memcpy(g + start::savesAt, start::savesCode, sizeof start::savesCode);
    // Where the game goes from there: 7 is a new game, 5 loads a save, 0 looks again.
    put(g + 0x945A7, {0xB8, 7, 0, 0, 0, 0xC3}); put(g + 0x94567, {0xB8, 5, 0, 0, 0, 0xC3}); put(g + 0x944F4, {0xB8, 0, 0, 0, 0, 0xC3}); jump(g + 0x3BDD80, reinterpret_cast<void*>(&fakeMenu)); jump(g + 0x45C390, reinterpret_cast<void*>(&fakeSaves));
    auto settle = reinterpret_cast<void(__cdecl*)()>(g + 0x7D255); auto look = reinterpret_cast<int(__cdecl*)()>(g + start::savesCall);
    g[start::savesAt + 8] ^= 1; say(!start::install(g, size) && g[start::menuCall + 1] == 0x24, "a game changed by another mod is left alone"); g[start::savesAt + 8] ^= 1;
    settle(); say(menuSaid == 0, "without it the menu stays"); answer = 2; say(look() == 5, "without it the newest save loads");
    say(start::install(g, size), "goes in"); g[start::episodeGiven] = 1; g[start::episode] = 2; settle(); say(menuSaid == 6, "the first menu goes on"); settle(); say(menuSaid == 0, "a later menu stays");
    answer = 0; say(look() == 0 && !start::began, "waits while the game is still looking"); answer = 2; say(look() == 7 && !g[start::episodeGiven] && !g[start::episode], "a new game of GTA IV, though there is a save"); say(look() == 5, "after that saves load as always"); say(scans == 4, "the game's own search runs every time");
    std::puts(bad ? "something is wrong" : "all good"); return bad ? 1 : 0;
}
