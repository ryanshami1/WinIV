// WinIV: starts a new game by itself, so that a mission WinIV has put at the beginning of one can be played without the menu.
// It changes nothing on disk. In the running game two calls are led through here, and each answers differently once:
//   - where the game settles in its first menu (47D257), it is told to go on, as if Start had been chosen;
//   - where the game then looks for the newest save to load (494558), it hears that there is none, and so begins a new game.
// Only version 1.0.8.0 has these bytes in these places. In any other, or if another mod has changed them, nothing is done.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>

namespace start {
inline void(__cdecl* realMenu)(int); inline int(__cdecl* realSaves)(); inline uint8_t* game; inline bool went, began;
constexpr int goOn = 6; /* what Start in the title menu says */ enum Saves { looking = 0, none = 1, found = 2 };
constexpr size_t menuAt = 0x7D251, menuCall = 0x7D257, savesAt = 0x94558, savesCall = 0x94558, episodeGiven = 0xDD5E2A, episode = 0xDD5E34;
constexpr uint8_t menuCode[] = {0x84, 0xDB, 0x74, 0x0A, 0x6A, 0x00, 0xE8, 0x24, 0x0B, 0x34, 0x00, 0x83, 0xC4, 0x04};
constexpr uint8_t savesCode[] = {0xE8, 0x33, 0x7E, 0x3C, 0x00, 0x83, 0xE8, 0x01, 0x74, 0x45, 0x83, 0xE8, 0x01, 0x75, 0x8D};

inline void __cdecl menu(int state) { if (!went) { went = true; if (!state) state = goOn; } realMenu(state); }
inline int __cdecl saves() {
    int r = realSaves(); if (began || r == looking) return r; began = true;
    // GTA IV itself, whichever game the newest save is from.
    game[episodeGiven] = 0; std::memset(game + episode, 0, 4); return none;
}
/// Leads a call somewhere else and gives back where it went.
inline uint8_t* lead(uint8_t* call, const void* to) {
    int32_t was; std::memcpy(&was, call + 1, 4); auto now = int32_t(reinterpret_cast<intptr_t>(to) - reinterpret_cast<intptr_t>(call + 5)); DWORD old = 0; if (!VirtualProtect(call + 1, 4, PAGE_EXECUTE_READWRITE, &old)) return nullptr;
    std::memcpy(call + 1, &now, 4); VirtualProtect(call + 1, 4, old, &old); FlushInstructionCache(GetCurrentProcess(), call, 5); return call + 5 + was;
}
inline bool install(uint8_t* base, size_t size) {
    if (size < episode + 4 || std::memcmp(base + menuAt, menuCode, sizeof menuCode) || std::memcmp(base + savesAt, savesCode, sizeof savesCode)) return false;
    // The real functions are known before a call can come through here.
    game = base; realMenu = reinterpret_cast<void(__cdecl*)(int)>(base + 0x3BDD80); realSaves = reinterpret_cast<int(__cdecl*)()>(base + 0x45C390);
    if (!lead(base + savesCall, reinterpret_cast<const void*>(&saves))) return false; return lead(base + menuCall, reinterpret_cast<const void*>(&menu)) != nullptr;
}
} // namespace start
