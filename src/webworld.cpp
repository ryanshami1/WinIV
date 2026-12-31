// WinIV: the game's internet as a whole, and the café's computer that shows it.
#include "web.h"
#include <algorithm>
#include <cmath>

namespace iv {
using K = WebBox::Kind;
static bool ends(const std::string& s, const std::string& e) { return s.size() >= e.size() && !s.compare(s.size() - e.size(), e.size(), e); }

std::string WebWorld::folder(const std::string& address) { auto a = lower(address); for (auto& c : a) if (c == '\\') c = '/'; if (ends(a, ".html")) a.resize(a.size() - 5); else if (a.find('/') == a.npos) a += "/index"; else if (a.back() == '/') a += "index"; return a; }
bool WebWorld::has(const Library& l, const std::string& from, const std::string& address) { auto k = lower(from) + "pc/html/" + (address.empty() ? "" : folder(address) + ".whm"); for (auto& i : l.items) if (!i.entry && !lower(i.name).compare(0, k.size(), k)) return true; return false; }
WebWorld::WebWorld(std::shared_ptr<const Library> l, const std::string& f) : lib(std::move(l)), from(f), letters(*lib) {
    for (auto& i : lib->items) if (!i.entry) { auto n = lower(i.name); if (n.find("pc/html/") != n.npos || n.find("pc/textures/") != n.npos || n.find("common/text/") != n.npos) files.emplace(n, &i); }
    // The episode's own words go before the main game's, and the main table before the others.
    for (auto& e : from.empty() ? std::vector<std::string>{""} : std::vector<std::string>{from, ""}) if (auto i = file(e + "common/text/american.gxt")) if (auto w = Words::open(i->load())) for (bool main : {true, false}) for (auto& t : w->tables) if ((t.name == "MAIN") == main) for (auto& q : t.lines) { texts.emplace(q.key, q.text); tables[lower(t.name)].emplace(q.key, q.text); }
    for (int i = from.empty() ? 0 : 15; i < (from.empty() ? 15 : 40); i++) if (texts.count(joaat("WEBADDRESS_" + std::to_string(i)))) adverts.push_back(i);
    if (auto i = lib->find("computermain.sco", from); i && lib->key) names = WebScript::names(i->load(), *lib->key);
}
const Item* WebWorld::file(const std::string& p) const { auto i = files.find(lower(lib->live(p))); if (i == files.end()) i = files.find(lower(p)); return i == files.end() ? nullptr : i->second; }
std::string WebWorld::word(const std::string& label) const { auto i = texts.find(joaat(label)); if (i == texts.end()) return {}; std::string o; for (char c : i->second) if (c == '\n') o += "<br>"; else o += c; return o; }
std::shared_ptr<WebMemory> WebWorld::memory(const Data* save, uint32_t luck) const { return std::make_shared<WebMemory>(save, episode(), adverts, luck); }
bool WebWorld::exists(const std::string& a) const { auto p = "pc/html/" + folder(a) + ".whm"; return made.count(p) || (!from.empty() && file(from + p)) || file(p); }
std::vector<std::string> WebWorld::all() const { std::set<std::string> o; for (auto& [n, i] : files) { auto k = n.find("pc/html/"); auto e = n.substr(0, k); if (k == n.npos || !ends(n, ".whm") || (!e.empty() && e != lower(from))) continue; o.insert(n.substr(k + 8, n.size() - k - 12)); } for (auto& [n, d] : made) o.insert(n.substr(8, n.size() - 12)); return {o.begin(), o.end()}; }
std::shared_ptr<const WebPage> WebWorld::page(const std::string& a) {
    auto f = folder(a); if (auto i = pages.find(f); i != pages.end()) return i->second; auto p = "pc/html/" + f + ".whm"; Data d; if (auto i = made.find(p); i != made.end()) d = i->second; else { const Item* k = from.empty() ? nullptr : file(from + p); if (!k) k = file(p); if (!k) return nullptr; d = k->load(); }
    std::shared_ptr<const WebPage> q; try { q = std::make_shared<WebPage>(d, "p/" + f, [this](const std::string& s) { return word(s); }); } catch (const std::exception&) { return nullptr; } if (pages.size() > 40) pages.clear(); return pages[f] = q;
}
void WebWorld::put(const std::vector<Write>& w) { made.clear(); pages.clear(); for (auto& x : w) if (x.data) made[lower(x.name)] = *x.data; }
std::string WebWorld::full(const std::string& link, const std::string& at) const { if (exists(link) || !lower(link).compare(0, 4, "www.")) return link; auto s = at.rfind('/'); auto t = (s == at.npos ? at : at.substr(0, s)) + "/" + link; return exists(t) ? t : link; }
std::unique_ptr<WebScript> WebWorld::script(const std::string& address, std::shared_ptr<WebMemory> m, const std::vector<int32_t>& numbers, const std::string& asked) const {
    auto a = lower(address); std::string name; auto look = [&](const std::string& s) { if (name.empty()) if (auto i = names.find(joaat(s)); i != names.end()) name = i->second; }; if (a == wrong) name = "webError"; look(a); look(a + "/index.html"); if (ends(a, "/index.html")) look(a.substr(0, a.size() - 11)); if (name.empty() || !lib->key) return nullptr; auto i = lib->find(lower(name) + ".sco", from); if (!i) return nullptr;
    auto brs = [](std::string s) { std::string o; for (char c : s) if (c == '\n') o += "<br>"; else o += c; return o; };
    return std::make_unique<WebScript>(i->load(), *lib->key, std::move(m), asked, numbers, [this, brs](const std::string& l, const WebScript::Table& first) -> std::optional<std::string> { auto h = joaat(l); if (auto f = first.find(h); f != first.end()) return brs(f->second); if (auto f = texts.find(h); f != texts.end()) return brs(f->second); return {}; }, [this](const std::string& n) { auto t = tables.find(lower(n)); return t == tables.end() ? WebScript::Table{} : t->second; });
}
const Photo* WebWorld::picture(const std::string& p) {
    auto e = p.rfind('/'); if (p.size() < 5 || e == p.npos || e < 2) return nullptr; auto n = p.substr(e + 1), f = p.substr(2, e - 2); if (p[0] == 'p') { auto q = page(f + ".html"); if (!q) return nullptr; auto i = q->pictures.find(n); return i == q->pictures.end() ? nullptr : &i->second; }
    f = lower(f); auto s = sheets.find(f); if (s == sheets.end()) { s = sheets.emplace(f, std::map<std::string, Photo>{}).first; auto q = "pc/textures/" + f + ".wtd"; const Item* i = from.empty() ? nullptr : file(from + q); if (!i) i = file(q); if (i) try { if (auto r = Resource::open(i->load())) for (auto& [k, t] : textures(*r)) s->second.emplace(WebPage::plain(t.name), Photo(t)); } catch (const std::exception&) {} } auto i = s->second.find(n); return i == s->second.end() ? nullptr : &i->second;
}
WebSheet WebWorld::sheet(const WebPage& p, const std::string& address, const WebMemory& m, const std::map<std::string, std::string>& filled) {
    std::map<std::string, std::string> all; static const std::map<std::string, std::tuple<const char*, int, int>> sizes{{"banner", {"banner", 512, 80}}, {"xlarge", {"extraLarge", 404, 204}}, {"large", {"large", 176, 352}}, {"medium", {"medium", 176, 176}}, {"small", {"small", 128, 204}}};
    for (auto& o : p.objects) { auto w = lower(o); if (w.compare(0, 7, "advert_")) continue; auto e = w.rfind('_'); if (e < 8) continue; auto s = sizes.find(w.substr(7, e - 7)); if (s == sizes.end()) continue; auto [n, x, y] = s->second; auto i = std::to_string(m.globals[size_t(948 + std::abs(std::atoi(w.c_str() + e + 1)) % 5)]); all[o] = "<a href=\"" + word("WEBADDRESS_" + i) + "\"><img src=\"" + n + "\" txd=\"webAdverts_" + i + "\" width=\"" + std::to_string(x) + "\" height=\"" + std::to_string(y) + "\" border=\"0\"/></a>"; }
    if (std::count(p.objects.begin(), p.objects.end(), "iconWEB")) { auto icon = [](const char* pic, const char* label, const char* n) { return std::string("<table width=\"108\" height=\"96\" border=\"0\" cellpadding=\"0\" cellspacing=\"10\"><tr><td width=\"88\" height=\"44\" align=\"center\"><a href=\"") + n + "\"><img src=\"imgs/" + pic + "\" width=\"44\" height=\"44\" border=\"0\"/></a></td></tr><tr><td width=\"88\" height=\"22\" align=\"center\" class=\"osBackground\">" + label + "</td></tr></table>"; }; all["iconWEB"] = icon("butinternet.jpg", "WEB", "1001"); all["iconLOGOUT"] = icon("butlogout.jpg", "LOGOUT", "1000"); all["HDgap"] = "<tr><td width=\"640\" height=\"160\" colspan=\"3\"></td></tr>"; }
    for (auto& [k, v] : filled) if (!v.empty() || !all.count(k)) all[k] = v;
    auto body = p.body; auto f = "p/" + folder(address); auto fill = [&](auto& me, WebBox& b, K in) -> void { if (b.kind == K::object) { if (auto i = all.find(b.own); i != all.end()) { b.kids = webParts(i->second, b.style, in == K::table || in == K::row ? in : K::inside, p.rules, f, [this](const std::string& s) { return word(s); }); return; } } auto k = b.kind == K::object ? in : b.kind; for (auto& c : b.kids) me(me, c, k); }; fill(fill, body, K::inside);
    return WebSheet(body, letters, [this](const std::string& s) { auto q = picture(s); return q ? std::pair(q->width, q->height) : std::pair(0, 0); });
}

// The computer ----------------------------------------------------------------------------
namespace { struct Part { const char* name; double x, y, w, h; }; constexpr Part parts[] = {{"bar", .5, .08, .75, .16}, {"back", .635, .09, .05, .06}, {"forward", .68, .09, .05, .06}, {"mail", .78, .09, .05, .06}, {"home", .83, .09, .05, .06}, {"address", .37, .09, .464, .058}, {"track", .865, .58, .02, .84}, {"left", .0625, .5, .125, 1}, {"right", .9375, .5, .125, 1}, {"edge1", .12, .5, .01, 1}, {"edge2", .88, .5, .01, 1}}; }
Cafe::Cafe(std::shared_ptr<WebWorld> w, const Data* save, uint32_t luck) : world(std::move(w)), memory(world->memory(world->from.empty() ? save : nullptr, luck)) { past = {{WebWorld::desktop, {}}}; open(); }
void Cafe::visit(const std::string& a, const std::vector<int32_t>& n) { past.resize(size_t(spot) + 1); past.push_back({a, n}); spot++; open(); }
void Cafe::go(int by) { if (can(by)) { spot += by; open(); } }
/// The game takes a moment for every page.
void Cafe::open() { if (script) script->leave(); script.reset(); sounds.push_back({WebScript::Sound::Kind::quiet, {}, 0}); opening = waiting = true; ready = clock + (past[size_t(spot)].address == WebWorld::desktop ? 0.06 : 0.28); }
void Cafe::show() {
    opening = waiting = false; auto v = past[size_t(spot)]; address = v.address; if (built) own->leave(); built = own && own->owns(address); if (built) { shown.reset(); desk = false; url = address; typing.reset(); over.clear(); trouble.clear(); at = 0; lay(); return; } shown = world->page(address); if (!shown) { address = WebWorld::wrong; shown = world->page(address); } desk = v.address == WebWorld::desktop; url = desk ? "" : v.address; typing.reset(); over.clear(); at = 0; changed = true; if (!shown) { trouble = "The game's web pages can't be read from this folder."; return; }
    script = world->script(address, memory, v.numbers, v.address); if (script) script->run(); lay(); hear(); if (script) script->changed = false; if (moved()) return; next = clock + 0.1;
}
void Cafe::lay() { if (built) { WebStyle st; st.ink = 0xFF333333; st.size = 14; WebBox b; b.kind = WebBox::Kind::block; b.style = st; b.kids = webParts(own->html(), st, WebBox::Kind::inside, own->rules(), "p/built", [](const std::string&) { return std::string(); }); sheet = WebSheet(b, world->letters, [](const std::string&) { return std::pair(0, 0); }); } else if (shown) sheet = world->sheet(*shown, address, *memory, script ? script->filled : std::map<std::string, std::string>{}); scroll(0); changed = true; }
void Cafe::hear() { if (!script) return; for (auto& s : script->sounds) sounds.push_back(s); script->sounds.clear(); }
bool Cafe::moved() { auto n = memory->next(); if (!n) return false; visit(n->address, {n->numbers[0], n->numbers[1], n->numbers[2]}); return true; }
void Cafe::step(double t) { clock = t; if (opening) { if (ready > t + 1) ready = t + 0.28; if (t >= ready) show(); return; } if (!script || script->done || t < next) return; next = t + 0.1; script->run(); hear(); if (moved()) return; if (script->changed) { script->changed = false; lay(); } }
void Cafe::link(const std::string& h) {
    if (lower(h) == "back") { go(-1); return; } if (built && !h.empty() && (h[0] == '@' || isdigit(uint8_t(h[0])))) { bool up = false; if (auto a = own->click(h, up)) { visit(*a); return; } if (up) at = 0; lay(); return; } char* e; long n = std::strtol(h.c_str(), &e, 10); if (h.empty() || *e) { if (!h.empty() && h != "#") visit(world->full(h, address)); return; }
    if (n == 1001) visit(WebWorld::home); else if (n == 1000 && address == WebWorld::desktop) { past.resize(1); spot = 0; open(); } else if (script) { script->run(int32_t(n)); hear(); if (moved()) return; if (script->changed) { script->changed = false; lay(); } }
}
bool Cafe::follow(const std::string& l) { for (auto& i : sheet.items) if (i.link == l) { link(l); return true; } return false; }
void Cafe::scroll(double d) { double was = at; at = std::clamp(at + d, 0., whole() - high()); if (at != was) changed = true; }
std::string Cafe::button(double x, double y) const { if (!desk) for (auto& p : parts) for (auto n : {"back", "forward", "mail", "home", "address"}) if (!strcmp(n, p.name) && std::abs(x - p.x) < p.w / 2 && std::abs(y - p.y) < p.h / 2) return n; return {}; }
void Cafe::mouse(double x, double y) { std::string o; double top = desk ? 0 : .16; if (x > .125 && x < (desk ? .875 : .855) && y >= top) o = sheet.link((x - .125) / .75 * 640, (y - top) * 640 + at); if (o != over) { over = o; changed = true; } }
void Cafe::press(double x, double y) {
    if (waiting) return; mouse(x, y); auto b = button(x, y); using S = WebScript::Sound; if (b != "back" && b != "forward") sounds.push_back({S::Kind::named, "MOUSE_SINGLE_CLICK", 0}); if (b == "address") { typing = ""; changed = true; return; } if (typing) { typing.reset(); changed = true; } if (built && own->typing() && (over.empty() || over[0] != '@')) { own->leave(); lay(); }
    if (b == "back" || b == "forward") { int by = b == "back" ? -1 : 1; if (can(by)) { sounds.push_back({S::Kind::named, "WEB_BACK_OR_FORWARD_SHORTCUT", 0}); go(by); } return; } if (b == "home") { visit(WebWorld::home); return; } if (b == "mail") { visit(WebWorld::mail); return; }
    if (!desk && std::abs(x - .865) < .012 && y > .16) { held = y; double top = .16 + .84 * at / whole(), h = .84 * high() / whole(); if (y < top || y > top + h) scroll((y - top - h / 2) / .84 * whole()); return; } if (!over.empty()) link(std::string(over));
}
void Cafe::drag(double y) { if (held) { scroll((y - *held) / .84 * whole()); held = y; } }
void Cafe::wheel(double n) { if (!desk) scroll(n * 60); }
void Cafe::type(char32_t c) { if (!typing && built && own->typing()) { if (c < 32 || c == 127 || c > 0x7FF) return; std::string s; if (c < 128) s += char(c); else { s += char(0xC0 | c >> 6); s += char(0x80 | (c & 63)); } own->type(s); sounds.push_back({WebScript::Sound::Kind::named, "COMPUTER_KEYBOARDS_TYPING_HIT_A_KEY", 0}); lay(); return; } if (!typing) { if (c == ' ' && !desk) scroll(400); return; } if (c < 32 || c == 127 || typing->size() >= 60) return; if (c < 128) *typing += char(c); else if (c < 0x800) { *typing += char(0xC0 | c >> 6); *typing += char(0x80 | (c & 63)); } else return; sounds.push_back({WebScript::Sound::Kind::named, "COMPUTER_KEYBOARDS_TYPING_HIT_A_KEY", 0}); changed = true; }
void Cafe::key(Key k) {
    if (typing) { changed = true; if (k == Key::escape) typing.reset(); else if (k == Key::enter) { auto t = *typing; typing.reset(); auto a = t.find_first_not_of(' '), b = t.find_last_not_of(' '); if (a != t.npos) { t = t.substr(a, b - a + 1); if (world->exists(t) || !elsewhere || !elsewhere(t)) visit(t); } } else if (k == Key::erase) { while (!typing->empty() && (uint8_t(typing->back()) & 0xC0) == 0x80) typing->pop_back(); if (!typing->empty()) typing->pop_back(); sounds.push_back({WebScript::Sound::Kind::named, "COMPUTER_KEYBOARDS_TYPING_HIT_A_KEY", 0}); } return; }
    if (built && own->typing()) { if (k == Key::erase) own->erase(); else if (k == Key::enter) own->enter(); else if (k == Key::escape) own->leave(); if (k == Key::erase || k == Key::enter || k == Key::escape) { sounds.push_back({WebScript::Sound::Kind::named, "COMPUTER_KEYBOARDS_TYPING_HIT_A_KEY", 0}); lay(); return; } }
    if (desk) return; switch (k) { case Key::up: scroll(-40); break; case Key::down: scroll(40); break; case Key::pageUp: scroll(-400); break; case Key::pageDown: scroll(400); break; case Key::home: scroll(-1e6); break; case Key::end: scroll(1e6); break; case Key::erase: go(-1); break; default: break; }
}
const Photo* Cafe::pointer() { return world->picture(std::string("t/computer/") + (waiting ? "mousewait" : over.empty() ? "mousepointer" : "mouselink")); }
void Cafe::draw(Photo& p) {
    changed = false; double W = p.width, H = p.height; Frame all{0, 0, W, H}; paint(p, all, {0, 0, 0, 1}, all); auto spotOf = [&](double x, double y, double w, double h) { double a = std::round((x - w / 2) * W), b = std::round((y - h / 2) * H); return Frame{a, b, std::round((x + w / 2) * W) - a, std::round((y + h / 2) * H) - b}; }; auto part = [&](const char* n) { for (auto& q : parts) if (!strcmp(q.name, n)) return spotOf(q.x, q.y, q.w, q.h); return Frame{}; };
    auto image = [&](const std::string& n, const Frame& r) { if (auto q = world->picture("t/" + n)) paint(p, *q, {0, 0, double(q->width), double(q->height)}, r, all); }; auto shade = [](uint32_t c) { return Shade{float(c >> 16 & 255) / 255, float(c >> 8 & 255) / 255, float(c & 255) / 255, 1}; };
    auto port = spotOf(.5, desk ? .5 : .58, .75, desk ? 1 : .84); if (shown || !sheet.items.empty()) { paint(p, port, shade(shown ? shown->back : 0xFFFFFF), all); sheet.draw(p, world->letters, [this](const std::string& s) { return world->picture(s); }, port.w / 640, port.h / high(), at, port, over); }
    image("webborders/twatleft", part("left")); image("webborders/twatright", part("right")); image("browser/side", part("edge1")); image("browser/side", part("edge2")); if (desk) return;
    image("browser/topbarpattern", part("bar")); image(can(-1) ? "browser/backbut" : "browser/backbutoff", part("back")); image(can(1) ? "browser/forbut" : "browser/forbutoff", part("forward")); image("browser/mailbut", part("mail")); image("browser/homebut", part("home"));
    auto a = part("address"); double e = std::max(1., std::round(.004 * H)); paint(p, a, {0, 0, 0, 1}, all); Frame in{a.x + e, a.y + e, a.w - 2 * e, a.h - 2 * e}; paint(p, in, typing ? shade(0xFAFFD7) : shade(0xFFFFFF), all); double z = .025 * H; world->letters.write(p, typing ? *typing + "|" : url, (.37 - .49 * .46) * W, .076 * H, z * 1.111, z * 1.0493, {0, 0, 0, 1}, in);
    paint(p, part("track"), shade(0x999594), all); double h = .84 * high() / whole(); paint(p, spotOf(.866, .16 + .84 * at / whole() + h / 2, .016, h - .001), shade(0xB5B5B5), all);
}
} // namespace iv
