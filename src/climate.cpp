#include "climate.h"
#include <algorithm>

namespace iv {
const char* Climate::file(Table t) { return t == Table::streets ? "common/data/popcycle.dat" : t == Table::light ? "pc/data/timecyc.dat" : "common/data/pedpersonality.dat"; }
const std::vector<Climate::Knob>& Climate::knobs() {
    const double any = 1e9; static const std::vector<Knob> l{
        {"cars", "traffic", "The game stops at what it has room for.", Table::streets, {2}, 0, 60, 0.05, 6}, {"parked", "parked cars", "How many spaces are taken.", Table::streets, {3}, 0, 100, 0.05, 6}, {"police", "police", "Patrol cars and officers on foot.", Table::streets, {4, 5}, 0, 100, 0.05, 6}, {"walkers", "people on foot", "The game stops at what it has room for.", Table::streets, {0, 1}, 0, 80, 0.05, 6},
        {"brave", "courage", "The brave fight back, the others run.", Table::people, {4}, 0, 5, 0.1, 6}, {"tough", "how much they can take", "Against fists.", Table::people, {6}, -any, any, 0.1, 6, true}, {"strong", "how hard they hit", "With their fists.", Table::people, {5}, -any, any, 0.1, 6},
        {"sun", "sun and moon", "How bright what they shine on is.", Table::light, {57}, -any, any, 0.1, 6}, {"shade", "light in the shade", "Low makes dark nights.", Table::light, {58, 59}, -any, any, 0.1, 6}, {"sky", "sky", "How bright it is.", Table::light, {60}, -any, any, 0.1, 6}, {"haze", "haze", "More brings the mist closer.", Table::light, {24}, -any, any, 0.1, 6, true}, {"view", "how far you see", "Where the city ends in fog.", Table::light, {23}, -any, any, 0.2, 3}, {"bloom", "glow", "Light that spills over.", Table::light, {38}, -any, any, 0.1, 6}, {"contrast", "contrast", "Soft or hard.", Table::light, {46, 49}, -any, any, 0.6, 1.6}, {"colour", "colours", "From grey to loud.", Table::light, {45, 48}, 0, 2, 0.1, 2.5}, {"warmth", "warmth", "From blue to orange.", Table::light, {39, 41}, 0, 255, 0.6, 1.5}}; return l;
}
void Climate::put(const Knob& k, double v) { v = std::isfinite(v) ? std::clamp(v, k.low, k.high) : 1; if (std::abs(v - 1) < 0.004) set.erase(k.id); else set[k.id] = v; }
const std::vector<std::pair<std::string, Climate>>& Climate::presets() {
    static const std::vector<std::pair<std::string, Climate>> l{{"rush hour", {{{"cars", 3}, {"walkers", 2.5}}, {}, false}}, {"ghost town", {{{"cars", 0.05}, {"walkers", 0.05}, {"parked", 0.3}, {"haze", 4}, {"colour", 0.4}, {"police", 0.05}}, {}, false}}, {"miami", {{{"sun", 1.5}, {"colour", 1.7}, {"warmth", 1.18}, {"haze", 0.3}, {"view", 1.6}}, 0, false}}, {"noir", {{{"colour", 0.1}, {"contrast", 1.3}, {"shade", 0.5}, {"bloom", 1.6}}, {}, false}}, {"riot", {{{"brave", 5}, {"strong", 2.5}, {"tough", 2}, {"walkers", 2}}, {}, true}}}; return l;
}
static bool blank(char c) { return c == ' ' || (c >= 9 && c <= 13); }
static std::vector<std::pair<size_t, size_t>> spots(const std::string& l) { std::vector<std::pair<size_t, size_t>> o; size_t from = l.npos; for (size_t i = 0; i <= l.size(); i++) { bool gap = i == l.size() || blank(l[i]) || l[i] == ','; if (gap && from != l.npos) { o.push_back({from, i - from}); from = l.npos; } else if (!gap && from == l.npos) from = i; } return o; }
/// A number written the way the game had it: whole where it was whole.
static std::string written(double v, const std::string& like) { char b[64]; auto p = like.rfind('.'); if (p == like.npos) snprintf(b, sizeof b, "%lld", static_cast<long long>(std::llround(v))); else snprintf(b, sizeof b, "%.*f", int(p + 1 == like.size() ? p : std::clamp<size_t>(like.size() - p - 1, 1, 12)), v); return b; }
std::string Climate::apply(Table t, const std::string& text) const {
    std::vector<const Knob*> k; for (auto& q : knobs()) if (q.table == t && set.count(q.id)) k.push_back(&q); bool copies = t == Table::light && always, guns = t == Table::people && armed; if (k.empty() && !copies && !guns) return text;
    std::vector<std::string> lines; for (size_t a = 0;;) { auto e = text.find('\n', a); lines.push_back(text.substr(a, e == text.npos ? e : e - a)); if (e == text.npos) break; a = e + 1; }
    std::vector<size_t> rows; for (size_t i = 0; i < lines.size(); i++) { auto f = lines[i].find_first_not_of(" \t"); if (f == std::string::npos || lines[i][f] == '/' || lines[i][f] == '#') continue; size_t n = spots(lines[i]).size(); if (t == Table::streets ? n == 48 : t == Table::light ? n >= 120 : n >= 12) rows.push_back(i); }
    if (copies && *always >= 0 && rows.size() % 11 == 0 && size_t(*always) * 11 + 11 <= rows.size()) { std::vector<std::string> own; for (size_t i = 0; i < 11; i++) own.push_back(lines[rows[size_t(*always) * 11 + i]]); for (size_t j = 0; j < rows.size(); j++) lines[rows[j]] = own[j % 11]; }
    for (size_t r : rows) { auto& l = lines[r]; auto w = spots(l); std::vector<std::pair<size_t, std::string>> change; for (auto q : k) for (size_t j = 0; j < q->columns.size(); j++) { size_t c = q->columns[j]; if (c >= w.size()) continue; auto s = l.substr(w[c].first, w[c].second); char* e = nullptr; double v = std::strtod(s.c_str(), &e); if (*e || !std::isfinite(v)) continue; double f = q->turned ? 1 / get(*q) : get(*q); if (std::string(q->id) == "warmth" && j == 1) f = 1 / f; double x = std::max(std::min(q->least, v), std::min(std::max(q->most, v), v * f)); if (x != v) change.emplace_back(c, written(x, s)); }
        std::sort(change.begin(), change.end(), [](auto& a, auto& b) { return a.first > b.first; }); for (auto& [c, s] : change) l.replace(w[c].first, w[c].second, s);
        if (guns && lower(l).find("+cancarryweapons") == l.npos) { bool cr = !l.empty() && l.back() == '\r'; while (!l.empty() && blank(l.back())) l.pop_back(); l += (!l.empty() && l.back() == ',' ? "   " : ",   ") + std::string("+cancarryweapons") + (cr ? "\r" : ""); } }
    std::string o; for (size_t i = 0; i < lines.size(); i++) { if (i) o += '\n'; o += lines[i]; } return o;
}
std::vector<Write> Climate::writes(const Library& lib) const {
    std::vector<Write> o; for (std::string e : {"", "TLAD/", "TBoGT/"}) for (auto t : {Table::streets, Table::light, Table::people}) for (auto& i : lib.items) if (!i.entry && lower(i.name) == lower(e + file(t))) { auto d = i.load(); std::string was(d.begin(), d.end()), now = apply(t, was); if (now != was) o.push_back({"", i.name, Data(now.begin(), now.end())}); break; } return o;
}
std::string Climate::write() const { auto j = Json::object(), k = Json::object(); for (auto& [n, v] : set) k.put(n, v); j.put("knobs", k); if (always) j.put("always", *always); if (armed) j.put("armed", true); return j.write(); }
Climate Climate::read(const std::string& s) { Climate c; auto j = Json::read(s); if (!j) return c; for (auto& k : knobs()) if (auto& v = (*j)["knobs"][k.id]; v.is == Json::Is::number) c.put(k, v.value); if (auto& a = (*j)["always"]; a.is == Json::Is::number && a.value >= 0 && a.value < 9) c.always = a.whole(); c.armed = (*j)["armed"].yes(); return c; }
} // namespace iv
