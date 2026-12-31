// WinIV: how cars drive, what weapons do and what the player wears. A change is kept as a factor of the game's own number, and everything else in its tables stays letter for letter.
#pragma once
#include "json.h"
#include "mods.h"

namespace iv {
struct Choice; class Depot; struct Wear;
/// One slider. `adds` ones are added to the game's number, the others multiply it.
struct Dial { const char *id, *title, *hint; double low, high; bool adds = false; double usual() const { return adds ? 0 : 1; } /* where a value is on the slider, from 0 to 1, and back */ double spot(double v) const, value(double s) const; };
/// What was changed, by the dial's id. Cars also have "drive": 0 drives the rear wheels, 1 the front ones and 0.5 all four.
using Dials = std::map<std::string, double>; double dialled(const Dials& d, const Dial& k); void dial(Dials& d, const Dial& k, double v);
using Presets = std::vector<std::pair<std::string, Dials>>; /* by what they are for */ using Tunes = std::map<std::string, Dials>; std::string writeTunes(const Tunes& t); Tunes readTunes(const std::string& s, const std::vector<Dial>& dials);

/// One handling table of the game.
class Handling {
public:
    static const std::vector<Dial>& dials(); static const Presets& presets(); static std::string words(const Dial& k, double v, double own); static size_t column(const Dial& k); static constexpr const char* file = "common/data/handling.dat";
    explicit Handling(const std::string& text); std::optional<double> number(const std::string& car, size_t column) const; void apply(const Dials& d, const std::string& car); std::string text() const; std::vector<std::string> names() const;
private:
    std::vector<std::string> lines; std::map<std::string, size_t> at;
};
/// One weapon table of the game.
class Arms {
public:
    static const std::vector<Dial>& dials(); static const Presets& presets(); static std::string words(const Dial& k, double v, double own); static constexpr const char* file = "common/data/WeaponInfo.xml";
    struct Weapon { std::string type, model; }; std::vector<Weapon> weapons; explicit Arms(std::string text); std::optional<double> number(const std::string& type, const Dial& k) const; void apply(const Dials& d, const std::string& type); const std::string& text() const { return s; }
private:
    std::string s; std::vector<std::pair<size_t, size_t>> off; struct Block { std::string type; size_t from, to; }; std::vector<Block> blocks; void read(); bool away(size_t p) const; std::optional<std::pair<size_t, size_t>> find(const std::string& tag, const std::string& name, const Block& b) const; const Block* block(const std::string& type) const;
};

/// All cars and weapons of the three games, with the tables they are in.
struct Garage {
    /// `key` is what its changes are kept under, `table` the game its numbers come from, `row` its name in there.
    struct Item { std::string title, detail, model, episode, table, row, key; };
    std::map<std::string, std::string> places; /* where each table really is */ std::map<std::string, Handling> cars; std::map<std::string, Arms> arms; std::vector<Item> garage, guns; /* `text` gives a table as the game had it */ Garage(const Library& lib, const std::vector<Choice>& all, const std::function<std::string(const std::string&)>& text);
    /// The changed tables. Those without a change are left out.
    std::vector<Write> carFiles(const Tunes& t) const, gunFiles(const Tunes& t) const;
};

/// The player's clothes: every piece there is for each slot, with how many colours it comes in.
struct Clothes { struct Piece { int piece, colours; }; static std::string name(int slot, const std::string& episode); static std::map<int, std::vector<Piece>> all(const Library& lib, const std::string& episode); /* the slots with a choice, from top to bottom */ static std::vector<int> slots(const std::map<int, std::vector<Piece>>& l); };
/// Slot, piece and colour. What isn't in there is what the player starts out in.
using Outfit = std::map<int, std::pair<int, int>>; std::vector<Wear> wears(const Outfit& o); std::string writeOutfits(const std::map<std::string, Outfit>& o); std::map<std::string, Outfit> readOutfits(const std::string& s);
} // namespace iv
