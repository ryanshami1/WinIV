#include "garage.h"
#include "town.h"
#include <algorithm>

namespace iv {
double Dial::spot(double v) const { return adds ? (v - low) / (high - low) : std::log(v / low) / std::log(high / low); }
double Dial::value(double s) const { return adds ? low + s * (high - low) : low * std::pow(high / low, s); }
double dialled(const Dials& d, const Dial& k) { auto i = d.find(k.id); return i == d.end() ? k.usual() : i->second; }
void dial(Dials& d, const Dial& k, double v) { v = std::isfinite(v) ? std::clamp(v, k.low, k.high) : k.usual(); if (std::abs(v - k.usual()) < 0.004) d.erase(k.id); else d[k.id] = v; }
std::string writeTunes(const Tunes& t) { auto j = Json::object(); for (auto& [n, d] : t) { if (d.empty()) continue; auto o = Json::object(), k = Json::object(); for (auto& [i, v] : d) if (i != "drive") k.put(i, v); o.put("knobs", k); if (auto q = d.find("drive"); q != d.end()) o.put("drive", q->second); j.put(n, o); } return j.write(); }
Tunes readTunes(const std::string& s, const std::vector<Dial>& dials) { Tunes o; auto j = Json::read(s); if (!j) return o; for (auto& [n, x] : j->map) { Dials d; for (auto& k : dials) if (auto& v = x["knobs"][k.id]; v.is == Json::Is::number) dial(d, k, v.value); if (auto& v = x["drive"]; v.is == Json::Is::number) d["drive"] = std::clamp(v.number(), 0., 1.); if (!d.empty()) o[n] = d; } return o; }
static std::string fixed(double v, int n) { char b[64]; snprintf(b, sizeof b, "%.*f", n, v); return b; }
static std::string grouped(double v) { auto s = std::to_string(std::llround(v)); for (int i = int(s.size()) - 3; i > (s[0] == '-' ? 1 : 0); i -= 3) s.insert(size_t(i), ","); return s; }
static bool blank(char c) { return c == ' ' || (c >= 9 && c <= 13); }
static std::vector<std::pair<size_t, size_t>> spots(const std::string& l) { std::vector<std::pair<size_t, size_t>> o; for (size_t i = 0; i < l.size();) { while (i < l.size() && blank(l[i])) i++; size_t a = i; while (i < l.size() && !blank(l[i])) i++; if (i > a) o.push_back({a, i - a}); } return o; }
static std::optional<double> number(const std::string& s) { char* e = nullptr; double v = std::strtod(s.c_str(), &e); if (s.empty() || *e || !std::isfinite(v)) return {}; return v; }

// Cars ---------------------------------------------------------------------------------
const std::vector<Dial>& Handling::dials() {
    static const std::vector<Dial> l{{"speed", "top speed", "Needs more power to get there.", 0.3, 3}, {"power", "power", "How hard the engine pulls.", 0.2, 5}, {"brakes", "brakes", "How quickly it stops.", 0.2, 5}, {"grip", "grip", "Less makes it slide.", 0.2, 5}, {"weight", "weight", "Heavy cars push others aside.", 0.2, 5}, {"steering", "steering", "How far the wheels turn.", 0.5, 1.7}, {"springs", "springs", "Stiff or soft.", 0.4, 2.5}, {"height", "ride height", "Low rider or monster truck.", -0.15, 0.3, true}, {"dents", "crash damage", "Low, and it hardly gets a dent.", 0.05, 5}, {"bullets", "gun damage", "How much shots hurt it.", 0.05, 5}, {"engine", "engine damage", "How soon the engine gives up.", 0.05, 5}}; return l;
}
static std::vector<size_t> columns(const std::string& id) { static const std::map<std::string, std::vector<size_t>> m{{"speed", {11}}, {"power", {9}}, {"brakes", {12}}, {"grip", {16, 17}}, {"weight", {1}}, {"steering", {15}}, {"springs", {21}}, {"height", {26}}, {"dents", {28, 30}}, {"bullets", {29}}, {"engine", {31}}}; return m.at(id); }
size_t Handling::column(const Dial& k) { return columns(k.id)[0]; }
const Presets& Handling::presets() { static const Presets l{{"race", {{"speed", 1.35}, {"power", 1.6}, {"brakes", 1.7}, {"grip", 1.35}, {"height", -0.04}}}, {"drift", {{"power", 1.7}, {"grip", 0.72}, {"steering", 1.45}, {"drive", 0}}}, {"truck", {{"weight", 2.5}, {"power", 1.5}, {"height", 0.2}, {"springs", 1.5}}}, {"rocket", {{"speed", 3}, {"power", 4.5}, {"grip", 2}, {"brakes", 3}}}, {"tank", {{"weight", 3}, {"power", 2.2}, {"dents", 0.05}, {"bullets", 0.05}, {"engine", 0.05}}}}; return l; }
std::string Handling::words(const Dial& k, double v, double own) { std::string i = k.id; if (i == "speed") return grouped(v * own) + " km/h"; if (i == "weight") return grouped(v * own) + " kg"; if (i == "steering") return grouped(v * own) + "\xC2\xB0"; if (k.adds) return v == 0 ? "standard" : (v > 0 ? "+" : "") + fixed(v * 100, 0) + " cm"; return grouped(v * 100) + " %"; }
Handling::Handling(const std::string& t) {
    for (size_t a = 0;;) { auto e = t.find('\n', a); lines.push_back(t.substr(a, e == t.npos ? e : e - a)); if (e == t.npos) break; a = e + 1; }
    for (size_t i = 0; i < lines.size(); i++) { auto& l = lines[i]; if (l.empty() || !std::isalnum(static_cast<unsigned char>(l[0]))) continue; auto w = spots(l); if (w.size() >= 32 && iv::number(l.substr(w[1].first, w[1].second))) at[lower(l.substr(w[0].first, w[0].second))] = i; }
}
std::vector<std::string> Handling::names() const { std::vector<std::string> o; for (auto& [n, i] : at) o.push_back(n); return o; }
std::optional<double> Handling::number(const std::string& car, size_t c) const { auto i = at.find(lower(car)); if (i == at.end()) return {}; auto& l = lines[i->second]; auto w = spots(l); if (c >= w.size()) return {}; return iv::number(l.substr(w[c].first, w[c].second)); }
void Handling::apply(const Dials& d, const std::string& car) {
    auto i = at.find(lower(car)); if (i == at.end()) return; std::map<size_t, double> now; for (auto& k : dials()) if (double q = dialled(d, k); q != k.usual()) for (size_t c : columns(k.id)) if (auto v = number(car, c)) now[c] = k.adds ? *v + q : *v * q; if (auto q = d.find("drive"); q != d.end()) now[7] = q->second;
    auto& l = lines[i->second]; auto w = spots(l); for (auto k = now.rbegin(); k != now.rend(); ++k) { auto s = fixed(k->second, 4); while (s.back() == '0' && s[s.size() - 2] != '.') s.pop_back(); l.replace(w[k->first].first, w[k->first].second, s); }
}
std::string Handling::text() const { std::string o; for (size_t i = 0; i < lines.size(); i++) { if (i) o += '\n'; o += lines[i]; } return o; }

// Weapons ------------------------------------------------------------------------------
const std::vector<Dial>& Arms::dials() {
    static const std::vector<Dial> l{{"damage", "damage", "How much health a hit takes.", 0.1, 20}, {"range", "range", "How far it reaches.", 0.2, 6}, {"rate", "shots a second", "How quickly it fires.", 0.1, 10}, {"clip", "magazine", "Shots before reloading.", 0.1, 20}, {"ammo", "most you can carry", "Ammunition in your pockets.", 0.1, 20}, {"reload", "reloading", "How long it takes.", 0.1, 10}, {"accuracy", "accuracy", "How close shots land to where you aim.", 0.2, 4}, {"push", "push", "How hard a hit shoves things.", 0.1, 20}}; return l;
}
/// The part of the table a number stands in, its names there, and whether the game wants whole numbers.
struct Spot { std::string tag; std::vector<std::string> names; bool whole; };
static const Spot& spotOf(const std::string& id) { static const std::map<std::string, Spot> m{{"damage", {"damage", {"base"}, true}}, {"range", {"data", {"weaponrange", "targetrange"}, false}}, {"rate", {"data", {"timebetweenshots"}, true}}, {"clip", {"data", {"clipsize"}, true}}, {"ammo", {"data", {"ammomax"}, true}}, {"reload", {"reload", {"time", "fasttime", "crouchtime"}, true}}, {"accuracy", {"aiming", {"accuracy"}, false}}, {"push", {"physics", {"force"}, false}}}; return m.at(id); }
const Presets& Arms::presets() { static const Presets l{{"deadly", {{"damage", 4}, {"accuracy", 1.8}}}, {"fast", {{"rate", 3}, {"reload", 0.3}, {"clip", 3}}}, {"sharpshooter", {{"range", 5}, {"accuracy", 4}, {"damage", 1.5}}}, {"toy", {{"damage", 0.1}, {"push", 0.1}}}}; return l; }
std::string Arms::words(const Dial& k, double v, double own) { std::string i = k.id; if (i == "damage") return grouped(v * own); if (i == "range") return grouped(v * own) + " m"; if (i == "rate") return fixed(own > 0 ? 1000 / (own / v) : 0, 1); if (i == "clip" || i == "ammo") return grouped(std::max(1., std::round(v * own))); if (i == "reload") return fixed(v * own / 1000, 1) + " s"; return grouped(v * 100) + " %"; }
Arms::Arms(std::string t) : s(std::move(t)) { read(); for (auto& b : blocks) { auto m = find("assets", "model", b); weapons.push_back({b.type, m ? s.substr(m->first, m->second) : ""}); } }
/// Where each weapon starts and ends, leaving out what is commented away.
void Arms::read() {
    off.clear(); blocks.clear(); for (size_t f = 0; (f = s.find("<!--", f)) != s.npos;) { auto z = s.find("-->", f); z = z == s.npos ? s.size() : z + 3; off.push_back({f, z}); f = z; } const std::string open = "<weapon type=\"";
    for (size_t f = 0; (f = s.find(open, f)) != s.npos;) { size_t a = f + open.size(), q = s.find('"', a), g = q == s.npos ? q : s.find('>', q); if (g == s.npos) break; if (s[g - 1] == '/') { f = g; continue; } auto z = s.find("</weapon>", g); if (z == s.npos) break; if (!away(f)) blocks.push_back({s.substr(a, q - a), f, z + 9}); f = z + 9; }
}
bool Arms::away(size_t p) const { for (auto& [a, z] : off) if (p >= a && p < z) return true; return false; }
const Arms::Block* Arms::block(const std::string& t) const { for (auto& b : blocks) if (b.type == t) return &b; return nullptr; }
/// The value of one attribute in the first such tag of a weapon.
std::optional<std::pair<size_t, size_t>> Arms::find(const std::string& tag, const std::string& name, const Block& b) const {
    for (size_t f = b.from; (f = s.find("<" + tag, f)) != s.npos && f < b.to;) { size_t from = f, at = f + tag.size() + 1; f = at; if (at >= b.to || !blank(s[at]) || away(from)) continue; size_t e = s.find('>', at); if (e == s.npos || e >= b.to) continue; for (size_t n = at; (n = s.find(name + "=\"", n)) != s.npos && n < e;) { size_t v = n + name.size() + 2, q = s.find('"', v); if (blank(s[n - 1]) && q != s.npos && q < e) return std::pair{v, q - v}; n = v; } return {}; } return {};
}
std::optional<double> Arms::number(const std::string& t, const Dial& k) const { auto b = block(t); if (!b) return {}; auto& p = spotOf(k.id); for (auto& n : p.names) if (auto f = find(p.tag, n, *b)) if (auto v = iv::number(s.substr(f->first, f->second))) { if (*v > 0) return v; return {}; } return {}; }
void Arms::apply(const Dials& d, const std::string& t) {
    auto b = block(t); if (!b) return; std::map<size_t, std::pair<size_t, std::string>> now; for (auto& k : dials()) { double q = dialled(d, k); if (q == 1) continue; auto& p = spotOf(k.id); for (auto& n : p.names) if (auto f = find(p.tag, n, *b)) if (auto v = iv::number(s.substr(f->first, f->second)); v && *v > 0) { /* more shots a second means less time between them */ double x = std::string(k.id) == "rate" ? *v / q : *v * q; now[f->first] = {f->second, p.whole ? std::to_string(std::max(1ll, std::llround(x))) : fixed(x, 3)}; } }
    for (auto i = now.rbegin(); i != now.rend(); ++i) s.replace(i->first, i->second.first, i->second.second); if (!now.empty()) read();
}

// All of them --------------------------------------------------------------------------
static std::string gunName(const std::string& m, const std::string& t) {
    static const std::map<std::string, std::string> l{{"w_bat", "baseball bat"}, {"w_cue", "pool cue"}, {"w_knife", "knife"}, {"w_glock", "pistol"}, {"w_eagle", "combat pistol"}, {"w_pumpshot", "pump shotgun"}, {"w_shotgun", "combat shotgun"}, {"w_uzi", "micro smg"}, {"w_mp5", "smg"}, {"w_ak47", "assault rifle"}, {"w_m4", "carbine rifle"}, {"w_psg1", "combat sniper"}, {"w_rifle", "sniper rifle"}, {"w_rpg", "rocket launcher"}, {"w_grenade", "grenade"}, {"w_molotov", "molotov"}, {"w_e1_cuehalf", "broken pool cue"}, {"w_e1_cz75", "automatic 9mm"}, {"w_e1_glauncher", "grenade launcher"}, {"w_e1_pipebomb", "pipe bomb"}, {"w_e1_sawnoff", "sawn-off shotgun"}, {"w_e1_sweeper", "assault shotgun"}, {"w_e2_44amag", "pistol .44"}, {"w_e2_aa12", "automatic shotgun"}, {"w_e2_aa12_exp", "explosive shotgun"}, {"w_e2_dsr1", "advanced sniper"}, {"w_e2_eagle", "combat pistol"}, {"w_e2_glauncher", "grenade launcher"}, {"w_e2_m249", "advanced mg"}, {"w_e2_p90", "assault smg"}, {"w_e2_stickybomb", "sticky bomb"}, {"w_e2_uzi", "golden uzi"}, {"w_e1_grenade", "launched grenade"}, {"w_e2_grenade", "launched grenade"}};
    if (auto i = l.find(lower(m)); i != l.end()) return i->second; if (t == "RLAUNCHER") return "rocket launcher"; if (t == "FTHROWER") return "flamethrower"; auto n = lower(t); if (!t.compare(0, 8, "EPISODIC")) { n = lower(m); if (!n.compare(0, 5, "w_e1_") || !n.compare(0, 5, "w_e2_")) n = n.substr(5); } std::replace(n.begin(), n.end(), '_', ' '); return n;
}
Garage::Garage(const Library& lib, const std::vector<Choice>& all, const std::function<std::string(const std::string&)>& text) {
    std::map<std::string, std::string> rows; const std::string eps[] = {"", "TLAD/", "TBoGT/"}; auto trim = [](std::string x) { while (!x.empty() && blank(x.back())) x.pop_back(); size_t a = 0; while (a < x.size() && blank(x[a])) a++; return x.substr(a); };
    for (auto& e : eps) { for (auto f : {Handling::file, Arms::file}) places[e + f] = lib.live(e + f); if (auto t = text(e + Handling::file); !t.empty()) cars.emplace(e, Handling(t)); if (auto t = text(e + Arms::file); !t.empty()) arms.emplace(e, Arms(t));
        std::string ide; for (auto& i : lib.items) if (lib.is(i, e + "common/data/vehicles.ide")) { auto d = i.load(); ide.assign(d.begin(), d.end()); } std::istringstream in(ide); for (std::string l; std::getline(in, l);) { if (l.empty() || l[0] == '#') continue; std::vector<std::string> w; std::istringstream q(l); for (std::string x; std::getline(q, x, ',');) w.push_back(lower(trim(x))); if (w.size() > 8) rows.emplace(e + w[0], w[3]); } }
    for (auto& c : all) { if (c.kind != Added::Kind::car) continue; auto r = rows.find(c.episode + lower(c.model)); if (r == rows.end()) continue; for (auto& t : {c.episode, std::string()}) if (auto h = cars.find(t); h != cars.end() && h->second.number(r->second, 1)) { garage.push_back({c.title, c.detail, c.model, c.episode, t, r->second, t + r->second}); break; } }
    for (auto& e : eps) if (auto t = arms.find(e); t != arms.end()) for (auto& w : t->second.weapons) { if (w.model.empty() || w.type == "OBJECT" || w.type == "UNARMED" || w.type == "CAMERA" || w.type == "ROCKET") continue; if (std::count_if(Arms::dials().begin(), Arms::dials().end(), [&](auto& k) { return t->second.number(w.type, k).has_value(); }) < 2) continue; guns.push_back({gunName(w.model, w.type), e.empty() ? "gta iv" : e == "TLAD/" ? "the lost and damned" : "the ballad of gay tony", w.model, e, e, w.type, e + w.type}); }
}
template <class T, class F> static std::vector<Write> changed(const std::map<std::string, T>& tables, const std::map<std::string, std::string>& at, const char* file, F&& each) { std::vector<Write> o; for (auto& [e, t] : tables) { auto q = t; if (!each(e, q)) continue; auto s = q.text(); o.push_back({"", at.at(e + file), Data(s.begin(), s.end())}); } return o; }
std::vector<Write> Garage::carFiles(const Tunes& t) const { return changed(cars, places, Handling::file, [&](const std::string& e, Handling& h) { bool any = false; for (auto& n : h.names()) if (auto i = t.find(e + n); i != t.end() && !i->second.empty()) { h.apply(i->second, n); any = true; } return any; }); }
std::vector<Write> Garage::gunFiles(const Tunes& t) const { return changed(arms, places, Arms::file, [&](const std::string& e, Arms& a) { bool any = false; for (auto& g : guns) if (g.episode == e) if (auto i = t.find(g.key); i != t.end() && !i->second.empty()) { a.apply(i->second, g.row); any = true; } return any; }); }

// Clothes ------------------------------------------------------------------------------
static const char* const parts[] = {"head", "uppr", "lowr", "suse", "hand", "feet", "jack", "hair", "sus2", "teef", "face"};
std::string Clothes::name(int s, const std::string& e) { static const char* const l[] = {"head", "top", "trousers", "bags and vests", "hands", "shoes", "jacket", "hair", "mask", "teeth", "face"}; return s == 8 && e == "TBoGT/" ? "parachute" : l[s]; }
std::map<int, std::vector<Clothes::Piece>> Clothes::all(const Library& lib, const std::string& e) {
    std::set<std::string> f; for (auto& i : lib.items) if (lower(i.archive) == lower(e + "pc/models/cdimages/playerped.rpf")) f.insert(lower(i.name)); std::map<int, std::vector<Piece>> o; char b[40];
    for (int i = 0; i < 11; i++) for (int n = 0; n < 40; n++) { bool there = false; for (char c : {'u', 'r', 'm'}) { snprintf(b, sizeof b, "%s_%03d_%c.wdr", parts[i], n, c); there = there || f.count(b); } if (!there) continue; int c = 0; for (; c < 26; c++) { snprintf(b, sizeof b, "%s_diff_%03d_%c_", parts[i], n, 'a' + c); std::string p = b; bool any = false; for (auto k = f.lower_bound(p); k != f.end() && !k->compare(0, p.size(), p); ++k) any = any || extension(*k) == "wtd"; if (!any) break; } o[i].push_back({n, std::max(1, c)}); } return o;
}
std::vector<int> Clothes::slots(const std::map<int, std::vector<Piece>>& l) { std::vector<int> o; for (int s : {7, 0, 8, 6, 1, 3, 4, 2, 5}) if (auto i = l.find(s); i != l.end() && (i->second.size() > 1 || i->second[0].colours > 1)) o.push_back(s); return o; }
std::vector<Wear> wears(const Outfit& o) { std::vector<Wear> l; for (auto& [s, p] : o) if (p.first || p.second) l.push_back({s, p.first, p.second}); return l; }
std::string writeOutfits(const std::map<std::string, Outfit>& all) { auto j = Json::object(); for (auto& [e, o] : all) { auto k = Json::object(); for (auto& [s, p] : o) if (p.first || p.second) k.put(std::to_string(s), Json::many({p.first, p.second})); j.put(e.empty() ? "IV" : e, k); } return j.write(); }
std::map<std::string, Outfit> readOutfits(const std::string& s) { std::map<std::string, Outfit> o; auto j = Json::read(s); if (!j) return o; for (std::string e : {"", "TLAD/", "TBoGT/"}) for (auto& [k, v] : (*j)[e.empty() ? "IV" : e].map) { int n = std::atoi(k.c_str()); if (v.list.size() != 2 || k.size() > 2 || n < 0 || n > 10) continue; int a = v.list[0].whole(-1), b = v.list[1].whole(-1); if (a >= 0 && a < 40 && b >= 0 && b < 40) o[e][n] = {a, b}; } return o; }
} // namespace iv
