// WinIV: the window and its pages.
#include "gpu.h"
#include "../src/more.h"
#include <dwmapi.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <windowsx.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <fstream>
#include <functional>
#include <mutex>
#include <sstream>
#include <thread>
namespace fs = std::filesystem;
using Act = std::function<void()>;

namespace look { constexpr uint32_t panel = 0x1D1D21, cobalt = 0x004FF0, cyan = 0x0F8CC7, magenta = 0xD90073, orange = 0xDE5C00, emerald = 0x008A00, steel = 0x526178, teal = 0x008080, violet = 0x8C1AD9, grey = 0x4B4B52; constexpr float dim = 0.55f; }
static uint32_t color(iv::Kind k) { using namespace look; const uint32_t c[] = {cyan, magenta, orange, emerald, cobalt, steel, teal, violet, grey}; return c[int(k)]; }
static std::wstring number(size_t n) { auto s = std::to_wstring(n); for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), L","); return s; }
static std::wstring bytes(size_t n) { wchar_t b[40]; if (n < 1000) swprintf(b, 40, L"%zu bytes", n); else if (n < 1000000) swprintf(b, 40, L"%.0f KB", double(n) / 1e3); else swprintf(b, 40, L"%.1f MB", double(n) / 1e6); return b; }

struct Scroll { float at = 0; };
struct Hit { Box b; Act click; std::function<void(float, float, float, float)> drag; std::function<void(float)> wheel; Act twice; };
/// What an opened file turned into.
struct Content { enum What { plain, scene, pictures, text, sound, bank } what = plain; Scene model; std::vector<std::pair<std::string, Picture>> sheet; std::vector<std::wstring> lines; std::string note, unit; iv::Sound sound; std::optional<iv::SoundBank> bank; };
/// Plays one sound. Windows' oldest sound calls are enough for that, and every version has them.
class Speaker {
public:
    ~Speaker() { stop(); }
    void play(iv::Sound s, double from = 0) { stop(); sound = std::move(s); begin(from); }
    void stop() { if (out) { waveOutReset(out); waveOutUnprepareHeader(out, &head, sizeof head); waveOutClose(out); out = nullptr; } paused = false; }
    void toggle() { if (!sound.rate) return; if (!playing() && !paused) { begin(at() >= length() - 0.05 ? 0 : at()); return; } if (paused) waveOutRestart(out); else waveOutPause(out); paused = !paused; }
    void seek(double t) { bool p = paused; stop(); begin(t); if (p && out) { waveOutPause(out); paused = true; } }
    bool playing() const { return out && !paused && !(head.dwFlags & WHDR_DONE); }
    bool loaded() const { return sound.rate > 0; }
    double length() const { return sound.seconds(); }
    double at() const { if (!out) return start; MMTIME t{}; t.wType = TIME_SAMPLES; waveOutGetPosition(out, &t, sizeof t); double n = t.wType == TIME_SAMPLES ? t.u.sample : t.wType == TIME_BYTES ? t.u.cb / 4.0 : 0; return std::min(length(), start + n / sound.rate); }
    void forget() { stop(); sound = {}; start = 0; }
private:
    void begin(double t) {
        if (!sound.rate || sound.samples.empty()) return; start = std::clamp(t, 0.0, length()); size_t n = sound.samples.size() / 2, a = std::min(n - 1, size_t(start * sound.rate)); WAVEFORMATEX f{WAVE_FORMAT_PCM, 2, DWORD(sound.rate), DWORD(sound.rate) * 4, 4, 16, 0};
        if (waveOutOpen(&out, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) { out = nullptr; throw iv::Problem("Windows has nowhere to play sound."); } head = {}; head.lpData = reinterpret_cast<LPSTR>(sound.samples.data() + 2 * a); head.dwBufferLength = DWORD((n - a) * 4); waveOutPrepareHeader(out, &head, sizeof head); waveOutWrite(out, &head, sizeof head);
    }
    HWAVEOUT out = nullptr; WAVEHDR head{}; iv::Sound sound; double start = 0; bool paused = false;
};
static std::wstring clock(double s) { int t = int(s); wchar_t b[24]; swprintf(b, 24, L"%d:%02d", t / 60, t % 60); return b; }
using Reader = std::function<std::shared_ptr<Content>(const iv::Library&, const iv::Item&)>;

static void put(Content& c, const std::string& all) { std::wstringstream s(wide(all)); for (std::wstring l; std::getline(s, l);) { while (!l.empty() && l.back() == L'\r') l.pop_back(); std::replace(l.begin(), l.end(), L'\t', L' '); c.lines.push_back(l.substr(0, 600)); } c.what = Content::text; }
/// Names found once for a game and shared by every file that is opened.
static const iv::Names& namesOf(const iv::Library& lib) { static std::mutex m; static std::map<const iv::Library*, std::unique_ptr<iv::Names>> all; std::lock_guard g(m); auto& n = all[&lib]; if (!n) n = std::make_unique<iv::Names>(lib); return *n; }
static std::shared_ptr<Content> readItem(const iv::Library& lib, const iv::Item& i) {
    auto c = std::make_shared<Content>();
    if (i.kind == iv::Kind::script && lib.key) { auto& n = namesOf(lib); auto s = iv::readScript(i.load(), *lib.key, [&](uint32_t h) { return n.model(h); }, [&](const std::string& w) { return n.word(w, i.episode); }); put(*c, s.text); c->unit = iv::stem(i.name); return c; }
    if (iv::extension(i.name) == "gxt") { auto w = iv::Words::open(i.load()); if (!w) throw iv::Problem("This text couldn't be read."); for (auto& t : w->tables) for (auto& l : t.lines) { wchar_t b[40]; swprintf(b, 40, L"%-9ls%08X   ", wide(t.name).c_str(), l.key); auto s = wide(l.text); std::replace(s.begin(), s.end(), L'\n', L' '); c->lines.push_back(b + s.substr(0, 600)); } c->what = Content::text; return c; }
    if (i.kind == iv::Kind::audio) { auto d = i.load(); if (auto t = iv::openTrack(d, iv::stem(i.name))) { c->sound = std::move(*t); c->what = Content::sound; } else if (auto b = iv::SoundBank::open(std::move(d))) { c->bank = std::move(b); c->what = Content::bank; } else c->note = "This file has no sound in it that WinIV knows."; return c; }
    if (i.kind == iv::Kind::collision) { c->model.model = iv::openCollision(lib, i); if (c->model.model.meshes.empty()) { c->note = "There are no shapes in this one."; return c; } for (auto& [n, t] : c->model.model.textures) c->model.pictures[n] = {t.width, t.height, t.pixels()}; c->what = Content::scene; c->unit = "surfaces"; return c; }
    if (i.kind == iv::Kind::model) { c->model.model = iv::openModel(lib, i); if (c->model.model.meshes.empty()) { c->note = "There's nothing to draw in this one."; return c; } for (auto& [n, t] : c->model.model.textures) { c->model.pictures[n] = {t.width, t.height, t.pixels()}; t.data = {}; } c->what = Content::scene; }
    else if (i.kind == iv::Kind::texture) { for (auto& t : iv::openTextures(i)) c->sheet.push_back({t.name, {t.width, t.height, t.pixels()}}); c->what = Content::pictures; if (c->sheet.empty()) { c->what = Content::plain; c->note = "There are no pictures in this one."; } }
    else if (i.kind == iv::Kind::text && iv::extension(i.name) != "gxt") put(*c, iv::openText(i));
    else c->note = "WinIV can't show this kind yet. You can save it as a file.";
    return c;
}
/// Names inside the game's files can be anything in a mod, so only a plain file name is left of them.
static std::string safeName(const std::string& s) {
    std::string n; for (char c : s.substr(0, 100)) n += static_cast<unsigned char>(c) < 32 || strchr("\\/:*?\"<>|", c) ? '_' : c; while (!n.empty() && (n.back() == '.' || n.back() == ' ')) n.pop_back();
    auto base = iv::lower(n.substr(0, n.find('.'))); bool taken = base == "con" || base == "prn" || base == "aux" || base == "nul" || (base.size() == 4 && (base.rfind("com", 0) == 0 || base.rfind("lpt", 0) == 0)); return n.empty() || taken ? "_" + n : n;
}
/// Writes the model as OBJ with its pictures in a folder beside it. Up is y, as most programs have it.
static void saveObj(const Scene& s, const fs::path& to) {
    std::ofstream o(to, std::ios::binary), m(fs::path(to).replace_extension(".mtl"), std::ios::binary); if (!o || !m) throw iv::Problem("The file couldn't be written."); o << "mtllib " << iv::text(fs::path(to).replace_extension(".mtl").filename()) << "\n"; size_t base = 1, k = 0; char b[200]; auto folder = fs::path(to.stem()) += "_textures";
    for (auto& x : s.model.meshes) {
        auto t = x.material.textures.find(iv::Material::diffuse); std::string tex = t != x.material.textures.end() && s.pictures.count(t->second) ? t->second : "";
        m << "newmtl m" << k << "\nKd 1 1 1\n"; if (!tex.empty()) m << "map_Kd " << iv::text(folder) << "/" << safeName(tex) << ".png\n"; o << "o part" << k << "\n";
        for (auto& v : x.vertices) { snprintf(b, sizeof b, "v %g %g %g\nvt %g %g\nvn %g %g %g\n", v.at.x, v.at.z, -v.at.y, v.u, 1 - v.v, v.normal.x, v.normal.z, -v.normal.y); o << b; }
        o << "usemtl m" << k++ << "\n"; for (size_t i = 0; i + 2 < x.indices.size(); i += 3) { o << "f"; for (size_t j = 0; j < 3; j++) { size_t n = base + x.indices[i + j]; o << " " << n << "/" << n << "/" << n; } o << "\n"; } base += x.vertices.size();
    }
    o.flush(); m.flush(); if (!o || !m) throw iv::Problem("The file couldn't be written completely."); if (!s.pictures.empty()) fs::create_directories(to.parent_path() / folder); for (auto& [n, p] : s.pictures) writePng(to.parent_path() / folder / iv::path(safeName(n) + ".png"), p.width, p.height, p.rgba.data());
}

/// Places where the game usually is. Only looks.
static std::vector<fs::path> guesses() {
    std::vector<fs::path> o; auto reg = [](HKEY root, const wchar_t* k, const wchar_t* v) { wchar_t b[1024]; DWORD n = sizeof b; return RegGetValueW(root, k, v, RRF_RT_REG_SZ, nullptr, b, &n) == ERROR_SUCCESS ? std::wstring(b) : std::wstring(); };
    for (auto k : {L"SOFTWARE\\WOW6432Node\\Rockstar Games\\Grand Theft Auto IV", L"SOFTWARE\\Rockstar Games\\Grand Theft Auto IV"}) if (auto s = reg(HKEY_LOCAL_MACHINE, k, L"InstallFolder"); !s.empty()) o.push_back(s);
    std::vector<fs::path> steam; if (auto s = reg(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath"); !s.empty()) steam.push_back(s); steam.push_back(L"C:\\Program Files (x86)\\Steam");
    for (size_t i = 0, n = steam.size(); i < n; i++) { std::ifstream f(steam[i] / "steamapps/libraryfolders.vdf"); for (std::string l; std::getline(f, l);) { auto a = l.find("\"path\""); if (a == l.npos) continue; auto b = l.find('"', a + 6), e = l.rfind('"'); if (b == l.npos || e <= b) continue; std::string p; for (size_t c = b + 1; c < e; c++) { if (l[c] == '\\' && c + 1 < e && l[c + 1] == '\\') c++; p += l[c]; } steam.push_back(iv::path(p)); } }
    for (auto& s : steam) o.push_back(s / "steamapps/common/Grand Theft Auto IV"); o.push_back(L"C:\\Program Files (x86)\\Rockstar Games\\Grand Theft Auto IV"); o.push_back(L"C:\\Program Files\\Rockstar Games\\Grand Theft Auto IV"); return o;
}

class App {
public:
    enum class Page { start, files };
    HWND hwnd = nullptr; std::unique_ptr<Gpu> gpu; float w = 1280, h = 800, scale = 1; bool direct = false, calm = false;
    std::shared_ptr<iv::Library> lib; Page page = Page::start; int kind = -1; std::string archive; std::wstring search; std::vector<size_t> shown; size_t item = SIZE_MAX; std::shared_ptr<Content> content; Camera camera; int picture = 0, chosen = -1; Speaker speaker;
    std::wstring notice; bool busy = false, opening = false; std::string trouble; Reader reader = readItem;

    void start() { if (auto f = settings(); !f.empty()) return load(iv::path(f)); for (auto& g : guesses()) if (auto p = iv::Library::locate(g)) return load(*p); }
    void load(const fs::path& p) {
        if (busy) return; busy = true; trouble.clear(); uint64_t memo = this->memo;
        work([this, p, memo]() mutable -> Act { std::shared_ptr<iv::Library> l; std::string bad; try { l = std::make_shared<iv::Library>(p, memo); } catch (const std::exception& e) { bad = e.what(); }
            return [this, l, bad, p, memo] { busy = false; if (!l) { trouble = bad; return; } this->memo = memo; keep(iv::text(l->root)); take(l); if (!l->problems.empty()) notice = number(l->problems.size()) + L" archives couldn't be read"; }; });
    }
    void take(std::shared_ptr<iv::Library> l) { lib = l; for (auto& c : count) c = 0; for (auto& i : l->items) count[int(i.kind)]++; item = SIZE_MAX; content.reset(); kind = -1; archive.clear(); search.clear(); go(Page::start); sift(); }
    void go(Page p) { if (p != page) since = now(); page = p; }
    void sift() {
        shown.clear(); files.at = 0; if (!lib) return; auto q = iv::lower(narrow(search));
        for (size_t i = 0; i < lib->items.size(); i++) { auto& x = lib->items[i]; if (kind >= 0 && int(x.kind) != kind) continue; if (!archive.empty() && x.archive != archive) continue; if (!q.empty() && iv::lower(x.name).find(q) == std::string::npos) continue; shown.push_back(i); }
    }
    void open(size_t n) {
        item = n; content.reset(); trouble.clear(); speaker.forget(); chosen = -1; camera = {}; picture = 0; lines.at = names.at = 0; opening = true; gpu->forgetPicture(); gpu->forgetScene(); int t = ++ticket; auto l = lib;
        work([this, n, t, l]() -> Act { std::shared_ptr<Content> c; try { c = reader(*l, l->items[n]); } catch (const std::exception& e) { c = std::make_shared<Content>(); c->note = e.what(); } return [this, c, t] { if (t != ticket) return; opening = false; content = c; }; });
    }

    // Drawing -----------------------------------------------------------------
    /// False when everything on the graphics card has to be made anew.
    bool draw() {
        hits.clear(); gpu->begin(scale); float t = calm ? 1 : std::min(1.0f, float(now() - since) / 0.45f), ease = 1 - std::pow(1 - t, 4.0f); gpu->fade = 1;
        if (!lib) setup(); else { header(); gpu->fade = ease; float dx = (1 - ease) * 70; if (page == Page::start) startPage(28 + dx); else filesPage(28 + dx); gpu->fade = 1; }
        if (!notice.empty()) { float x = gpu->width(notice, 13) + 28; Box b{w - x - 28, 32, x, 32}; gpu->fill(b, look::cobalt); gpu->text(notice, b, 13, 0xFFFFFF, 1, 400, 1); tap(b, [this] { notice.clear(); }); }
        moving = t < 1 || busy || opening || speaker.playing(); return gpu->end();
    }
    void setup() {
        float x = std::max(40.0f, w * 0.12f), y = h * 0.2f; gpu->logo({x, y, 92, 92}, true); gpu->text(L"WinIV", {x + 116, y - 6, 400, 100}, 64, 0xFFFFFF, 1, 200);
        if (busy) { gpu->text(L"reading your game", {x, y + 130, 700, 40}, 26, 0xFFFFFF, 1, 300); dots(x, y + 184, 420); return; }
        gpu->text(L"where is your GTA IV?", {x, y + 130, 700, 40}, 26, 0xFFFFFF, 1, 300); gpu->text(L"Choose the folder with GTAIV.exe in it. WinIV reads the files from there and leaves them as they are.", {x, y + 174, std::min(620.0f, w - 2 * x), 50}, 15, 0xFFFFFF, look::dim, 400, 0, true);
        button(L"choose the folder", x, y + 236, [this] { if (auto p = pickFolder()) load(*p); }); if (!trouble.empty()) gpu->text(wide(trouble), {x, y + 288, std::min(620.0f, w - 2 * x), 80}, 15, 0xFF8A5C, 1, 400, 0, true);
    }
    void header() { gpu->logo({28, 26, 40, 40}, true); float x = 90; for (auto [p, n] : {std::pair{Page::start, L"start"}, {Page::files, L"files"}}) { float k = gpu->width(n, 40, 200); Box b{x, 14, k + 4, 60}; bool on = page == p; gpu->text(n, b, 40, 0xFFFFFF, on ? 1 : over(b) ? 0.7f : 0.4f, 200); tap(b, [this, p = p] { go(p); }); x += k + 36; } }
    void startPage(float x0) {
        float x = x0, y = 104, side = 150, gap = 8; gpu->text(L"your game", {x, y, 500, 30}, 20, 0xFFFFFF, 1, 300); y += 40;
        auto tile = [&](const std::wstring& name, const std::wstring& value, uint32_t c, bool big, Act go) { float k = big ? side * 2 + gap : side; if (x > x0 && x + k > w - 28) { x = x0; y += side + gap; } Box b{x, y, k, side}; bool o = over(b); gpu->fill(b, c); if (o) gpu->frame(b, 0xFFFFFF, 0.7f, 2); gpu->text(value, {x + 14, y + 66, k - 20, 44}, big ? 38.0f : 27.0f, 0xFFFFFF, 1, 300); gpu->text(name, {x + 14, y + 112, k - 20, 24}, 14); tap(b, go); x += k + gap; };
        tile(L"files", number(lib->items.size()), look::cobalt, true, [this] { kind = -1; archive.clear(); search.clear(); sift(); go(Page::files); });
        for (int k = 0; k < iv::kinds; k++) if (count[k]) tile(wide(iv::title(iv::Kind(k))), number(count[k]), color(iv::Kind(k)), false, [this, k] { kind = k; archive.clear(); search.clear(); sift(); go(Page::files); });
        y += side + 34; gpu->text(L"game folder", {x0, y, 500, 28}, 20, 0xFFFFFF, 1, 300); gpu->text(wide(iv::text(lib->root)), {x0, y + 32, w - x0 - 28, 24}, 14, 0xFFFFFF, look::dim); button(L"choose another", x0, y + 66, [this] { if (auto p = pickFolder()) load(*p); });
        if (busy) dots(x0, y + 116, 300); if (!trouble.empty()) gpu->text(wide(trouble), {x0, y + 108, 600, 60}, 14, 0xFF8A5C, 1, 400, 0, true);
    }
    void filesPage(float x0) {
        float x = x0, y = 88; for (int k = -1; k < iv::kinds; k++) { if (k >= 0 && !count[k]) continue; std::wstring n = k < 0 ? L"all" : wide(iv::title(iv::Kind(k))); float a = gpu->width(n, 15); Box b{x, y, a + 2, 28}; gpu->text(n, b, 15, 0xFFFFFF, kind == k ? 1 : over(b) ? 0.75f : 0.45f); tap(b, [this, k] { kind = k; sift(); }); x += a + 16; }
        float top = 126, tall = h - top - 20; Box a{x0, top, 210, tall}, f{x0 + 226, top + 42, 330, tall - 42}, v{x0 + 576, top, w - x0 - 576 - 28, tall};
        list(a, archives, lib->archives.size() + 1, 28, [&](size_t n, Box r, bool o) { std::string id = n ? lib->archives[n - 1].id : ""; bool on = archive == id; if (on) gpu->fill(r, look::cobalt); else if (o) gpu->fill(r, 0xFFFFFF, 0.09f); gpu->text(n ? wide(iv::text(iv::path(id).filename())) : L"everywhere", {r.x + 8, r.y, r.w - 16, r.h}, 13, 0xFFFFFF, on || o ? 1 : 0.75f); }, [this](size_t n) { archive = n ? lib->archives[n - 1].id : ""; sift(); });
        Box s{f.x, top, f.w, 32}; gpu->fill(s, 0xFFFFFF, 0.92f); gpu->text(search.empty() ? L"search " + number(shown.size()) + L" files" : search, {s.x + 10, s.y, s.w - 44, 32}, 14, 0, search.empty() ? 0.5f : 1); if (!search.empty()) { float c = std::min(gpu->width(search, 14), s.w - 46); gpu->fill({s.x + 11 + c, s.y + 7, 1, 18}, 0); Box q{s.x + s.w - 32, s.y, 32, 32}; gpu->text(L"\u2715", q, 13, 0, 0.6f, 400, 1); tap(q, [this] { search.clear(); sift(); }); }
        if (shown.empty()) gpu->text(L"nothing here has that name", {f.x, f.y + 8, f.w, 28}, 14, 0xFFFFFF, look::dim);
        list(f, files, shown.size(), 44, [&](size_t n, Box r, bool o) { auto& i = lib->items[shown[n]]; bool on = shown[n] == item; if (on) gpu->fill(r, look::cobalt); else if (o) gpu->fill(r, 0xFFFFFF, 0.09f); gpu->fill({r.x, r.y + 6, 4, r.h - 12}, on ? 0xFFFFFF : color(i.kind)); gpu->text(wide(i.name), {r.x + 14, r.y + 3, r.w - 24, 22}, 14); gpu->text(bytes(i.size) + L"   " + wide(i.archive), {r.x + 14, r.y + 22, r.w - 24, 18}, 11, 0xFFFFFF, look::dim); }, [this](size_t n) { open(shown[n]); });
        if (v.w > 120) viewer(v);
    }
    void viewer(Box v) {
        if (item == SIZE_MAX) { gpu->fill(v, look::panel); gpu->text(L"pick a file to look at it", v, 20, 0xFFFFFF, 0.4f, 300, 1); return; }
        auto& i = lib->items[item]; gpu->text(wide(i.name), {v.x, v.y - 8, v.w, 40}, 26, 0xFFFFFF, 1, 300); std::wstring d = bytes(i.size); Box area{v.x, v.y + 60, v.w, v.h - 60 - 44}; float bx = v.x, by = v.y + v.h - 32;
        bx = button(L"save the file", bx, by, [this] { saveRaw(); }) + 8; if (opening || !content) { gpu->fill(area, look::panel); dots(area.x + 20, area.y + area.h / 2, std::max(60.0f, area.w - 40)); gpu->text(d, {v.x, v.y + 32, v.w, 20}, 13, 0xFFFFFF, look::dim); return; }
        auto& c = *content;
        switch (c.what) {
        case Content::scene: { d += L"   " + number(c.model.model.triangles()) + L" triangles   " + number(c.model.pictures.size()) + (!c.unit.empty() ? L" " + wide(c.unit) : c.model.pictures.size() == 1 ? L" texture" : L" textures"); gpu->scene(c.model, area, camera); button(L"save as a 3D model", bx, by, [this] { saveModel(); });
            Hit m; m.b = area; m.drag = [this](float dx, float dy, float, float) { camera.turn -= dx * 0.01f; camera.tilt = std::clamp(camera.tilt + dy * 0.01f, -1.5f, 1.5f); }; m.wheel = [this](float n) { camera.zoom = std::clamp(camera.zoom * std::pow(0.88f, n), 0.08f, 6.0f); }; m.twice = [this] { camera = {}; }; hits.push_back(m); break; }
        case Content::pictures: { picture = std::clamp(picture, 0, int(c.sheet.size()) - 1); auto& p = c.sheet[size_t(picture)]; d += L"   " + wide(p.first) + L"   " + std::to_wstring(p.second.width) + L" \u00D7 " + std::to_wstring(p.second.height); float side = c.sheet.size() > 1 && area.w > 300 ? 170.0f : 0.0f; gpu->fill(area, look::panel); gpu->picture(p.second, {area.x + 12, area.y + 12, area.w - side - 24, area.h - 24});
            if (side > 0) list({area.x + area.w - side, area.y, side, area.h}, names, c.sheet.size(), 30, [&](size_t n, Box r, bool o) { bool on = int(n) == picture; if (on) gpu->fill(r, look::cobalt); else if (o) gpu->fill(r, 0xFFFFFF, 0.09f); gpu->text(wide(c.sheet[n].first), {r.x + 8, r.y, r.w - 16, r.h}, 12); }, [this](size_t n) { picture = int(n); });
            button(L"save the picture", bx, by, [this] { savePicture(); }); break; }
        case Content::text: d += L"   " + number(c.lines.size()) + L" lines"; gpu->fill(area, look::panel); list({area.x, area.y + 6, area.w, area.h - 12}, lines, c.lines.size(), 18, [&](size_t n, Box r, bool) { gpu->text(std::to_wstring(n + 1), {r.x, r.y, 46, r.h}, 12, 0xFFFFFF, 0.3f, 400, 2, false, true); gpu->text(c.lines[n], {r.x + 58, r.y, r.w - 66, r.h}, 13, 0xFFFFFF, 0.9f, 400, 0, false, true); }, nullptr); break;
        case Content::sound: d += L"   " + clock(c.sound.seconds()) + L"   " + number(size_t(c.sound.rate)) + L" Hz"; gpu->fill(area, look::panel); wave(area, c.sound); player(area, [this] { auto k = content; speaker.play(k->sound); }); button(L"save as WAV", bx, by, [this] { auto k = content; saveSound(iv::stem(lib->items[item].name), [k] { return k->sound; }); }); break;
        case Content::bank: { auto& e = c.bank->entries; d += L"   " + number(e.size()) + (e.size() == 1 ? L" sound" : L" sounds"); gpu->fill(area, look::panel);
            list({area.x, area.y, area.w, area.h - 64}, names, e.size(), 30, [&](size_t n, Box r, bool o) { bool on = int(n) == chosen; if (on) gpu->fill(r, look::cobalt); else if (o) gpu->fill(r, 0xFFFFFF, 0.09f); wchar_t b[16]; swprintf(b, 16, L"%08x", e[n].hash); gpu->text(b, {r.x + 14, r.y, 120, r.h}, 13, 0xFFFFFF, 1, 400, 0, false, true); swprintf(b, 16, L"%.1f s", e[n].seconds()); gpu->text(b, {r.x + 140, r.y, 80, r.h}, 13, 0xFFFFFF, look::dim); }, [this](size_t n) { chosen = int(n); playChosen(); });
            player(area, [this] { if (chosen < 0) chosen = 0; playChosen(); }); if (chosen >= 0) button(L"save as WAV", bx, by, [this] { auto k = content; size_t n = size_t(chosen); char b[12]; snprintf(b, sizeof b, "%08x", k->bank->entries[n].hash); saveSound(b, [k, n] { return k->bank->decode(k->bank->entries[n]); }); }); break; }
        default: gpu->fill(area, look::panel); gpu->text(wide(c.note), {area.x + 20, area.y + 20, area.w - 40, area.h - 40}, 16, 0xFFFFFF, look::dim, 400, 0, true);
        }
        gpu->text(d, {v.x, v.y + 32, v.w, 20}, 13, 0xFFFFFF, look::dim);
    }
    void playChosen() { speaker.forget(); try { speaker.play(content->bank->decode(content->bank->entries[size_t(chosen)])); } catch (const std::exception& e) { notice = wide(e.what()); } }
    /// The outline of a sound, loud parts tall.
    void wave(Box a, const iv::Sound& s) { size_t n = s.samples.size() / 2; if (!n) return; float mid = a.y + (a.h - 64) / 2, room = (a.h - 64) / 2 - 20; int bars = std::max(1, int((a.w - 40) / 4)); for (int i = 0; i < bars; i++) { size_t from = n * size_t(i) / size_t(bars), to = std::max(from + 1, n * size_t(i + 1) / size_t(bars)), step = std::max<size_t>(1, (to - from) / 40); int top = 0; for (size_t k = from; k < to && k < n; k += step) top = std::max({top, std::abs(int(s.samples[2 * k])), std::abs(int(s.samples[2 * k + 1]))}); float h = std::max(1.0f, room * float(top) / 32768); bool past = speaker.loaded() && speaker.at() / speaker.length() > double(i) / bars; gpu->fill({a.x + 20 + float(i) * 4, mid - h, 3, h * 2}, past ? 0x3D7BFF : 0xFFFFFF, past ? 1 : 0.35f); } }
    void player(Box a, Act first) {
        float y = a.y + a.h - 50; bool on = speaker.playing(); button(on ? L"pause" : L"play", a.x + 14, y, [this, first] { try { if (speaker.loaded()) speaker.toggle(); else first(); } catch (const std::exception& e) { notice = wide(e.what()); } }); Box bar{a.x + 96, y, a.w - 96 - 124, 32}; if (bar.w < 20) return; gpu->fill({bar.x, y + 14, bar.w, 4}, 0xFFFFFF, 0.2f); double n = speaker.length(), t = speaker.at();
        if (n > 0) { float k = float(t / n) * bar.w; gpu->fill({bar.x, y + 14, k, 4}, 0x3D7BFF); gpu->fill({bar.x + k - 3, y + 8, 6, 16}, 0xFFFFFF); Hit h; h.b = bar; auto go = [this, bar, n](float x) { try { speaker.seek(std::clamp((x - bar.x) / bar.w, 0.0f, 1.0f) * n); } catch (const std::exception& e) { notice = wide(e.what()); } }; h.drag = [go](float dx, float, float x, float) { if (dx != 0) go(x); }; h.click = [this, go] { go(mx); }; hits.push_back(h); }
        gpu->text(clock(t) + L" / " + clock(n), {bar.x + bar.w + 12, y, 104, 32}, 13, 0xFFFFFF, look::dim); }
    void saveSound(const std::string& name, std::function<iv::Sound()> f) { save(wide(name) + L".wav", L"wav", [f](const fs::path& p) { auto d = f().wav(); std::ofstream o(p, std::ios::binary); o.write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size())); o.flush(); if (!o) throw iv::Problem("The file couldn't be written."); }); }
    /// The five dots that run across a Windows Phone while it works.
    void dots(float x, float y, float k) { if (calm) { gpu->fill({x, y, k, 4}, look::cobalt); return; } for (int n = 0; n < 5; n++) { float t = float(std::fmod(now() / 2.4 + 10 - n * 0.045, 1.0)) * 1.25f; if (t > 1) continue; float u = 2 * t - 1, p = 0.5f + 0.5f * (0.35f * u + 0.65f * u * u * u); gpu->fill({x + p * (k - 5), y, 5, 5}, 0x3D7BFF); } }
    float button(const std::wstring& s, float x, float y, Act go) { float k = gpu->width(s, 13) + 28; Box b{x, y, k, 32}; gpu->fill(b, look::cobalt); if (over(b)) gpu->frame(b, 0xFFFFFF, 0.7f, 2); gpu->text(s, b, 13, 0xFFFFFF, 1, 400, 1); tap(b, go); return x + k; }
    void list(Box b, Scroll& s, size_t n, float row, const std::function<void(size_t, Box, bool)>& paint, std::function<void(size_t)> pick) {
        float all = float(n) * row, most = std::max(0.0f, all - b.h); s.at = std::clamp(s.at, 0.0f, most); Hit r; r.b = b; r.wheel = [&s, row](float k) { s.at -= k * std::max(row, 28.0f) * 3; };
        if (pick) r.click = [this, &s, b, row, n, pick] { size_t k = size_t(std::max(0.0f, my - b.y + s.at) / row); if (k < n) pick(k); }; hits.push_back(r); gpu->clip(b);
        for (size_t k = size_t(s.at / row); k < n && float(k) * row < s.at + b.h; k++) { Box q{b.x, b.y + float(k) * row - s.at, b.w - (most > 0 ? 10 : 0), row}; paint(k, q, pick && b.has(mx, my) && q.has(mx, my)); }
        if (most > 0) { float th = std::max(28.0f, b.h * b.h / all), ty = b.y + s.at / most * (b.h - th); Box q{b.x + b.w - 6, ty, 6, th}, grab{b.x + b.w - 12, b.y, 12, b.h}; gpu->fill(q, 0xFFFFFF, over(grab) ? 0.5f : 0.22f); Hit g; g.b = grab; g.drag = [&s, b, th, most](float, float, float, float y) { s.at = std::clamp((y - b.y - th / 2) / (b.h - th), 0.0f, 1.0f) * most; }; hits.push_back(g); }
        gpu->unclip();
    }

    // The mouse and the keys ---------------------------------------------------
    void move(float x, float y) { if (held) held(x - mx, y - my, x, y); mx = x; my = y; }
    void down() { held = nullptr; pressed = {}; for (size_t i = hits.size(); i-- > 0;) if (hits[i].b.has(mx, my) && (hits[i].click || hits[i].drag)) { held = hits[i].drag; pressed = hits[i].b; armed = bool(hits[i].click); return; } }
    void up() { held = nullptr; if (!armed || !pressed.has(mx, my)) { armed = false; return; } armed = false; for (size_t i = hits.size(); i-- > 0;) if (hits[i].b.has(mx, my) && hits[i].click) { auto c = hits[i].click; c(); return; } }
    void twice() { for (size_t i = hits.size(); i-- > 0;) if (hits[i].b.has(mx, my)) { if (hits[i].twice) { auto c = hits[i].twice; c(); } else { down(); } return; } }
    void wheel(float n) { for (size_t i = hits.size(); i-- > 0;) if (hits[i].b.has(mx, my) && hits[i].wheel) { auto c = hits[i].wheel; c(n); return; } }
    void type(wchar_t c) { if (!lib) return; if (c == 27) { search.clear(); sift(); return; } if (c == 8) { if (!search.empty()) { search.pop_back(); sift(); } return; } if (c < 32 || c == 127) return; if (page != Page::files) go(Page::files); search += c; sift(); }
    void key(WPARAM k) {
        if (!lib || page != Page::files) return; if (GetKeyState(VK_CONTROL) < 0 && k == 'V') { if (IsClipboardFormatAvailable(CF_UNICODETEXT) && OpenClipboard(hwnd)) { if (auto d = GetClipboardData(CF_UNICODETEXT)) if (auto p = static_cast<const wchar_t*>(GlobalLock(d))) { for (; *p && search.size() < 200; p++) if (*p >= 32) search += *p; GlobalUnlock(d); } CloseClipboard(); sift(); } return; }
        if (shown.empty() || (k != VK_UP && k != VK_DOWN)) return; auto p = std::find(shown.begin(), shown.end(), item); size_t n = p == shown.end() ? 0 : size_t(p - shown.begin()); if (p != shown.end()) { if (k == VK_DOWN && n + 1 < shown.size()) n++; if (k == VK_UP && n) n--; } float room = h - 126 - 20 - 42; files.at = std::clamp(files.at, float(n + 1) * 44 - room, float(n) * 44); open(shown[n]);
    }
    void later(Act a) { if (direct) { a(); return; } { std::lock_guard g(lock); waiting.push_back(std::move(a)); } PostMessageW(hwnd, WM_APP, 0, 0); }
    void deliver() { std::vector<Act> a; { std::lock_guard g(lock); a.swap(waiting); } for (auto& f : a) f(); }
    bool moving = false; std::atomic<int> saving{0};
private:
    size_t count[iv::kinds]{}; Scroll archives, files, names, lines; std::vector<Hit> hits; float mx = -1, my = -1; std::function<void(float, float, float, float)> held; Box pressed; bool armed = false; double since = -10; std::atomic<int> ticket{0}; std::mutex lock; std::vector<Act> waiting; uint64_t memo = 0;
    static double now() { static const auto t = std::chrono::steady_clock::now(); return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); }
    bool over(Box b) const { return b.has(mx, my); }
    void tap(Box b, Act a) { Hit t; t.b = b; t.click = std::move(a); hits.push_back(std::move(t)); }
    void work(std::function<Act()> f) { if (direct) { f()(); return; } std::thread([this, f = std::move(f)]() mutable { CoInitializeEx(nullptr, COINIT_MULTITHREADED); Act a = f(); CoUninitialize(); later(std::move(a)); }).detach(); }
    void save(const std::wstring& name, const wchar_t* ext, std::function<void(const fs::path&)> f) {
        auto to = pickSave(name, ext); if (!to) return; std::error_code e; auto inside = iv::lower(iv::text(fs::weakly_canonical(*to, e))), root = iv::lower(iv::text(fs::weakly_canonical(lib->root, e))) + "/"; if (inside.rfind(root, 0) == 0) { notice = L"pick a place outside the game's own folder"; return; }
        notice = L"saving"; saving++; work([this, f, p = *to]() -> Act { std::wstring n; try { f(p); n = L"saved " + p.filename().wstring(); } catch (const std::exception& e) { n = wide(e.what()); } saving--; return [this, n] { notice = n; }; });
    }
    void saveRaw() { auto l = lib; size_t n = item; save(wide(l->items[n].name), nullptr, [l, n](const fs::path& p) { auto d = l->items[n].load(); std::ofstream o(p, std::ios::binary); o.write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size())); o.flush(); if (!o) throw iv::Problem("The file couldn't be written."); }); }
    void saveModel() { auto c = content; save(wide(iv::stem(lib->items[item].name)) + L".obj", L"obj", [c](const fs::path& p) { saveObj(c->model, p); }); }
    void savePicture() { auto c = content; size_t n = size_t(picture); save(wide(c->sheet[n].first) + L".png", L"png", [c, n](const fs::path& p) { auto& q = c->sheet[n].second; writePng(p, q.width, q.height, q.rgba.data()); }); }
    std::optional<fs::path> ask(IFileDialog* d) { if (d->Show(hwnd) != S_OK) return {}; ComPtr<IShellItem> i; PWSTR p = nullptr; if (FAILED(d->GetResult(&i)) || FAILED(i->GetDisplayName(SIGDN_FILESYSPATH, &p))) return {}; fs::path o(p); CoTaskMemFree(p); return o; }
    std::optional<fs::path> pickFolder() { ComPtr<IFileOpenDialog> d; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return {}; d->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM); d->SetTitle(L"Choose your GTA IV folder"); return ask(d.Get()); }
    std::optional<fs::path> pickSave(const std::wstring& name, const wchar_t* ext) { ComPtr<IFileSaveDialog> d; if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return {}; std::wstring n = name; for (auto& c : n) if (wcschr(L"\\/:*?\"<>|", c)) c = L'_'; d->SetFileName(n.c_str()); if (ext) d->SetDefaultExtension(ext); d->SetOptions(FOS_OVERWRITEPROMPT | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST); return ask(d.Get()); }
    static fs::path place() { PWSTR p = nullptr; if (FAILED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &p))) return {}; fs::path o = fs::path(p) / "WinIV"; CoTaskMemFree(p); return o; }
    std::string settings() { std::ifstream f(place() / "settings.txt"); std::string a, b; std::getline(f, a); std::getline(f, b); memo = std::strtoull(b.c_str(), nullptr, 10); return a; }
    void keep(const std::string& folder) { std::error_code e; fs::create_directories(place(), e); std::ofstream(place() / "settings.txt", std::ios::trunc) << folder << "\n" << memo << "\n"; }
};

/// Pictures of every page with made-up things, for the build machine, which has no game.
static int shots(const fs::path& to) {
    fs::create_directories(to); App a; a.direct = a.calm = true; a.gpu = std::make_unique<Gpu>(true); a.gpu->offscreen(1280, 800); auto shoot = [&](const char* n) { a.draw(); a.gpu->savePng(to / n); }; shoot("1-setup.png");
    auto l = std::make_shared<iv::Library>(); l->root = L"C:\\Games\\Grand Theft Auto IV\\GTAIV"; auto t = to / "sample.txt"; { std::ofstream o(t); for (int i = 0; i < 300; i++) o << "line " << i << ", a made-up file to try the text page\n"; }
    const std::pair<const char*, iv::Kind> made[] = {{"cube.wdr", iv::Kind::model}, {"checks.wtd", iv::Kind::texture}, {"sample.txt", iv::Kind::text}, {"walk.wad", iv::Kind::animation}, {"start.sco", iv::Kind::script}, {"music", iv::Kind::audio}, {"bank", iv::Kind::collision}};
    for (int i = 0; i < 400; i++) { auto& m = made[size_t(i) % 7]; iv::Item x; x.name = i < 7 ? m.first : std::to_string(i) + m.first; x.file = x.name; x.archive = i < 200 ? "pc/models/cdimages/sample.img" : "pc/data/maps/made up.img"; x.size = size_t(i) * 7919 + 300; x.kind = m.second; x.loose = t; l->items.push_back(x); } l->archives = {{"pc/models/cdimages/sample.img", 0, 200}, {"pc/data/maps/made up.img", 200, 200}};
    Picture checks{128, 128, iv::Data(128 * 128 * 4)}; for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++) { auto p = &checks.rgba[size_t(y * 128 + x) * 4]; bool on = (x / 16 + y / 16) % 2; p[0] = on ? 246 : 2; p[1] = on ? 80 : 164; p[2] = on ? 34 : 239; p[3] = uint8_t(255 - y); }
    a.reader = [checks](const iv::Library& b, const iv::Item& i) { auto c = std::make_shared<Content>(); if (i.kind == iv::Kind::audio) { c->what = Content::sound; c->sound.rate = 32000; for (int k = 0; k < 320000; k++) { auto v = int16_t(20000 * std::sin(k * 0.05) * std::fabs(std::sin(k * 0.00003))); c->sound.samples.push_back(v); c->sound.samples.push_back(v); } return c; }
        if (i.kind == iv::Kind::collision) { c->what = Content::bank; c->bank.emplace(); for (uint32_t k = 0; k < 40; k++) { iv::SoundBank::Entry e; e.hash = k * 0x1234567; e.rate = 24000; e.samples = 9000 * (k + 1); c->bank->entries.push_back(e); } return c; } if (i.kind != iv::Kind::model && i.kind != iv::Kind::texture) return readItem(b, i); if (i.kind == iv::Kind::texture) { c->what = Content::pictures; c->sheet = {{"checks", checks}, {"checks again", checks}}; return c; }
        c->what = Content::scene; auto q = checks; for (size_t k = 3; k < q.rgba.size(); k += 4) q.rgba[k] = 255; c->model.pictures["checks"] = q; iv::Mesh m; m.material.textures[iv::Material::diffuse] = "checks";
        for (int s = 0; s < 6; s++) { int ax = s / 2; float d = s % 2 ? 1.f : -1.f; for (int k = 0; k < 4; k++) { float v[3], n[3] = {0, 0, 0}; v[ax] = d; n[ax] = d; v[(ax + 1) % 3] = k & 1 ? 1.f : -1.f; v[(ax + 2) % 3] = k & 2 ? 1.f : -1.f; iv::Vertex p; p.at = {v[0], v[1], v[2]}; p.normal = {n[0], n[1], n[2]}; p.u = float(k & 1); p.v = float(k >> 1); m.vertices.push_back(p); } uint16_t o = uint16_t(s * 4); for (int k : {0, 1, 2, 2, 1, 3}) m.indices.push_back(uint16_t(o + k)); }
        c->model.model.meshes.push_back(m); c->model.model.low = {-1, -1, -1}; c->model.model.high = {1, 1, 1}; return c; };
    a.take(l); shoot("2-start.png"); a.go(App::Page::files); shoot("3-files.png"); a.open(0); shoot("4-model.png"); saveObj(a.content->model, to / "cube.obj"); a.open(1); shoot("5-pictures.png"); a.open(2); shoot("6-text.png"); a.open(3); shoot("7-other.png"); a.type(L'9'); shoot("8-search.png");
    a.type(27); a.open(5); shoot("a-sound.png"); a.open(6); a.chosen = 2; shoot("b-bank.png"); a.w = 960; a.h = 600; a.scale = 1.5f; a.gpu->offscreen(1440, 900); a.open(0); shoot("9-smaller window, bigger text.png");
    if (safeName("..\\..\\x/y") != ".._.._x_y" || safeName("..") != "_" || safeName("nul") != "_nul") return 5; if (a.shown.size() != 400) return 3; a.type(L'9'); bool less = a.shown.size() < 400 && !a.shown.empty(); a.type(8); return less && a.shown.size() == 400 ? 0 : 4;
}

static App* app = nullptr;
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (!app || !app->gpu) return DefWindowProcW(w, m, a, b); auto again = [&] { InvalidateRect(w, nullptr, FALSE); }; auto at = [&] { app->move(float(GET_X_LPARAM(b)) / app->scale, float(GET_Y_LPARAM(b)) / app->scale); };
    try { switch (m) {
    case WM_PAINT: { PAINTSTRUCT p; BeginPaint(w, &p); EndPaint(w, &p); if (!app->draw()) { app->gpu.reset(); app->gpu = std::make_unique<Gpu>(false); app->gpu->window(w); again(); } if (app->moving) again(); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_SIZE: if (a != SIZE_MINIMIZED) { int x = LOWORD(b), y = HIWORD(b); app->gpu->resize(x, y); app->w = float(x) / app->scale; app->h = float(y) / app->scale; again(); } return 0;
    case WM_DPICHANGED: { app->scale = float(LOWORD(a)) / 96; auto r = reinterpret_cast<RECT*>(b); SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); return 0; }
    case WM_GETMINMAXINFO: { auto i = reinterpret_cast<MINMAXINFO*>(b); i->ptMinTrackSize = {LONG(900 * app->scale), LONG(560 * app->scale)}; return 0; }
    case WM_MOUSEMOVE: { TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, w, 0}; TrackMouseEvent(&t); at(); again(); return 0; }
    case WM_MOUSELEAVE: app->move(-1, -1); again(); return 0;
    case WM_LBUTTONDOWN: at(); SetCapture(w); app->down(); again(); return 0;
    case WM_LBUTTONDBLCLK: at(); SetCapture(w); app->twice(); again(); return 0;
    case WM_LBUTTONUP: at(); ReleaseCapture(); app->up(); again(); return 0;
    case WM_CAPTURECHANGED: return 0;
    case WM_MOUSEWHEEL: app->wheel(float(GET_WHEEL_DELTA_WPARAM(a)) / WHEEL_DELTA); again(); return 0;
    case WM_KEYDOWN: app->key(a); again(); return 0;
    case WM_CHAR: if (GetKeyState(VK_CONTROL) >= 0 || GetKeyState(VK_MENU) < 0) app->type(wchar_t(a)); again(); return 0;
    case WM_APP: app->deliver(); again(); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    } } catch (const std::exception& e) { ValidateRect(w, nullptr); app = nullptr; MessageBoxW(w, wide(e.what()).c_str(), L"WinIV has to close", MB_ICONERROR); ExitProcess(1); }
    return DefWindowProcW(w, m, a, b);
}
int WINAPI wWinMain(HINSTANCE me, HINSTANCE, PWSTR, int show) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); int n = 0; auto args = CommandLineToArgvW(GetCommandLineW(), &n);
    if (n > 2 && !wcscmp(args[1], L"--shots")) { try { return shots(args[2]); } catch (const std::exception& e) { std::ofstream(fs::path(args[2]) / "problem.txt") << e.what() << "\n"; return 1; } }
    static App a; BOOL anim = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &anim, 0); a.calm = !anim;
    WNDCLASSEXW c{sizeof c}; c.style = CS_DBLCLKS; c.lpfnWndProc = proc; c.hInstance = me; c.hCursor = LoadCursorW(nullptr, IDC_ARROW); c.hIcon = LoadIconW(me, MAKEINTRESOURCEW(1)); c.lpszClassName = L"WinIV"; RegisterClassExW(&c);
    a.scale = float(GetDpiForSystem()) / 96; HWND w = CreateWindowExW(0, L"WinIV", L"WinIV", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, int(1280 * a.scale), int(840 * a.scale), nullptr, nullptr, me, nullptr); if (!w) return 1; BOOL dark = TRUE; DwmSetWindowAttribute(w, 20, &dark, sizeof dark);
    try { a.hwnd = w; a.scale = float(GetDpiForWindow(w)) / 96; a.gpu = std::make_unique<Gpu>(false); a.gpu->window(w); RECT r; GetClientRect(w, &r); a.w = float(r.right) / a.scale; a.h = float(r.bottom) / a.scale; app = &a; a.start(); } catch (const std::exception& e) { MessageBoxW(w, wide(e.what()).c_str(), L"WinIV can't start", MB_ICONERROR); return 1; }
    ShowWindow(w, show); for (MSG m; GetMessageW(&m, nullptr, 0, 0) > 0;) { TranslateMessage(&m); DispatchMessageW(&m); }
    for (int i = 0; a.saving && i < 1200; i++) Sleep(50); ExitProcess(0);
}
