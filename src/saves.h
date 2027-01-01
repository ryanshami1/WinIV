// WinIV: saved games: what is in them, copies to come back to, and changes to cash, islands, safehouses and the story.
#pragma once
#include "json.h"
#include "mods.h"
#include "more.h"

namespace iv {
/// The numbers from a saved game. They stand in its 14th part, in the order of the game's own list.
struct Save {
    std::string title; int game = 0; /* 0 GTA IV, 1 The Lost and Damned, 2 The Ballad of Gay Tony */ std::map<int, double> stats; std::vector<std::string> passed; /* missions, by their script */
    std::optional<double> value(int id) const { auto i = stats.find(id); return i == stats.end() ? std::nullopt : std::optional(i->second); } std::optional<double> done() const { static const int at[] = {0, 133, 187}; return value(at[game]); } /* percent, missions, cash and days in a few words */ std::string facts() const;
    /// What the game calls its numbers. Those of the episodes follow from 1000 and 2000 on.
    using Names = std::map<int, std::string>; static Names names(const Library& lib); static std::optional<Save> read(const Data& d, const Names& names);
};

/// Changes a saved game of GTA IV. Only the complete edition's story is known; anything else is refused.
///
/// The game's main script keeps its numbers in the save, and among them the plan of every character's story: a list of steps like "do mission 3", "open this safehouse",
/// "wait for that signal". WinIV doesn't open a safehouse itself. It puts the game's own step for it where the game will look next, and the game does the rest when the save is loaded.
/// A mission that counts as done has its step blanked out, and so do the calls and waits before it.
class SaveEditor {
public:
    struct Mission { int id; std::string title, script; int strand, index; bool passed; }; struct Change { std::optional<int> cash; std::set<int> islands, houses; std::optional<int> story; bool empty() const { return !cash && islands.empty() && houses.empty() && !story; } };
    static const char* island(int i) { return i == 2 ? "Algonquin" : "Alderney"; } static const char* house(int i) { static const char* const l[] = {"Hove Beach", "Bohan", "Algonquin", "Alderney", "Northwood"}; return l[i]; }
    SaveEditor(const Data& d, const Library& lib); std::optional<int> cash; std::vector<bool> islands, houses; std::vector<Mission> missions;
    /// What has to be done for this mission to be done too, itself included. Nothing if the story can't be moved there: after the choice near the end it depends on the player.
    std::vector<int> need(int id) const; /* the save with the changes; the original stays as it is */ Data changed(const Change& c) const;
private:
    using Numbers = std::vector<int32_t>;
    /// The plan of the whole story, and where each character's part of it is. WinIV goes through it the way the game does, but without playing.
    class Story {
    public:
        Story() = default; Story(const Numbers& now, const Library& lib); std::vector<int> done; /* goes on until this mission is done */ bool finish(int s, int mission); std::set<int> opened() const { return open; } Numbers written() const; /* the icon on the map of the mission each character has waiting, if any */ static std::vector<int32_t> waiting(const Numbers& g); static bool insert(const std::vector<std::pair<int, int>>& steps, Numbers& g);
    private:
        struct Step { int code, arg, mission; std::string label; }; enum class Part { idle, on, over }; std::shared_ptr<const Numbers> g; std::shared_ptr<const std::vector<std::vector<Step>>> steps; std::vector<Part> part; std::vector<int> at; std::vector<std::optional<int>> from; std::vector<std::set<int>> ran; std::set<int> flags, signals, open, busy; std::map<int, std::pair<int, int>> paused; int level = 0, tries = 0;
        bool reach(int s, int stop); bool any(const std::function<bool(const Step&)>& fits); std::optional<int> trigger(int s, int mission) const;
    };
    const Mission* find(int id) const; Data data; size_t base = 0; Numbers first; Story plan;
};

/// Copies of saved games. The game keeps its saves in numbered slots; the copies lie in a folder of WinIV's own, each with a name.
class SaveShelf {
public:
    struct Slot { fs::path file; int64_t date = 0; std::optional<Save> save; std::string hash; }; struct Note { std::string name, file, folder, hash; int64_t saved = 0, made = 0; bool automatic = false; }; struct Copy { fs::path dir; Note note; std::optional<Save> save; };
    /// `throwAway` takes a folder away; the app gives it the Recycle Bin.
    SaveShelf(std::vector<fs::path> slots, fs::path home, std::function<void(const fs::path&)> throwAway); /* the number the player sees: SGTA400 is slot 1 */ static std::optional<int> number(const fs::path& f); static int64_t date(const fs::path& f);
    std::vector<Slot> games(const Save::Names& n) const; std::vector<Copy> copies(const Save::Names& n) const; Note keep(const fs::path& f, const std::string& name, bool automatic = false) const; void rename(const Copy& c, const std::string& name) const; void remove(const Copy& c) const;
    /// Puts a copy back into its slot. What is in the slot now is copied first.
    void restore(const Copy& c) const; /* writes changes into a save, which is copied first and read back afterwards */ void change(const Slot& s, const SaveEditor::Change& c, const Library& lib) const; /* copies every save that has no copy yet, and keeps the ten newest of those it made by itself */ int keepNew() const;
private:
    std::vector<fs::path> slots; fs::path home; std::function<void(const fs::path&)> throwAway;
};
} // namespace iv
