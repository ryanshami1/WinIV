// WinIV: changing the game. Everything that writes into the game folder is in here.
#pragma once
#include "core.h"
#include <functional>
#include <set>

namespace iv {
std::string sha256(const uint8_t* d, size_t n);
inline std::string sha256(const Data& d) { return sha256(d.data(), d.size()); }
Data readAll(const fs::path& p);
/// Writes beside it first, so that a crash leaves either the old file or the new one.
void writeAll(const fs::path& p, const Data& d);

/// A file to put into the game, or take out of it. `archive` is empty for loose files, whose `name` is then a path.
struct Write { std::string archive, name; std::optional<Data> data; std::string place() const { return archive.empty() ? name : archive + "/" + name; } };

/// Changes files in an archive. Only ever pointed at a copy.
void rewrite(const fs::path& archive, const std::vector<Write>& changes, const Key& key);
bool isResource(const Data& d);

struct Edit { struct Part { std::string archive, name, file, hash; bool gone() const { return hash.empty(); } std::string place() const { return archive.empty() ? name : archive + "/" + name; } };
    std::string id, title; int64_t date = 0; bool on = true, mod = false; std::vector<Part> parts; };

/// Keeps what every touched file was before WinIV's first change, and what each mod puts in. The game gets the originals with the mods that are on laid over them in order.
class Workshop {
public:
    Workshop(const Library& lib, const fs::path& keep);
    /// The later one wins.
    const std::vector<Edit>& edits() const { return state.edits; }
    void apply(const std::string& title, const std::vector<Write>& w, bool mod);
    void set(const std::string& id, bool on); void setAll(bool on); void move(const std::string& id, int by); void remove(const std::string& id); void restoreAll();
    /// Places of this mod that a later one changes again, and that one's title.
    std::vector<std::pair<std::string, std::string>> beaten(const Edit& e) const;
    std::optional<Data> before(const Edit& e, size_t part) const, after(const Edit& e, size_t part) const;
    static bool gameRuns();
    const fs::path& folder() const { return dir; }
private:
    /// One touched file: what it was, and what WinIV last made of it. An empty hash means there's no such file.
    struct Place { std::string archive, name, was, file, now; };
    struct State { std::map<std::string, Place> places; std::vector<Edit> edits; };
    struct Goal { std::string hash; fs::path file; };
    const Library& lib; fs::path dir; State state;
    static State read(const fs::path& p); static void write(const State& s, const fs::path& p);
    fs::path inside(const std::string& p) const; Table contents(const std::string& archive) const; std::optional<Data> now(const std::string& archive, const std::string& name, std::map<std::string, Table>& tables) const;
    Goal goal(const State& s, const std::string& place) const; void settle(State next); void swap(const std::vector<Write>& w); void recover(); void tidy();
};

/// A mod worked out into single file changes that can be looked over first.
struct ModPlan {
    struct Spot { std::string archive, name; bool exists = false; std::string text() const; };
    struct Item { std::string file; fs::path source; bool removes = false; std::vector<Spot> spots; std::set<size_t> pick; std::string note; bool blocked = false, program = false; };
    std::string title; std::vector<Item> items; std::vector<std::string> skipped; std::shared_ptr<void> temp;
    size_t count() const { size_t n = 0; for (auto& i : items) n += i.pick.size(); return n; }
    std::vector<std::string> programs() const;
    std::vector<Write> writes() const;
    static ModPlan read(const std::vector<fs::path>& from, const Library& lib);
};
/// Packs changes as an .oiv that WinIV, MacIV and OpenIV can install.
Data packOiv(const std::string& title, const std::string& author, const std::vector<Write>& w);

/// A small reader for the packages' lists. It knows no outside entities, so a list can't pull in other files.
struct Xml { std::string name, text; std::map<std::string, std::string> with; std::vector<Xml> kids;
    /// Where it stands in the text it was read from: all of it, what is between its tags, and the value of each attribute.
    size_t from = 0, to = 0, in = 0, out = 0; std::map<std::string, std::pair<size_t, size_t>> spots;
    std::string attr(const char* n) const { auto i = with.find(n); return i == with.end() ? "" : i->second; } static Xml read(const std::string& s); };
/// Does a package's <xml> steps. `steps` was read from `list`. Whatever the steps don't touch stays exactly as it was.
std::string xmlSteps(const std::string& old, const Xml& steps, const std::string& list, std::vector<std::string>& missed);
} // namespace iv
