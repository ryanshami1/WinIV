// WinIV: how the city is: its traffic, its people and its light, as factors of the game's own numbers.
#pragma once
#include "json.h"
#include "mods.h"
#include <array>

namespace iv {
struct Climate {
    enum class Table { streets, people, light };
    /// One slider. `columns` are the numbers in a row of its table; `turned` ones get smaller when there is more of it.
    struct Knob { const char* id; const char* title; const char* hint; Table table; std::vector<size_t> columns; double least, most, low, high; bool turned = false; };
    static const std::vector<Knob>& knobs(); static const char* file(Table t);
    std::map<std::string, double> set; /* a weather whose light every other one gets too */ std::optional<int> always; /* everybody carries a gun */ bool armed = false;
    double get(const Knob& k) const { auto i = set.find(k.id); return i == set.end() ? 1 : i->second; } void put(const Knob& k, double v);
    bool empty() const { return set.empty() && !always && !armed; } bool operator==(const Climate& o) const { return set == o.set && always == o.always && armed == o.armed; }
    static const std::vector<std::pair<std::string, Climate>>& presets();
    /// One of the tables with the changes in it. All that isn't changed stays letter for letter.
    std::string apply(Table t, const std::string& text) const;
    /// The changed tables of all three games.
    std::vector<Write> writes(const Library& lib) const; std::string write() const; static Climate read(const std::string& s);
};
} // namespace iv
