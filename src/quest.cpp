#include "quest.h"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace iv {
static const char* const archiveName = "common/data/cdimages/script.img"; constexpr uint32_t lockedMark = 0x0E726373, plainMark = 0x0D524353;
static std::string prefix(const std::string& e) { return e.empty() ? "M_" : e == "TLAD/" ? "E1M_" : "E2M_"; }
/// The one that counts: a mod loader's before the game's own.
static const Item* live(const Library& lib, const std::string& archive, const std::string& name) { auto a = lower(archive); for (auto& o : lib.over) if (o.archive == a && lower(lib.items[o.item].file) == name) return &lib.items[o.item]; for (auto& i : lib.items) if (lower(i.archive) == a && lower(i.name) == name) return &i; return nullptr; }
static Write spot(const Item& i, Data d) { return i.entry ? Write{i.archive, i.name, std::move(d)} : Write{"", i.name, std::move(d)}; }

// The story ------------------------------------------------------------------------------------
/// The words a compiled script contains.
static std::vector<std::string> strings(const Data& raw, const Key& key) {
    std::vector<std::string> o; if (raw.size() <= 24) return o; Blob b(raw); size_t size = std::min<size_t>(b.u32(4), raw.size() - 24) / 16 * 16; Data d(raw.begin() + 24, raw.begin() + 24 + ptrdiff_t(size)); if (b.u32(0) == lockedMark) key.decrypt(d);
    for (size_t i = 0; i + 2 < d.size();) { size_t c = d[i + 1], e = i + 1 + c; if ((d[i] == 63 || d[i] == 67) && c > 2 && c < 24 && e < d.size() && !d[e] && std::all_of(d.begin() + ptrdiff_t(i + 2), d.begin() + ptrdiff_t(e), [](uint8_t x) { return x >= 32 && x < 127; })) { o.emplace_back(d.begin() + ptrdiff_t(i + 2), d.begin() + ptrdiff_t(e)); i = e + 1; } else i++; } return o;
}
std::vector<Mission> allMissions(const Library& lib) {
    std::vector<Mission> o; std::map<std::string, std::unordered_map<uint32_t, std::string>> text; for (std::string e : {"", "TLAD/", "TBoGT/"}) for (auto& i : lib.items) if (lib.is(i, e + "common/text/american.gxt")) if (auto w = Words::open(i.load())) for (auto& t : w->tables) for (auto& l : t.lines) text[e].emplace(l.key, l.text);
    for (std::string e : {"", "TLAD/", "TBoGT/"}) {
        std::map<std::string, const Item*> scripts; std::set<std::string> cuts; auto from = lower(e + archiveName), cut = lower(e + "pc/anim/cuts.img"); for (auto& i : lib.items) { if (lower(i.archive) == from) scripts.emplace(lower(i.name), &i); if (lower(i.archive) == cut && extension(i.name) == "cut") cuts.insert(lower(stem(i.name))); } for (auto& x : lib.over) if (x.archive == from) scripts[lower(lib.items[x.item].file)] = &lib.items[x.item];
        auto main = scripts.find("main.sco"); if (main == scripts.end()) continue; auto w = strings(main->second->load(), *lib.key); auto p = prefix(e); std::set<int> seen; std::vector<Mission> list;
        for (size_t i = 0; i + 1 < w.size(); i++) { if (w[i].compare(0, p.size(), p)) continue; auto n = w[i].substr(p.size()); if (n.empty() || n.size() > 6 || !std::all_of(n.begin(), n.end(), [](char c) { return c >= '0' && c <= '9'; })) continue; auto h = joaat(w[i]); const std::string* t = nullptr; for (auto& k : {e, std::string()}) if (auto x = text[k].find(h); !t && x != text[k].end()) t = &x->second; auto s = lower(w[i + 1]); if (!t || !scripts.count(s + ".sco") || !seen.insert(std::atoi(n.c_str())).second) continue; Mission m; m.id = e + s; m.number = std::atoi(n.c_str()); m.title = *t; for (size_t k; (k = m.title.find("...")) != std::string::npos;) m.title.replace(k, 3, "\u2026"); m.episode = e; m.script = w[i + 1]; m.giver = s.substr(0, s.find_first_of("0123456789")); while (!m.giver.empty() && m.giver.back() == '_') m.giver.pop_back(); list.push_back(m); }
        // The opening scene comes first; scenes whose names start with "im" play during the mission.
        auto rank = [](const std::string& n) { return (n.compare(0, 5, "intro") == 0 ? "0" : n.compare(0, 2, "im") == 0 ? "2" : "1") + n; }; std::vector<std::vector<std::string>> all(list.size());
        together(list.size(), [&](size_t i) { std::set<std::string> had; for (auto& s : strings(scripts[lower(list[i].script) + ".sco"]->load(), *lib.key)) if (auto x = lower(s); cuts.count(x) && had.insert(x).second) all[i].push_back(x); std::sort(all[i].begin(), all[i].end(), [&](auto& a, auto& b) { return rank(a) < rank(b); }); });
        // Some scripts also name a neighbour's scene; it belongs to the mission with the fewest.
        for (size_t i = 0; i < list.size(); i++) for (auto& x : all[i]) { size_t best = i; for (size_t k = 0; k < all.size(); k++) if (std::find(all[k].begin(), all[k].end(), x) != all[k].end() && std::pair(all[k].size(), k) < std::pair(all[best].size(), best)) best = k; if (best == i) list[i].scenes.push_back(e + x); } o.insert(o.end(), list.begin(), list.end());
    } return o;
}

// Writing scripts ------------------------------------------------------------------------------
void Assembler::four(uint32_t v) { for (int k = 0; k < 4; k++) code.push_back(uint8_t(v >> 8 * k)); }
void Assembler::to(uint8_t o, Label l) { op(o); uses.push_back({code.size(), l}); four(0); }
void Assembler::whole(int32_t v) { if (v >= -16 && v < 160) op(uint8_t(v + 96)); else { op(41); four(uint32_t(v)); } }
void Assembler::real(float v) { op(42); uint32_t u; std::memcpy(&u, &v, 4); four(u); }
void Assembler::word(const std::string& s) { size_t n = std::min<size_t>(s.size(), 250); op(67); op(uint8_t(n + 1)); code.insert(code.end(), s.begin(), s.begin() + ptrdiff_t(n)); op(0); }
void Assembler::address(int n) { op(40); op(uint8_t(n)); op(uint8_t(n >> 8)); op(63); }
void Assembler::call(uint32_t h, uint8_t take, uint8_t give) { if (auto i = other.find(h); i != other.end()) h = i->second; if (!h) { for (int k = 0; k < take; k++) op(44); return; } op(45); op(take); op(give); four(h); }
void Assembler::enter() { for (uint8_t b : {47, 0, 2, 0}) op(b); }
void Assembler::leave() { for (uint8_t b : {48, 0, 0}) op(b); }
Data Assembler::script(int locals, const Key& key) {
    for (auto& [at, l] : uses) for (size_t k = 0; k < 4; k++) code[at + k] = uint8_t(uint32_t(spots[l]) >> 8 * k); Data c = code, rest(size_t(locals) * 4), o; key.encrypt(c); key.encrypt(rest);
    for (uint32_t v : {lockedMark, uint32_t(code.size()), uint32_t(locals), 0u, 0u, 0x7E204400u}) for (int k = 0; k < 4; k++) o.push_back(uint8_t(v >> 8 * k)); o.insert(o.end(), c.begin(), c.end()); o.insert(o.end(), rest.begin(), rest.end()); return o;
}

std::optional<ScriptFile> ScriptFile::open(const Data& d, const Key& key) { if (d.size() <= 24) return {}; Blob b(d); size_t n = b.u32(4); auto m = b.u32(0); if (!n || n > d.size() - 24 || (m != lockedMark && m != plainMark)) return {}; ScriptFile s; s.locked = m == lockedMark; auto at = [&](size_t i) { return d.begin() + ptrdiff_t(i); }; s.head.assign(at(0), at(24)); s.code.assign(at(24), at(24 + n)); s.rest.assign(at(24 + n), d.end()); if (s.locked) key.decrypt(s.code); return s; }
/// How much follows an instruction.
static size_t after(uint8_t o) { switch (o) { case 34: case 35: case 36: case 41: case 42: case 46: return 4; case 40: case 48: return 2; case 45: return 6; case 47: return 3; case 69: case 70: case 71: case 72: return 1; default: return 0; } }
std::vector<ScriptFile::Word> ScriptFile::words() const { std::vector<Word> o; for (size_t i = 0; i + 1 < code.size();) { auto c = code[i]; if (c == 66) i += 2 + 8 * size_t(code[i + 1]); else if (c == 67) { size_t e = std::min(code.size(), i + 2 + code[i + 1]); std::string s; for (size_t k = i + 2; k < e && code[k]; k++) s += char(code[k]); o.push_back({i, s}); i = e; } else i += 1 + after(c); } return o; }
void ScriptFile::replace(size_t at, const std::string& text) {
    size_t n = size_t(code[at + 1]) + 2, to = code.size(); if (n < 5 || text.size() > 250) return; auto jump = [](size_t t) { Data o{34}; for (int k = 0; k < 4; k++) o.push_back(uint8_t(t >> 8 * k)); return o; };
    code.push_back(67); code.push_back(uint8_t(text.size() + 1)); code.insert(code.end(), text.begin(), text.end()); code.push_back(0); auto back = jump(at + n), there = jump(to); code.insert(code.end(), back.begin(), back.end()); std::fill(code.begin() + ptrdiff_t(at), code.begin() + ptrdiff_t(at + n), uint8_t(0)); std::copy(there.begin(), there.end(), code.begin() + ptrdiff_t(at));
}
void ScriptFile::openBridges() {
    static const uint8_t set[] = {45, 2, 0, 0x5B, 0x66, 0x64, 0x1B}; if (code.size() <= 12) return; std::vector<std::pair<size_t, size_t>> l; for (size_t i = 0; i < code.size() - 12; i++) if (code[i] == 40 && code[i + 1] == 0x6B && code[i + 2] == 1) for (size_t n : {1, 2}) if (i + 10 + n <= code.size() && std::equal(set, set + 7, code.begin() + ptrdiff_t(i + 3 + n))) { l.push_back({i + 3, n}); break; }
    for (auto [at, n] : l) if (n == 1) code[at] = 99; else { code[at] = 93; code[at + 1] = 7; } // 3, or minus 3 turned round where there is room for two
}
Data ScriptFile::data(const Key& key) const { Data o = head, c = code; for (size_t k = 0; k < 4; k++) o[4 + k] = uint8_t(code.size() >> 8 * k); if (locked) key.encrypt(c); o.insert(o.end(), c.begin(), c.end()); o.insert(o.end(), rest.begin(), rest.end()); return o; }

// A mission of one's own ------------------------------------------------------------------------
static const char* const goalNames[] = {"go", "kill", "clear", "enter", "drive", "bring", "collect", "wreck", "survive", "lose"};
std::optional<Added::Kind> Quest::about(Goal g) { using K = Added::Kind; switch (g) { case Goal::kill: case Goal::bring: return K::person; case Goal::enter: case Goal::drive: case Goal::wreck: return K::car; case Goal::collect: return K::object; default: return {}; } }
const char* Quest::name(Goal g) { static const char* const n[] = {"go there", "take out", "take out every enemy", "get in", "drive there", "bring along", "pick up", "wreck", "stay alive", "lose the police"}; return n[int(g)]; }
const char* Quest::usual(Goal g) { static const char* const n[] = {"Go to the marked place.", "Take out the target.", "Take out everyone.", "Get in the car.", "Drive the car to the marked place.", "Pick them up and bring them to the marked place.", "Pick it up.", "Wreck the car.", "Stay alive.", "Lose the police."}; return n[int(g)]; }
const std::vector<std::pair<int, const char*>>& Quest::weapons() { static const std::vector<std::pair<int, const char*>> l{{0, "nothing"}, {1, "bat"}, {3, "knife"}, {7, "pistol"}, {10, "shotgun"}, {13, "smg"}, {14, "ak-47"}, {15, "carbine"}}; return l; }
static Json spotOf(Vec3 v) { return Json::many({v.x, v.y, v.z}); }
static bool fine(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) && std::abs(v.x) < 10000 && std::abs(v.y) < 10000 && std::abs(v.z) < 10000; }
std::string Quest::write() const {
    auto o = Json::object(), t = Json::many(), p = Json::many(), s = Json::many(); for (auto& a : things) t.list.push_back(a.json()); for (auto& [k, v] : parts) { auto x = Json::object(); x.put("enemy", v.enemy).put("weapon", v.weapon); if (v.guarded) x.put("guarded", true); p.list.push_back(k); p.list.push_back(x); }
    for (auto& a : steps) { auto x = Json::object(); x.put("id", a.id).put("goal", goalNames[int(a.goal)]).put("text", a.text); if (a.at) x.put("at", spotOf(*a.at)); if (!a.who.empty()) x.put("who", a.who); if (a.limit) x.put("limit", a.limit); if (a.amount) x.put("amount", a.amount); s.list.push_back(x); }
    o.put("id", id).put("title", title).put("start", start ? spotOf(*start) : Json::many()).put("turn", turn).put("hour", hour).put("weather", weather).put("weapon", weapon).put("money", money).put("things", t).put("parts", p).put("steps", s); if (!episode.empty()) o.put("episode", episode); return o.write();
}
/// An id becomes the name of a file, so it may only be made of these.
static bool isId(const std::string& s) { return s.size() == 36 && std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isxdigit(c) || c == '-'; }); }
std::optional<Quest> Quest::read(const std::string& s) {
    if (s.size() > 4000000) return {}; auto j = Json::read(s); if (!j || !isId((*j)["id"].text()) || !j->has("steps") || !j->has("things")) return {}; auto& d = *j; Quest q; auto place = [](const Json& x) -> std::optional<Vec3> { if (x.list.size() != 3) return {}; Vec3 v{x.list[0].real(), x.list[1].real(), x.list[2].real()}; if (!fine(v)) return {}; return v; };
    q.id = d["id"].text(); q.title = d["title"].text().substr(0, 400); q.episode = d["episode"].text(); if (q.episode != "TLAD/" && q.episode != "TBoGT/") q.episode.clear(); q.start = place(d["start"]); if (!q.start && !d["start"].list.empty()) return {}; q.turn = d["turn"].real(); q.hour = std::clamp(d["hour"].number(12), 0., 23.99); q.weather = std::clamp(d["weather"].whole(1), 0, 7); q.weapon = std::clamp(d["weapon"].whole(), 0, 60); q.money = std::clamp(d["money"].whole(), 0, 1000000);
    if (d["things"].list.size() > 200 || d["steps"].list.size() > 100) return {}; for (auto& x : d["things"].list) { auto a = Added::read(x); if (!a || !fine(a->at)) return {}; q.things.push_back(*a); } auto& p = d["parts"].list; for (size_t i = 0; i + 1 < p.size(); i += 2) q.parts[p[i].text()] = {p[i + 1]["enemy"].yes(), p[i + 1]["guarded"].yes(), std::clamp(p[i + 1]["weapon"].whole(), 0, 60)};
    for (auto& x : d["steps"].list) { Step a; auto g = std::find(std::begin(goalNames), std::end(goalNames), x["goal"].text()); if (g == std::end(goalNames)) return {}; a.goal = Goal(g - std::begin(goalNames)); a.id = isId(x["id"].text()) ? x["id"].text() : newId(); a.text = x["text"].text(); a.at = place(x["at"]); if (!a.at && !x["at"].list.empty()) return {}; a.who = x["who"].text(); a.limit = x["limit"].whole(); a.amount = x["amount"].whole(); if (a.limit < 0 || a.limit > 3600 || a.amount < 0 || a.amount > 3600) return {}; q.steps.push_back(a); } return q;
}
std::vector<Quest> Quest::saved(const fs::path& folder) { std::vector<Quest> o; std::error_code e; for (fs::directory_iterator i(folder, e), z; !e && i != z; i.increment(e)) if (i->path().extension() == std::string(".") + ending) try { auto d = readAll(i->path()); if (auto q = read(std::string(d.begin(), d.end()))) o.push_back(*q); } catch (const std::exception&) {} std::sort(o.begin(), o.end(), [](auto& a, auto& b) { return lower(a.title) < lower(b.title); }); return o; }
void Quest::save(const fs::path& folder) const { fs::create_directories(folder); auto s = write(); writeAll(file(folder), Data(s.begin(), s.end())); }

bool Quest::usable(const Added& t, const Knows& known) const { return (t.episode.empty() || t.episode == episode) && t.kind != Added::Kind::effect && lower(t.model) != "player" && known(t); }
std::vector<Added> Quest::cast(const Knows& known) const { std::vector<Added> o; for (auto& t : things) if (usable(t, known)) o.push_back(t); return o; }
std::string Quest::problem(const Knows& known) const {
    if (!start) return "choose where the player starts"; if (steps.empty()) return "add at least one goal"; const char* in = episode.empty() ? "gta iv" : episode == "TLAD/" ? "the lost and damned" : "the ballad of gay tony";
    for (size_t i = 0; i < steps.size(); i++) { auto& s = steps[i]; auto n = "goal " + std::to_string(i + 1) + ": "; if (auto k = about(s.goal)) { auto t = std::find_if(things.begin(), things.end(), [&](auto& x) { return x.id == s.who; }); if (t == things.end() || t->kind != *k) return n + "whoever or whatever it was about is gone"; if (!usable(*t, known)) return n + t->model + " doesn't exist in " + in; }
        if (s.goal == Goal::clear && std::none_of(things.begin(), things.end(), [&](auto& t) { auto p = parts.find(t.id); return t.kind == Added::Kind::person && p != parts.end() && p->second.enemy && usable(t, known); })) return n + "there are no enemies"; if (needsPlace(s.goal) && !s.at) return n + "choose a place"; }
    auto c = cast(known); std::set<std::string> kinds; for (auto& t : c) kinds.insert(lower(t.model)); if (kinds.size() > 14) return "too many different people, cars and objects: use at most 14 kinds"; if (c.size() > 40) return "too many people, cars and objects: 40 at most"; return {};
}
Quest Quest::nearby(const Knows& known) const { Quest q = *this; if (!start) return q; auto howFar = [&](const Added& t) { return std::hypot(t.at.x - start->x, t.at.y - start->y); }; std::vector<Added> l; for (auto& t : things) if (usable(t, known) && howFar(t) < 150) l.push_back(t); std::stable_sort(l.begin(), l.end(), [&](auto& a, auto& b) { return howFar(a) < howFar(b); }); std::set<std::string> kinds; q.things.clear(); for (auto& t : l) { auto m = lower(t.model); if ((!kinds.count(m) && kinds.size() == 14) || q.things.size() == 40) continue; kinds.insert(m); q.things.push_back(t); } return q; }
std::string Quest::plain(const std::string& s) {
    static const char* const latin = "AAAAAA\0CEEEEIIII\0NOOOOO\0\0UUUUY\0\0aaaaaa\0ceeeeiiii\0nooooo\0\0uuuuy\0y"; std::string o; for (size_t i = 0; i < s.size() && o.size() < 180;) { uint8_t c = uint8_t(s[i]); uint32_t v = c; size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4; if (n > 1) { v = c & (0xFF >> (n + 1)); for (size_t k = 1; k < n && i + k < s.size(); k++) v = v << 6 | (uint8_t(s[i + k]) & 63); } i += n; if (v == 0x2019) v = '\''; else if (v >= 0xC0 && v <= 0xFF) v = uint8_t(latin[v - 0xC0]); if (v >= 32 && v < 127 && v != '~') o += char(v); } return o;
}

Data Quest::compile(const Key& key, const Knows& known, const std::vector<Wear>& outfit, bool freely, const std::string& hint) const {
    if (!start) throw Problem("The mission has no start."); Assembler c; if (episode == "TBoGT/") c.other = {{0x7BBF3625, 0x66385B6C}, {0x4FB30DB6, 0}}; auto all = cast(known); constexpr float half = 3.1415925f; /* rounded down, as in MacIV, so that both write the same */ const int total = 200; using K = Added::Kind;
    // Slots of the script's own: the player, a mark on the map, what went wrong (1 died, 2 someone else did, 3 out of time), when time is up, and sizes. Everyone has one for themself, one for having noticed the player, and one for their mark.
    const int me = 1, index = 0, blip = 2, lost = 3, now = 6, until = 7, team = 8, stars = 9, low = 10, high = 13, calm = 16; std::map<std::string, int> spots; for (size_t i = 0; i < all.size(); i++) spots[all[i].id] = int(i); if (all.size() > 50) throw Problem("There are too many people, cars and objects in this mission."); auto slot = [](size_t i) { return 40 + int(i); }; auto awake = [](size_t i) { return 100 + int(i); }; auto marks = [](size_t i) { return 150 + int(i); };
    auto part = [&](const Added& t) { auto p = parts.find(t.id); return p == parts.end() ? Part{} : p->second; }; auto name = [&](const std::string& m) { c.whole(int32_t(joaat(lower(m)))); }; auto place = [&](Vec3 p, float up = 0) { c.real(p.x); c.real(p.y); c.real(p.z + up); }; auto show = [&](const std::string& t, int ms) { c.word("STRING"); c.word(plain(t)); c.whole(ms); c.whole(1); c.call(0x0CA539D6, 4, 0); }; auto wait = [&](int ms = 0) { c.whole(ms); c.call(0x266716AC, 1, 0); }; auto watch = c.label(), failed = c.label(), wrecked = c.label(), rest = c.label();
    auto dead = [&](int v) { c.get(v); c.call(0x6A6B4F18, 1, 1); };

    c.enter(); for (int v : {lost, until, calm}) { c.whole(0); c.set(v); } for (size_t i = 0; i < all.size(); i++) { c.whole(0); c.set(awake(i)); } wait(); c.call(0x62E319C6, 0, 1); c.call(0x5996315E, 1, 1); c.set(index); c.get(index); c.address(me); c.call(0x511454A9, 2, 0);
    c.get(index); c.whole(0); c.call(0x1A6203EA, 2, 0); c.whole(std::clamp(int(hour), 0, 23)); c.whole(std::clamp(int(hour * 60) % 60, 0, 59)); c.call(0x52100540, 2, 0); c.whole(weather); c.call(0x63737D31, 1, 0);
    place(*start); c.call(0x12ED0BC9, 3, 0); c.get(me); place(*start); c.call(0x689D0F5F, 4, 0); c.get(me); c.real(turn * 180 / half); c.call(0x46B5523B, 2, 0); place(*start); c.call(0x39F62BFB, 3, 0);
    if (weapon > 0 && !freely) { c.get(me); c.whole(weapon); c.whole(weapon > 3 ? 500 : 1); c.whole(0); c.call(0x03E90416, 4, 0); } std::set<std::string> models; for (auto& t : all) models.insert(lower(t.model)); for (auto& m : models) { name(m); c.call(0x502B5185, 1, 0); }
    for (auto& m : models) { auto again = c.label(), have = c.label(); c.mark(again); name(m); c.call(0x4E61480A, 1, 1); c.negate(); c.unless(have); wait(); c.jump(again); c.mark(have); }
    // The ground takes a moment to load: the player is held in place meanwhile, or they would fall through the city.
    for (int i = 0; i < 40; i++) { wait(50); c.get(me); place(*start); c.call(0x689D0F5F, 4, 0); }
    for (size_t i = 0; i < all.size(); i++) { auto& t = all[i]; int v = slot(i); float deg = t.turn * 180 / half;
        if (t.kind == K::object) { name(t.model); c.address(low); c.address(high); c.call(0x191B7021, 3, 0); name(t.model); c.real(t.at.x); c.real(t.at.y); c.real(t.at.z + 0.03f); c.get(low + 2); c.op(15); c.address(v); c.whole(1); c.call(0x4DE152A0, 6, 0); c.get(v); c.whole(1); c.call(0x2C591CCD, 2, 0); c.get(v); c.real(deg); c.call(0x4F5D027C, 2, 0); }
        else if (t.kind == K::car) { name(t.model); place(t.at, 0.4f); c.address(v); c.whole(1); c.call(0x2F1D6843, 6, 0); c.get(v); c.real(deg); c.call(0x75E40528, 2, 0); }
        else { c.whole(25); name(t.model); place(t.at); c.address(v); c.whole(1); c.call(0x4A673763, 7, 0); c.get(v); c.real(deg); c.call(0x46B5523B, 2, 0); c.get(v); c.call(0x4FB30DB6, 1, 0); if (int w = part(t).weapon; w > 0) { c.get(v); c.whole(w); c.whole(w > 3 ? 30000 : 1); c.whole(0); c.call(0x03E90416, 4, 0); } } }
    for (auto& m : models) { name(m); c.call(0x00FA0E33, 1, 0); }
    c.whole(0); c.call(0x4E68316C, 1, 0); c.call(0x1D8C324A, 0, 0); // takes the game's loading text away
    if (!freely) for (auto& p : outfit) { c.get(me); c.whole(p.slot); c.whole(p.drawable); c.whole(p.texture); c.call(0x71A52973, 4, 0); }
    c.whole(1000); c.call(0x04D72200, 1, 0); c.get(index); c.whole(1); c.call(0x1A6203EA, 2, 0); show(title, 4000); if (freely) { std::vector<int> people; for (size_t i = 0; i < all.size(); i++) if (all[i].kind == K::person) people.push_back(slot(i)); roam(c, me, index, people, outfit, hint); return c.script(total, key); } wait(3500);

    for (auto& s : steps) {
        auto w = spots.find(s.who); bool has = w != spots.end(); int v = has ? slot(size_t(w->second)) : 0; auto loop = c.label(), done = c.label();
        auto off = [&] { c.get(blip); c.call(0x7BBF3625, 1, 0); }; auto tick = [&] { c.sub(watch); c.get(lost); c.negate(); c.unless(failed); }; auto reach = [&](float r) { c.get(me); place(*s.at); for (int k = 0; k < 3; k++) c.real(r); c.whole(1); c.call(0x0437222B, 8, 1); }; /* the car this goal needs is wrecked */ auto intact = [&] { c.get(v); c.call(0x2AAB340A, 1, 1); c.negate(); c.unless(wrecked); };
        auto mark = [&](Vec3 p) { place(p); c.address(blip); c.call(0x3E7D3074, 4, 0); c.get(blip); c.whole(1); c.call(0x7B8D68E7, 2, 0); }; auto gone = [&](int x, Assembler::Label l) { dead(x); c.unless(l); }; auto clock = [&](int seconds) { c.address(now); c.call(0x022B2DA9, 1, 0); c.get(now); c.whole(seconds * 1000); c.op(1); c.set(until); }; auto on = [&](uint32_t h) { c.get(v); c.address(blip); c.call(h, 2, 0); }; auto inside = [&] { c.get(me); c.get(v); c.call(0x7D037B40, 2, 1); }; auto beside = [&](float r) { c.get(me); c.get(v); c.real(r); c.real(r); c.whole(0); c.call(0x18EA4926, 5, 1); };
        show(s.text.empty() ? usual(s.goal) : s.text, 7000); if (s.goal != Goal::survive && s.limit > 0) clock(s.limit); if ((about(s.goal) && !has) || (needsPlace(s.goal) && !s.at)) continue;
        switch (s.goal) {
        case Goal::go: mark(*s.at); c.mark(loop); tick(); reach(2.5f); c.unless(loop); off(); break;
        case Goal::kill: on(0x19A64C5D); c.mark(loop); tick(); gone(v, loop); off(); break;
        case Goal::enter: on(0x6D21564D); c.mark(loop); tick(); intact(); inside(); c.unless(loop); off(); break;
        case Goal::drive: mark(*s.at); c.mark(loop); tick(); intact(); reach(5); c.unless(loop); inside(); c.unless(loop); off(); break;
        case Goal::wreck: on(0x6D21564D); c.mark(loop); tick(); c.get(v); c.call(0x2AAB340A, 1, 1); c.unless(loop); off(); break;
        case Goal::collect: { Vec3 p = all[size_t(w->second)].at; mark(p); c.mark(loop); tick(); c.get(me); place(p); for (float r : {1.8f, 1.8f, 2.5f}) c.real(r); c.whole(0); c.call(0x0437222B, 8, 1); c.unless(loop); off(); c.get(v); c.whole(1); c.call(0x05C87C26, 2, 0); c.address(v); c.call(0x62FE6290, 1, 0); break; }
        case Goal::clear: { // Every enemy gets a mark on the map, which goes when they do.
            std::vector<std::pair<int, int>> foes; for (size_t i = 0; i < all.size(); i++) if (all[i].kind == K::person && part(all[i]).enemy) foes.push_back({slot(i), marks(i)}); if (foes.empty()) continue;
            for (auto [p, m] : foes) { auto next = c.label(); c.whole(0); c.set(m); dead(p); c.negate(); c.unless(next); c.get(p); c.address(m); c.call(0x19A64C5D, 2, 0); c.mark(next); }
            c.mark(loop); tick(); for (auto [p, m] : foes) { auto next = c.label(); c.get(m); c.unless(next); gone(p, next); c.get(m); c.call(0x7BBF3625, 1, 0); c.whole(0); c.set(m); c.mark(next); } for (auto [p, m] : foes) gone(p, loop); break; }
        case Goal::survive: clock(std::max(1, s.amount ? s.amount : 60)); c.whole(1); c.set(calm); c.mark(loop); tick(); c.address(now); c.call(0x022B2DA9, 1, 0); c.get(now); c.get(until); c.more(); c.unless(loop); break;
        case Goal::lose: c.whole(6); c.call(0x5D622498, 1, 0); c.get(index); c.whole(std::clamp(s.amount ? s.amount : 2, 1, 6)); c.call(0x60C80EC9, 2, 0); c.get(index); c.call(0x705A6ED9, 1, 0); for (int k = 0; k < 20; k++) { tick(); wait(100); } c.mark(loop); tick(); c.get(index); c.address(stars); c.call(0x12AA6D71, 2, 0); c.get(stars); c.negate(); c.unless(loop); break;
        case Goal::bring: { // First to the person, who then comes along as people do in the game's own missions; then both to the place.
            on(0x19A64C5D); auto met = c.label(), along = c.label(); c.mark(met); tick(); dead(v); c.negate(); c.unless(failed); beside(5); c.unless(met); off(); c.get(index); c.address(team); c.call(0x41AB3C30, 2, 0); c.get(team); c.get(v); c.call(0x5E0F611E, 2, 0); mark(*s.at); c.jump(loop); c.mark(along); off(); c.jump(done);
            c.mark(loop); tick(); dead(v); auto well = c.label(); c.unless(well); c.whole(2); c.set(lost); c.jump(failed); c.mark(well); reach(6); c.unless(loop); beside(9); c.unless(loop); c.get(v); c.call(0x649316B7, 1, 0); c.jump(along); break; }
        }
        c.mark(done); c.whole(0); c.set(until); c.whole(0); c.set(calm);
    }
    c.whole(1); c.call(0x4BAF0213, 1, 0); if (money > 0) { c.get(index); c.whole(std::min(1000000, money)); c.call(0x537379A8, 2, 0); } show("mission passed", 8000); c.jump(rest);
    c.mark(wrecked); show("mission failed: the car was wrecked", 8000); c.jump(rest); c.mark(failed); auto died = c.label(), late = c.label(); c.get(lost); c.whole(3); c.same(); c.negate(); c.unless(late); c.get(lost); c.whole(1); c.same(); c.unless(died); show("mission failed: you died", 8000); c.jump(rest); c.mark(late); show("mission failed: time is up", 8000); c.jump(rest); c.mark(died); show("mission failed: someone who had to live is dead", 8000);
    // The game goes on: the player is free in the city afterwards.
    c.mark(rest); wait(100); c.jump(rest);

    // Called every moment: wakes enemies up when the player comes near, and notices when the player dies.
    c.mark(watch); c.enter(); wait(); dead(me); auto alive = c.label(); c.unless(alive); c.whole(1); c.set(lost); c.mark(alive);
    for (size_t i = 0; i < all.size(); i++) if (auto& t = all[i]; t.kind == K::person && part(t).enemy) { auto next = c.label(); c.get(awake(i)); c.negate(); c.unless(next); dead(slot(i)); c.negate(); c.unless(next); c.get(me); place(t.at); for (int k = 0; k < 3; k++) c.real(35); c.whole(0); c.call(0x0437222B, 8, 1); c.unless(next); c.get(slot(i)); c.get(me); c.call(0x1F157FD3, 2, 0); c.whole(1); c.set(awake(i)); c.mark(next); }
    for (size_t i = 0; i < all.size(); i++) if (all[i].kind == K::person && part(all[i]).guarded) { auto next = c.label(); dead(slot(i)); c.unless(next); c.whole(2); c.set(lost); c.mark(next); }
    // The time left, in the corner; nothing is lost when it was a matter of staying alive.
    auto still = c.label(), over = c.label(); c.get(until); c.whole(0); c.more(); c.unless(over); c.address(now); c.call(0x022B2DA9, 1, 0); c.get(until); c.get(now); c.more(); c.unless(still);
    c.whole(0); c.call(0x75363BB5, 1, 0); c.real(0.35f); c.real(0.6f); c.call(0x02C069E5, 2, 0); for (int k = 0; k < 4; k++) c.whole(255); c.call(0x19C967B5, 4, 0); c.real(0.9f); c.real(0.12f); c.word("NUMBER"); c.get(until); c.get(now); c.op(2); c.whole(1000); c.op(4); c.whole(1); c.op(1); c.call(0x5A495ABE, 4, 0); c.jump(over);
    c.mark(still); c.get(calm); c.negate(); c.unless(over); c.whole(3); c.set(lost); c.mark(over); c.leave(); return c.script(total, key);
}
void Quest::roam(Assembler& c, int me, int index, const std::vector<int>& people, const std::vector<Wear>& outfit, const std::string& hint) const {
    const int now = 4, clip = 5; auto arm = c.label(), loop = c.label(), alive = c.label(), begin = c.label(); auto wait = [&](int ms) { c.whole(ms); c.call(0x266716AC, 1, 0); }; auto give = [&](int w) { c.get(me); c.whole(w); c.whole(9999); c.whole(0); c.call(0x03E90416, 4, 0); }; auto mine = [&] { c.get(index); c.address(me); c.call(0x511454A9, 2, 0); };
    for (int p : people) { c.get(p); c.call(0x43F5151F, 1, 0); } c.whole(0); c.call(0x4FE923DC, 1, 0); c.get(index); c.whole(1000000); c.call(0x537379A8, 2, 0); c.sub(arm); c.jump(begin);
    c.mark(arm); c.enter(); for (int w : {3, 4, 11, 13, 17, 18, 9, 15}) give(w); for (auto& p : outfit) { c.get(me); c.whole(p.slot); c.whole(p.drawable); c.whole(p.texture); c.call(0x71A52973, 4, 0); } c.leave();
    c.mark(begin); wait(4000); c.word("STRING"); c.word(hint); c.whole(9000); c.whole(1); c.call(0x0CA539D6, 4, 0); c.mark(loop); wait(0); mine(); c.get(me); c.call(0x6A6B4F18, 1, 1); c.unless(alive);
    // Back from the hospital: everything is handed out again.
    auto still = c.label(), back = c.label(); c.mark(still); wait(200); c.get(index); c.call(0x08274BA4, 1, 1); c.unless(still); mine(); c.get(me); c.call(0x6A6B4F18, 1, 1); c.unless(back); c.jump(still); c.mark(back); wait(1500); mine(); c.sub(arm); c.jump(loop);
    c.mark(alive); c.get(me); c.address(now); c.call(0x5AB8289F, 2, 1); c.unless(loop); auto hands = c.label(); c.get(now); c.whole(3); c.more(); c.unless(hands); c.whole(19); c.get(now); c.more(); c.unless(hands); c.get(me); c.get(now); c.whole(9999); c.call(0x437D247E, 3, 0);
    c.get(now); c.whole(6); c.more(); c.unless(hands); c.get(me); c.get(now); c.address(clip); c.call(0x01794A3C, 3, 0); c.get(clip); c.whole(1); c.more(); c.unless(hands); c.get(me); c.get(now); c.get(clip); c.call(0x6E1A0A84, 3, 1); c.unless(hands); c.mark(hands);
    c.whole(37); c.call(0x540D127D, 1, 1); c.unless(loop); for (auto [a, b] : {std::pair{1, 3}, {4, 5}, {7, 9}, {10, 11}, {12, 13}, {14, 15}, {16, 17}}) for (auto [x, y] : {std::pair{a, b}, {b, a}}) { auto next = c.label(); c.get(now); c.whole(x); c.same(); c.unless(next); give(y); c.get(me); c.whole(y); c.whole(1); c.call(0x6CF44DD6, 3, 0); c.jump(loop); c.mark(next); } c.jump(loop);
}
Quest::Knows knower(Depot& d, const std::string& episode) { return [&d, episode](const Added& t) { auto m = lower(t.model); if (t.kind == Added::Kind::object) return d.world(episode).objects.count(joaat(m)) > 0; return d.lib.find(m + ".wdd", episode) || d.lib.find(m + ".wft", episode); }; }

// Into the game ----------------------------------------------------------------------------------
static std::vector<Write> begin(const std::string& e, const Library& lib, const std::function<bool(ScriptFile&)>& change) {
    auto main = live(lib, e + archiveName, "main.sco"); auto s = main ? ScriptFile::open(main->load(), *lib.key) : std::nullopt; if (!s || !change(*s)) throw Problem("WinIV can't find where the game starts its missions."); s->openBridges(); std::vector<Write> o{spot(*main, s->data(*lib.key))};
    if (auto i = live(lib, e + archiveName, "elizabeta2.sco")) if (auto t = ScriptFile::open(i->load(), *lib.key)) { auto was = t->bytes(); t->openBridges(); if (t->bytes() != was) o.push_back(spot(*i, t->data(*lib.key))); } return o;
}
/// Where the first mission of a new game is named, and its script right after that.
static size_t first(const std::vector<ScriptFile::Word>& w, const std::string& label) { for (size_t i = 0; i + 1 < w.size(); i++) if (w[i].text == label) return i; return SIZE_MAX; }
std::vector<Write> beginWith(const Mission& m, const Library& lib) {
    return begin(m.episode, lib, [&](ScriptFile& s) { if (m.number == 1) return true; auto w = s.words(); auto p = prefix(m.episode); size_t a = first(w, p + "1"), b = first(w, p + std::to_string(m.number)); if (a == SIZE_MAX || b == SIZE_MAX || m.episode + lower(w[b + 1].text) != m.id) return false; s.replace(w[a].at, w[b].text); s.replace(w[a + 1].at, w[b + 1].text); return true; });
}
std::vector<Write> beginWith(const Data& made, const std::string& e, const Library& lib) {
    auto o = begin(e, lib, [&](ScriptFile& s) { auto w = s.words(); size_t a = first(w, prefix(e) + "1"); if (a == SIZE_MAX) return false; s.replace(w[a + 1].at, "winiv"); return true; }); auto& m = o[0]; auto cut = m.name.find_last_of('/'); o.push_back({m.archive, m.archive.empty() && cut != std::string::npos ? m.name.substr(0, cut + 1) + "winiv.sco" : "winiv.sco", made}); return o;
}
Data showScene(const std::string& name, Vec3 p, const Key& key) {
    Assembler a; const int me = 1, index = 0; auto wait = [&](int ms) { a.whole(ms); a.call(0x266716AC, 1, 0); }; auto until = [&](uint32_t h) { auto again = a.label(), done = a.label(); a.mark(again); a.call(h, 0, 1); a.negate(); a.unless(done); wait(0); a.jump(again); a.mark(done); };
    a.enter(); wait(0); a.call(0x62E319C6, 0, 1); a.call(0x5996315E, 1, 1); a.set(index); a.get(index); a.address(me); a.call(0x511454A9, 2, 0); for (int i = 0; i < 10; i++) { a.get(me); a.real(p.x); a.real(p.y); a.real(p.z); a.call(0x689D0F5F, 4, 0); wait(50); }
    a.word(name); a.call(0x53591DD7, 1, 0); until(0x5DE43980); a.whole(0); a.call(0x4E68316C, 1, 0); a.call(0x1D8C324A, 0, 0); a.whole(500); a.call(0x04D72200, 1, 0); until(0x4ECE1AD2); a.word(name); a.call(0x62EF058E, 1, 0); a.whole(500); a.call(0x04D72200, 1, 0); a.get(index); a.whole(1); a.call(0x1A6203EA, 2, 0); auto rest = a.label(); a.mark(rest); wait(100); a.jump(rest); return a.script(8, key);
}
} // namespace iv
