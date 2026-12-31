// WinIV: game text, sounds, scripts and collision.
#pragma once
#include "model.h"
#include <functional>
#include <mutex>
#include <set>

namespace iv {
/// All the text of one language.
struct Words { struct Line { uint32_t key; std::string text; /* where its words stood among the others */ uint32_t rank = 0; }; struct Table { std::string name; std::vector<Line> lines; }; std::vector<Table> tables; uint32_t mark = 0; /* only one table, without a list of tables before it */ bool bare = false; static std::optional<Words> open(const Data& d); Data data() const; };

/// One sound, as 16-bit samples: left, right, left, right.
/// What the game calls one side of a long sound. Files without a known name go by eight digits, which hold enough to carry on from.
uint32_t sideName(const std::string& name, const char* side);
struct Sound { int rate = 0; std::vector<int16_t> samples; double seconds() const { return rate > 0 ? double(samples.size() / 2) / rate : 0; } Data wav() const; };
/// Many short sounds in one file.
struct SoundBank {
    struct Entry { size_t id = 0; uint32_t hash = 0; int rate = 0; size_t samples = 0, data = 0, bytes = 0, states = 0; bool ogg = false; /* where the part that repeats begins */ std::optional<size_t> loop; double seconds() const { return double(samples) / rate; } };
    std::vector<Entry> entries; Blob file;
    static std::optional<SoundBank> open(Data d) { size_t n = d.size(); return open(std::move(d), n); }
    Sound decode(const Entry& e) const;
    /// Only the table of contents, without reading the sounds; and one sound out of a bank that was read like that.
    static std::optional<SoundBank> head(const iv::Entry& f); Sound decode(const Entry& e, const iv::Entry& f) const;
private:
    static std::optional<SoundBank> open(Data d, size_t whole); Sound unpack(const Entry& e, const Blob& from, size_t at) const;
public:
};
/// Music, speech and the sound of cutscenes: one long sound in blocks. `wrong` counts pieces that don't end the way the game wrote down.
std::optional<Sound> openTrack(const Data& d, const std::string& name, int* wrong = nullptr);

/// Turns a compiled script into text that can be read.
struct ScriptText { std::string text; int lost = 0; size_t parts = 0; };
using Lookup = std::function<std::optional<std::string>(uint32_t)>;
using WordLookup = std::function<std::optional<std::string>(const std::string&)>;
ScriptText readScript(const Data& file, const Key& key, const Lookup& model = nullptr, const WordLookup& words = nullptr);
const char* commandName(uint32_t hash);

/// The invisible shapes the game walks, drives and shoots against. The pictures are the colour of each surface.
Model openCollision(const Library& lib, const Item& item);

/// Names that files only know by number, found once and then remembered.
class Names { public: explicit Names(const Library& l) : lib(l) {} std::optional<std::string> model(uint32_t h) const; std::optional<std::string> word(const std::string& w, const std::string& episode) const;
private: void fill() const; const Library& lib; mutable std::once_flag once; mutable std::unordered_map<uint32_t, std::string> models; mutable std::map<std::string, std::unordered_map<uint32_t, std::string>> texts; };
} // namespace iv
