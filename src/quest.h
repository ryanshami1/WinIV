// WinIV: the game's missions with their cutscenes, and missions made by the player. A made one is written in the game's own compiled form.
#pragma once
#include "mods.h"
#include "story.h"
#include "world.h"

namespace iv {
struct CutFile;
/// One story mission, with its cutscenes in order.
struct Mission { std::string id; int number = 0; std::string title, giver, episode, script; std::vector<std::string> scenes; };
/// The list is read from the game itself: its main script names every mission's title and script, and each script names its cutscenes.
std::vector<Mission> allMissions(const Library& lib);

/// Puts together the game's script instructions.
class Assembler {
public:
    using Label = size_t; Label label() { spots.push_back(SIZE_MAX); return spots.size() - 1; } void mark(Label l) { spots[l] = code.size(); } void jump(Label l) { to(34, l); } void unless(Label l) { to(35, l); } void sub(Label l) { to(46, l); }
    void op(uint8_t o) { code.push_back(o); } void negate() { op(6); } void same() { op(8); } void more() { op(10); } void whole(int32_t v); void real(float v); void word(const std::string& s); void address(int n); void get(int n) { address(n); op(49); } void set(int n) { address(n); op(50); }
    /// The Ballad of Gay Tony knows a few commands by another number, or not at all (0): then what they were given is dropped.
    std::map<uint32_t, uint32_t> other; void call(uint32_t hash, uint8_t take, uint8_t give); void enter(); void leave(); Data script(int locals, const Key& key);
private:
    Data code; std::vector<size_t> spots; std::vector<std::pair<size_t, Label>> uses; void four(uint32_t v); void to(uint8_t o, Label l);
};

/// A compiled script of the game, just far enough to change what it names.
class ScriptFile {
public:
    struct Word { size_t at; std::string text; }; static std::optional<ScriptFile> open(const Data& d, const Key& key); std::vector<Word> words() const; /* the new word goes at the end of the script, with a jump there and back */ void replace(size_t at, const std::string& text); /* opens every island from the start: the police block the bridges until the script says so */ void openBridges(); Data data(const Key& key) const; const Data& bytes() const { return code; }
private:
    Data head, code, rest; bool locked = false;
};

/// A mission made by the player. It only holds names, places and words, so it can be shared freely; everyone plays it with their own copy of the game. Kept in the same files as MacIV's.
struct Quest {
    enum class Goal { go, kill, clear, enter, drive, bring, collect, wreck, survive, lose }; static constexpr int goals = 10;
    /// What a goal is about, if anything, and whether it needs a place on the map.
    static std::optional<Added::Kind> about(Goal g); static bool needsPlace(Goal g) { return g == Goal::go || g == Goal::drive || g == Goal::bring; } static const char* name(Goal g); static const char* usual(Goal g);
    /// `limit` is the time there is for it in seconds, `amount` how long to stay alive or how many stars the police give.
    struct Step { std::string id; Goal goal = Goal::go; std::string text; std::optional<Vec3> at; std::string who; int limit = 0, amount = 0; };
    /// What someone in the mission is like: an enemy attacks when the player gets near, and the mission is lost when a guarded person dies.
    struct Part { bool enemy = false, guarded = false; int weapon = 0; };
    static const std::vector<std::pair<int, const char*>>& weapons(); static constexpr const char* ending = "macivmission";
    std::string id, title = "untitled mission", episode; std::optional<Vec3> start; float turn = 0; double hour = 12; int weather = 1, weapon = 7, money = 500; std::vector<Added> things; std::map<std::string, Part> parts; std::vector<Step> steps;

    std::string write() const; /* nothing for damaged files */ static std::optional<Quest> read(const std::string& s); static std::vector<Quest> saved(const fs::path& folder); fs::path file(const fs::path& folder) const { return folder / path(id + "." + ending); } void save(const fs::path& folder) const;
    using Knows = std::function<bool(const Added&)>; /* why it can't be played yet, if so */ std::string problem(const Knows& known) const; bool usable(const Added& t, const Knows& known) const; std::vector<Added> cast(const Knows& known) const;
    /// `freely` leaves out the goals: every kind of weapon, and ammunition that never runs out. `hint` is what it says first then.
    Data compile(const Key& key, const Knows& known, const std::vector<Wear>& outfit = {}, bool freely = false, const std::string& hint = "K swaps your weapon.") const;
    /// The game's own letters only, and none of the signs it reads as commands.
    static std::string plain(const std::string& s);
    /// Only what is close to the start, and no more than the game takes at once.
    Quest nearby(const Knows& known) const;
private:
    void roam(Assembler& c, int me, int index, const std::vector<int>& people, const std::vector<Wear>& outfit, const std::string& hint) const;
};
/// Tells which people, cars and objects there are in one of the games.
Quest::Knows knower(Depot& d, const std::string& episode);

/// What has to change for a new game to begin with a story mission, or with a script made by WinIV. Everything after that goes on as always.
std::vector<Write> beginWith(const Mission& m, const Library& lib); std::vector<Write> beginWith(const Data& made, const std::string& episode, const Library& lib);
/// A script that plays one cutscene and then leaves the player in the city.
Data showScene(const std::string& name, Vec3 at, const Key& key);
} // namespace iv
