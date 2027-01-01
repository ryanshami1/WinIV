// WinIV: the window and its pages. Bigger pages have a file of their own.
#pragma once
#include "gpu.h"
#include "../src/saves.h"
#include "../src/tv.h"
#include "../src/web.h"
#include "../src/site.h"
#include "../src/quest.h"
#include "../src/angles.h"
#include "../src/ears.h"
#include "../src/climate.h"
#include "../src/garage.h"
#include "../src/radio.h"
#include "../src/livery.h"
#include "../src/mods.h"
#include "film.h"
#include "../src/town.h"
#include <set>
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
inline uint32_t color(iv::Kind k) { using namespace look; const uint32_t c[] = {cyan, magenta, orange, emerald, cobalt, steel, teal, violet, grey}; return c[int(k)]; }
inline std::wstring number(size_t n) { auto s = std::to_wstring(n); for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), L","); return s; }
inline std::wstring bytes(size_t n) { wchar_t b[40]; if (n < 1000) swprintf(b, 40, L"%zu bytes", n); else if (n < 1000000) swprintf(b, 40, L"%.0f KB", double(n) / 1e3); else swprintf(b, 40, L"%.1f MB", double(n) / 1e6); return b; }

inline const wchar_t* story(const std::string& e) { return e.empty() ? L"gta iv" : e == "TLAD/" ? L"lost and damned" : L"ballad of gay tony"; }
struct Scroll { float at = 0; };
struct Hit { Box b; Act click; /* the moment the button goes down, and when it comes up */ std::function<void()> press, release; std::function<void(float, float, float, float)> drag; std::function<void(float)> wheel; Act twice; };
/// What an opened file turned into.
enum class What { plain, scene, pictures, text, sound, bank, clips, effects };
struct Content { What what = What::plain; Scene model; std::vector<std::pair<std::string, Picture>> sheet; std::vector<std::wstring> lines; std::string note, unit; iv::Sound sound; std::optional<iv::SoundBank> bank; std::vector<iv::Clip> clips; iv::Skeleton bones;
    /// Smoke, fire and sparks: all in the file, and the one that plays, with the middle of the space it fills and how big that is.
    std::vector<std::shared_ptr<const iv::Effect>> effects; std::shared_ptr<iv::Playing> playing; iv::Vec3 middle; float size = 1;
    /// Game text that can be changed: which table and line each shown line is, and how many were changed but not saved yet.
    std::optional<iv::Words> words; std::vector<std::pair<size_t, size_t>> spots; size_t changed = 0; };
/// Any picture file Windows knows, and any sound.
Picture loadPicture(const fs::path& p); iv::Sound loadSound(const fs::path& p);
/// A model from outside the game on its way in: how it would look, and the file it would become.
struct Coming { fs::path from; size_t part = 0; bool zUp = false, working = false, odd = false; std::optional<bool> fit; std::shared_ptr<Content> look; iv::NewModel made; std::string wrong; };
struct Painting { iv::Easel easel; std::wstring sticker; /* pictures a car gets of its own */ std::shared_ptr<const iv::Livery> livery; };
/// A window of its own to type in, with everything people know from Windows: marking, copying, undoing.
struct TextWindow {
    HWND window = nullptr, edit = nullptr, yes = nullptr, no = nullptr; bool done = false, kept = false;
    TextWindow(HWND owner, const std::wstring& title, const std::wstring& text, size_t line, bool brief); ~TextWindow(); TextWindow(const TextWindow&) = delete; TextWindow& operator=(const TextWindow&) = delete;
    /// Waits until it is closed. Nothing if the words should stay as they were.
    std::optional<std::wstring> run(HWND owner); std::wstring text() const;
private:
    HBRUSH back = nullptr; HFONT face = nullptr, fixed = nullptr; static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b);
};
/// Plays one sound. Windows' oldest sound calls are enough for that, and every version has them.
class Speaker {
public:
    ~Speaker() { stop(); }
    /* `again`: over and over until it is stopped */ void play(iv::Sound s, double from = 0, bool again = false) { stop(); sound = std::move(s); loop = again; begin(from); }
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
        if (waveOutOpen(&out, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) { out = nullptr; throw iv::Problem("Windows has nowhere to play sound."); } head = {}; head.lpData = reinterpret_cast<LPSTR>(sound.samples.data() + 2 * a); head.dwBufferLength = DWORD((n - a) * 4); waveOutPrepareHeader(out, &head, sizeof head); if (loop) { head.dwFlags |= WHDR_BEGINLOOP | WHDR_ENDLOOP; head.dwLoops = 0xFFFFFFFF; } waveOutWrite(out, &head, sizeof head);
    }
    HWAVEOUT out = nullptr; WAVEHDR head{}; iv::Sound sound; double start = 0; bool paused = false, loop = false;
};
/// Plays sound for as long as it is there: a town, which goes quiet when no more pictures come, or the radio.
class Stream {
public:
    using Fill = std::function<void(float*, float*, int)>; explicit Stream(std::shared_ptr<iv::Ears> e); explicit Stream(Fill f); ~Stream(); Stream(const Stream&) = delete; bool works() const { return out != nullptr; } std::atomic<bool> on{true}; static double clock_();
private:
    static constexpr size_t size = 1024, pieces = 4; void run(); Fill make; HWAVEOUT out = nullptr; HANDLE bell = nullptr; WAVEHDR heads[pieces]{}; std::vector<int16_t> data[pieces]; std::atomic<bool> stop{false}; std::thread hand;
public:
    std::atomic<double> beat;
};
inline std::wstring clock(double s) { int t = int(s); wchar_t b[24]; swprintf(b, 24, L"%d:%02d", t / 60, t % 60); return b; }
using Reader = std::function<std::shared_ptr<Content>(const iv::Library&, const iv::Item&)>;

inline void put(Content& c, const std::string& all) { std::wstringstream s(wide(all)); for (std::wstring l; std::getline(s, l);) { while (!l.empty() && l.back() == L'\r') l.pop_back(); std::replace(l.begin(), l.end(), L'\t', L' '); c.lines.push_back(l.substr(0, 600)); } c.what = What::text; }
/// Names found once for a game and shared by every file that is opened.
inline const iv::Names& namesOf(const iv::Library& lib) { static std::mutex m; static std::map<const iv::Library*, std::unique_ptr<iv::Names>> all; std::lock_guard g(m); auto& n = all[&lib]; if (!n) n = std::make_unique<iv::Names>(lib); return *n; }
inline std::wstring wordLine(const iv::Words::Table& t, const iv::Words::Line& l) { wchar_t b[40]; swprintf(b, 40, L"%-9ls%08X   ", wide(t.name).c_str(), l.key); auto s = wide(l.text); std::replace(s.begin(), s.end(), L'\n', L' '); std::replace(s.begin(), s.end(), L'\r', L' '); return b + s.substr(0, 600); }
inline std::shared_ptr<Content> readItem(const iv::Library& lib, const iv::Item& i) {
    auto c = std::make_shared<Content>();
    if (i.kind == iv::Kind::script && lib.key) { auto& n = namesOf(lib); auto s = iv::readScript(i.load(), *lib.key, [&](uint32_t h) { return n.model(h); }, [&](const std::string& w) { return n.word(w, i.episode); }); put(*c, s.text); c->unit = iv::stem(i.name); return c; }
    if (iv::extension(i.name) == "gxt") { auto w = iv::Words::open(i.load()); if (!w) throw iv::Problem("This text couldn't be read."); for (size_t t = 0; t < w->tables.size(); t++) for (size_t l = 0; l < w->tables[t].lines.size(); l++) { c->lines.push_back(wordLine(w->tables[t], w->tables[t].lines[l])); c->spots.push_back({t, l}); } c->words = std::move(w); c->what = What::text; return c; }
    if (iv::extension(i.name) == "wpfl") {
        // The game's own files share pictures, so they are read together.
        bool own = !i.entry && iv::lower(i.name).find("pc/data/effects/gta_") != std::string::npos; auto all = own ? iv::Effects(lib) : iv::Effects(i.load()); for (auto& e : all.all) if (!own || e->episode == i.episode) c->effects.push_back(e); if (c->effects.empty()) { c->note = "There are no effects in this one."; return c; } std::sort(c->effects.begin(), c->effects.end(), [](auto& a, auto& b) { return iv::lower(a->name) < iv::lower(b->name); });
        for (auto& e : c->effects) { auto n = wide(e->name); std::replace(n.begin(), n.end(), L'_', L' '); c->lines.push_back(n); } c->what = What::effects; return c; }
    if (i.kind == iv::Kind::animation) { c->clips = iv::Clip::open(i.load()); if (c->clips.empty()) { c->note = "There are no animations in this one."; return c; } auto b = iv::openPlayer(lib, i.episode); c->bones = std::move(b.bones); c->model.model = std::move(b.model); for (auto& [n, t] : c->model.model.textures) { c->model.pictures[n] = {t.width, t.height, t.pixels()}; t.data = {}; } for (auto& k : c->clips) c->lines.push_back(wide(k.name)); c->what = What::clips; return c; }
    if (i.kind == iv::Kind::audio) { auto d = i.load(); if (auto t = iv::openTrack(d, iv::stem(i.name))) { c->sound = std::move(*t); c->what = What::sound; } else if (auto b = iv::SoundBank::open(std::move(d))) { c->bank = std::move(b); c->what = What::bank; } else c->note = "This file has no sound in it that WinIV knows."; return c; }
    if (i.kind == iv::Kind::collision) { c->model.model = iv::openCollision(lib, i); if (c->model.model.meshes.empty()) { c->note = "There are no shapes in this one."; return c; } for (auto& [n, t] : c->model.model.textures) c->model.pictures[n] = {t.width, t.height, t.pixels()}; c->what = What::scene; c->unit = "surfaces"; return c; }
    if (i.kind == iv::Kind::model) { c->model.model = iv::openModel(lib, i); if (c->model.model.meshes.empty()) { c->note = "There's nothing to draw in this one."; return c; } for (auto& [n, t] : c->model.model.textures) { c->model.pictures[n] = {t.width, t.height, t.pixels()}; t.data = {}; } c->what = What::scene; }
    else if (i.kind == iv::Kind::texture) { for (auto& t : iv::openTextures(i)) c->sheet.push_back({t.name, {t.width, t.height, t.pixels()}}); c->what = What::pictures; if (c->sheet.empty()) { c->what = What::plain; c->note = "There are no pictures in this one."; } }
    else if (i.kind == iv::Kind::text && iv::extension(i.name) != "gxt") { put(*c, iv::openText(i)); c->unit = "text"; }
    else c->note = "WinIV can't show this kind yet. You can save it as a file.";
    return c;
}
/// Names inside the game's files can be anything in a mod, so only a plain file name is left of them.
inline std::string safeName(const std::string& s) {
    std::string n; for (char c : s.substr(0, 100)) n += static_cast<unsigned char>(c) < 32 || strchr("\\/:*?\"<>|", c) ? '_' : c; while (!n.empty() && (n.back() == '.' || n.back() == ' ')) n.pop_back();
    auto base = iv::lower(n.substr(0, n.find('.'))); bool taken = base == "con" || base == "prn" || base == "aux" || base == "nul" || (base.size() == 4 && (base.rfind("com", 0) == 0 || base.rfind("lpt", 0) == 0)); return n.empty() || taken ? "_" + n : n;
}
/// Writes the model as OBJ with its pictures in a folder beside it. Up is y, as most programs have it.
inline void saveObj(const Scene& s, const fs::path& to, std::optional<size_t> part = {}) {
    auto folder = fs::path(to.stem()) += "_textures"; auto all = iv::objText(s.model, iv::text(to.stem()), [&](const std::string& n) { return s.pictures.count(n) ? iv::text(folder) + "/" + safeName(n) + ".png" : std::string(); }, part); std::ofstream o(to, std::ios::binary), m(fs::path(to).replace_extension(".mtl"), std::ios::binary); if (!o || !m) throw iv::Problem("The file couldn't be written."); o << all.obj; m << all.mtl;
    o.flush(); m.flush(); if (!o || !m) throw iv::Problem("The file couldn't be written completely."); if (!s.pictures.empty()) fs::create_directories(to.parent_path() / folder); for (auto& [n, p] : s.pictures) writePng(to.parent_path() / folder / iv::path(safeName(n) + ".png"), p.width, p.height, p.rgba.data());
}

/// Places where the game usually is. Only looks.
inline std::vector<fs::path> guesses() {
    std::vector<fs::path> o; auto reg = [](HKEY root, const wchar_t* k, const wchar_t* v) { wchar_t b[1024]; DWORD n = sizeof b; return RegGetValueW(root, k, v, RRF_RT_REG_SZ, nullptr, b, &n) == ERROR_SUCCESS ? std::wstring(b) : std::wstring(); };
    for (auto k : {L"SOFTWARE\\WOW6432Node\\Rockstar Games\\Grand Theft Auto IV", L"SOFTWARE\\Rockstar Games\\Grand Theft Auto IV"}) if (auto s = reg(HKEY_LOCAL_MACHINE, k, L"InstallFolder"); !s.empty()) o.push_back(s);
    std::vector<fs::path> steam; if (auto s = reg(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath"); !s.empty()) steam.push_back(s); steam.push_back(L"C:\\Program Files (x86)\\Steam");
    for (size_t i = 0, n = steam.size(); i < n; i++) { std::ifstream f(steam[i] / "steamapps/libraryfolders.vdf"); for (std::string l; std::getline(f, l);) { auto a = l.find("\"path\""); if (a == l.npos) continue; auto b = l.find('"', a + 6), e = l.rfind('"'); if (b == l.npos || e <= b) continue; std::string p; for (size_t c = b + 1; c < e; c++) { if (l[c] == '\\' && c + 1 < e && l[c + 1] == '\\') c++; p += l[c]; } steam.push_back(iv::path(p)); } }
    for (auto& s : steam) o.push_back(s / "steamapps/common/Grand Theft Auto IV"); o.push_back(L"C:\\Program Files (x86)\\Rockstar Games\\Grand Theft Auto IV"); o.push_back(L"C:\\Program Files\\Rockstar Games\\Grand Theft Auto IV"); return o;
}

/// The game's cutscenes, and the one that plays.
struct Reel { std::shared_ptr<iv::Library> lib; std::vector<iv::SceneInfo> all; std::unique_ptr<iv::Depot> depot; };
struct Movie { std::shared_ptr<Reel> from; std::string name; std::wstring status; std::shared_ptr<iv::Play> play; bool failed = false, run = false, /* its sound is in the speaker */ heard = false, flying = false, words = true, cityComing = false; double time = 0, ticked = 0, part = 0; iv::View own; float yaw = 0, pitch = 0; iv::Mood mood; /* when it was drawn last, and the piece that is saved as a clip */ double drawn = 0, from1 = 0, to1 = 0; std::atomic<bool> stop{false}; };

/// A visit to the city. `show` is what is drawn, which is the town itself.
struct Outing { std::shared_ptr<Reel> from; std::shared_ptr<iv::Town> town; std::shared_ptr<iv::Play> show; std::wstring trouble; iv::Mood mood; double ticked = 0, drawn = 0, age = 0; std::vector<iv::Zone> spots; std::shared_ptr<iv::Ears> ears; std::unique_ptr<Stream> stream; /* the game's own tables, and whether others were ever shown */ std::map<std::string, std::string> tables; bool lived = false; };

class App {
public:
    enum class Page { start, files, scenes, missions, city, garage, radio, saves, phone, tv, web, mods };
    HWND hwnd = nullptr; std::unique_ptr<Gpu> gpu; float w = 1280, h = 800, scale = 1; bool direct = false, calm = false, /* no sound and nothing written down, for the tour */ silent = false;
    std::shared_ptr<iv::Library> lib; Page page = Page::start; int kind = -1; std::string archive; std::wstring search; std::vector<size_t> shown; size_t item = SIZE_MAX; std::shared_ptr<Content> content; Camera camera; int picture = 0, chosen = -1; Speaker speaker;
    std::wstring notice; bool busy = false, opening = false; std::string trouble; Reader reader = readItem;
    /// The file that is open. It can also be one that isn't in the game, such as what a mod replaced.
    iv::Item subject;
    /// Where typed letters go, or nothing for the search.
    std::wstring* typing = nullptr;

    // Changing the game (mods.cpp) ---------------------------------------------
    std::shared_ptr<iv::Workshop> shop; std::string agreed; std::shared_ptr<iv::ModPlan> plan; std::string mod; bool packing = false; std::set<std::string> packed; std::wstring packName, packAuthor; struct Compare { iv::Edit edit; size_t part = 0; bool after = true; fs::path temp; }; std::optional<Compare> compare;
    bool mayChange(); void readMod(std::vector<fs::path> from); void change(const std::wstring& doing, std::function<std::wstring(iv::Workshop&)> f); void write(const std::string& title, std::vector<iv::Write> w); void modsPage(float x0); void planView(Box b); void packView(Box b); void compareView(Box b); void showPart();
    void replaceFile(); void removeFile(); void addFiles(); static iv::Write writeOf(const iv::Item& i, std::optional<iv::Data> d); bool sure(const std::wstring& title, const std::wstring& text, const wchar_t* yes);
    // (edit.cpp) `leave` asks when there are changed lines that aren't saved.
    bool leave(); bool quiet(); void changePicture(); void changeLine(size_t n); void changeText(size_t line); void saveLines();
    void changeSound(); void addPictures(); void dropPicture(); void bringModel(); void tryModel(); void modelView(Box area, float bx, float by); void startPaint(); void beginPaint(std::shared_ptr<const iv::Livery> v); bool dressing = false; void paintView(Box v); void savePaint(); void startEffect(size_t n); void effectsView(Box a, std::wstring& d); void clipsView(Box a, float bx, float by, std::wstring& d); void startClip(size_t n); void bringMotion(bool more); float frame = 0; bool run = true; double ticked = 0; iv::Follow follow; void pickSticker(); bool stroke = false; std::shared_ptr<Coming> coming; std::shared_ptr<Painting> paint; int part = -1;
    /// Which of the models in the open file is meant, or nothing when that isn't clear.
    std::optional<size_t> chosenPart() { auto& p = content->model.model.parts; if (part >= 0 && size_t(part) < p.size()) return size_t(part); if (std::count_if(p.begin(), p.end(), [](auto& x) { return x.own; }) == 1) for (size_t i = 0; i < p.size(); i++) if (p[i].own) return i; return {}; }
    void slider(Box b, float value, std::function<void(float)> set) { value = std::clamp(value, 0.f, 1.f); gpu->fill({b.x, b.y + b.h / 2 - 2, b.w, 4}, 0xFFFFFF, 0.2f); gpu->fill({b.x, b.y + b.h / 2 - 2, b.w * value, 4}, 0x3D7BFF); gpu->fill({b.x + b.w * value - 4, b.y + b.h / 2 - 9, 8, 18}, 0xFFFFFF); Hit m; m.b = {b.x - 6, b.y, b.w + 12, b.h}; auto go = [b, set](float x) { set(std::clamp((x - b.x) / b.w, 0.f, 1.f)); }; m.press = [this, go] { go(mx); }; m.drag = [go](float, float, float x, float) { go(x); }; hits.push_back(m); }
    // Saved games (saves.cpp) ----------------------------------------------------
    struct Editing { iv::SaveShelf::Slot slot; std::shared_ptr<iv::SaveEditor> editor; std::vector<std::pair<iv::SaveEditor::Mission, std::vector<int>>> goals; std::map<int, std::string> names; std::wstring cash, sought, trouble; iv::SaveEditor::Change want; Scroll scroll; };
    struct Desk { std::shared_ptr<iv::Library> of; bool reading = false, read = false, busy = false, automatic = false; iv::Save::Names names; std::vector<iv::SaveShelf::Slot> games; std::vector<iv::SaveShelf::Copy> copies; std::wstring said, name; /* the copy that gets another name */ fs::path naming; float scroll = 0; std::shared_ptr<Editing> edit; /* where the saves and the copies are, if not in the usual places */ std::vector<fs::path> slots; fs::path home; } desk;
    static std::vector<fs::path> saveFolders(); std::shared_ptr<iv::SaveShelf> saveShelf() const; void recycle(const fs::path& p) const; void readSaves(); void workSaves(const std::wstring& doing, std::function<std::wstring(const iv::SaveShelf&)> f); void keepName(); void editSave(const iv::SaveShelf::Slot& s); iv::SaveEditor::Change wanted() const; void savesPage(float x0); void savePage(float x0); void keepSaves();
    // The phone (phone.cpp)
    struct Pocket { std::shared_ptr<iv::Library> of; bool reading = false, chosen = false, runs = false; std::shared_ptr<const iv::PhoneBook> book; std::shared_ptr<iv::Handy> handy; fs::path slot; std::wstring said; Speaker keys, ring; int turn = 0; std::tuple<int, int, int, int, int> drawn; Picture shown; std::optional<iv::Handy::Press> down; float wheel = 0; } pocket; void readPhone(); void takePhone(const fs::path& slot); void hearPhone(const iv::Handy::Noise& n); void phonePress(const iv::Handy::Press& k); void phoneKey(WPARAM k); void phonePage(float x0);
    // Television (tv.cpp)
    struct Telly { std::shared_ptr<iv::Library> of, roomOf; std::vector<int> have; bool stage = false; std::shared_ptr<iv::Television> set, room; std::unique_ptr<Stream> stream; std::shared_ptr<const iv::Photo> image, roomShown; Picture shown; double ticked = 0; Scroll scroll; float rows = 0; } telly; /* scenes that play one after another */ std::deque<std::string> bill;
    struct Net { std::shared_ptr<iv::Library> of; bool reading = false, playing = false, tuned = false; int episode = 0, place = 0; std::vector<int> have; std::array<std::shared_ptr<iv::WebWorld>, 3> worlds; std::shared_ptr<iv::Cafe> cafe; std::shared_ptr<const iv::NamedSounds> sounds; /* where to go once it can */ std::optional<std::pair<int, std::string>> wanted; std::wstring wrong; Speaker clicks, ring; iv::Photo clean; Picture shown; std::tuple<int, int, bool, bool> spot{-2, 0, false, false}; } net; void openCafe(int episode, const std::string& address); void closeCafe(); void cafeMusic(); void webKey(WPARAM k); void webPage(float x0);
    // Missions (quest.cpp) ----------------------------------------------------------
    float startAt = 0; /* how far the start page is scrolled */ struct Quests { std::shared_ptr<iv::Library> of, looked; bool reading = false, has = false; std::vector<iv::Mission> all; std::wstring wrong, sought; std::string episode, chosen; Scroll scroll, rows; /* where the city opens */ std::optional<iv::Vec3> look; /* the one being made, one that waits for its city, and the city's own things meanwhile */ std::optional<iv::Quest> open, next; std::vector<iv::Added> outside; std::vector<iv::Quest> saved; fs::path listed; /* what the next click places: "start", or a goal */ std::string aim, step, textOf; std::wstring title, money, words; } quests;
    void beginGame(const std::wstring& what, const std::string& episode, std::function<std::vector<iv::Write>()> make); bool byItself() const; bool begun(); void endBeginning(); void startGame(); void playScene(const std::string& id); void readMissions(); void missionsPage(float x0); void openQuest(std::optional<iv::Quest> q); iv::Quest questNow() const; void closeQuest(); void changeQuest(const std::function<void(iv::Quest&)>& go); void aimAt(iv::Vec3 p); void addGoal(int g); void playQuest(); void roamHere(); void bringQuest(); void questPanel(float x0, float y); void questMarks(Box v);
    // Websites of one's own (site.cpp) --------------------------------------------
    struct Maker { bool on = false, stale = false, sure = false; std::shared_ptr<iv::Library> of; /* where they are kept, if not in the usual place */ fs::path dir; std::shared_ptr<iv::SiteShelf> shelf; std::shared_ptr<iv::SitePattern> like; std::shared_ptr<iv::WebWorld> world; std::vector<iv::MySite> sites; std::optional<iv::MySite> site; iv::MySite kept; size_t page = 0; int block = -1, shade = 0, turn = 0; std::wstring address, author, title, words, link, trouble; Scroll scroll; float rows = 0; double top = 0, since = 0; iv::WebSheet sheet; Picture shown; std::tuple<int, int, int, double> drawn{-1, 0, 0, 0}; } maker;
    void readSites(); void putSites(); void openSite(const iv::MySite& s); void mirror(); void keepSite(); void closeSite(); void placeSite(); void sendSite(); void sitesPage(float x0); void sitePage(float x0); void drawSite(); void addBlock(int kind); void sitePicture();
    fs::path filmOf(int channel) const; void watchTV(int channel, double at = 0); void pauseTV(bool on); void stopTV(); void tvKey(WPARAM k); void playBill(std::vector<std::string> scenes); void stepBill(); void tvPage(float x0); void stagePage(float x0); void roomTV(double dt);
    // The cutscenes (film.cpp) ---------------------------------------------------
    std::shared_ptr<Reel> reel, /* the one `found` counts in */ foundIn; bool reelBusy = false, full = false; int tale = -1; std::wstring sought, foundFor; std::vector<size_t> found; Scroll reelScroll; size_t scene = 0, scenes = 0; std::shared_ptr<Movie> movie; std::unique_ptr<Film> film; fs::path filmTo; Box lastView; float seenX = 0, seenY = 0; double stirred = 0;
    void readReel(); void siftReel(); void closeMovie(); void openScene(size_t n); void begin(std::shared_ptr<Movie> m, std::shared_ptr<iv::Play> p); void seekMovie(double t); void runMovie(bool on); void fly(bool on); Take takeAt(double t, bool still = false); float hour = 12; int weather = 0; double filmFrom = 0, filmEnd = 0; void photo(); void photo(const Take& k, const std::wstring& name); static void fillTake(Take& k, const iv::Play& p, iv::Mood& mood, double t, float at, int sky); void startFilm(const fs::path& to); void stepFilm(); void scenesPage(float x0); void setFull(bool on); void sceneKey(WPARAM k);
    /// Who plays whom: the column on the left shows the people of the scene instead of the scenes, and then everyone who can play the chosen one.
    struct Casting { bool on = false, reading = false, read = false, busy = false; std::string part, foundFor = "-"; std::vector<std::string> people; std::wstring sought; Scroll scroll; std::shared_ptr<std::vector<iv::Player>> all; std::shared_ptr<iv::Library> from; std::vector<size_t> found; std::map<std::string, iv::Parts> kept; } casting;
    std::string sceneId() const; std::wstring called(const std::string& model, const std::string& episode) const; void readParts(); void openCasting(bool on); void giveParts(iv::Parts p); void castPanel(Box b);
    // The city (city.cpp) --------------------------------------------------------
    std::shared_ptr<Outing> outing; float dayTime = 17.4f; int sky = 1; bool flows = false, busyStreets = true; std::string townOf;
    // Putting things in the city, and scenes made with them (making.cpp) ----------
    struct Making { int tab = 4; Scroll scroll, rows; std::wstring sought, title, words; /* what is put where the player clicks */ std::optional<iv::Choice> brush; std::shared_ptr<std::vector<iv::Choice>> all; std::shared_ptr<std::vector<std::string>> moves; bool bringing = false, reading = false, readingMoves = false, carrying = false, dragged = false; std::vector<size_t> found; std::string foundFor = "-", titleOf, wordsOf, pathFor; std::vector<iv::Vec3> path; std::vector<iv::Story> scenes; /* a scene that waits for its city */ std::optional<iv::Story> next; int kept = 0, framed = -1, /* which list of sounds */ sounds = 0; bool sameVoice = true; std::vector<iv::Noise> mine; std::string wanted; double since = 0, waited = 0; float fromX = 0, fromY = 0; /* where things are kept, if not in the usual place */ fs::path folder; } making;
    struct Knob { std::wstring text; Act act; uint32_t color = look::grey; }; float knobs(const std::vector<Knob>& l, Box b, bool draw); fs::path makingPlace() const; void readScenes(); void keepCity(); void loadCity(); void startStory(std::optional<iv::Story> s); void endStory(); void trashStory(size_t n); void readChoices(); void cityPanel(float x0, float top); void cityMouse(Box v); void cityMarks(Box v); void cityBar(Box v); float barTall = 0; void storyBar(Box b); void stepStory(); void saveMovement();
    // Changing how it is (change.cpp)
    iv::Climate life; bool lifeRead = false; int lifeTab = 0; double lifeKept = 0; std::wstring lifeHint; std::string asBefore(const std::string& name, const std::string& title); void readLife(); void showLife(); void setLife(const std::function<void(iv::Climate&)>& f); void keepLife(bool atOnce); void installLife(); void lifePanel(float x0, float y); int planKept = 0; fs::path planFile() const; void loadPlan(); void keepPlan(); void installPlan(); void ownObject(); void makeObject(const fs::path& from); void mapPanel(float x0, float y); bool brickKey(WPARAM k); void brickBar(Box v);
    // Cars, weapons and clothes (garage.cpp)
    struct Shed { int tab = 0; std::shared_ptr<iv::Garage> all; bool reading = false, read = false, changedOnly = false; std::wstring sought; Scroll scroll, rows; std::string pick[2], shown, who, piecesOf; iv::Tunes tunes[2]; std::map<std::string, iv::Outfit> worn; std::map<int, std::vector<iv::Clothes::Piece>> pieces; double kept = 0, age = 0, ticked = 0; std::shared_ptr<const iv::Thing> thing; std::shared_ptr<const iv::Clip> idle; } shed; void readSheds(); void readGarage(); void keepGarage(bool atOnce); void installGarage(int n); void showModel(const std::string& key, std::function<std::shared_ptr<const iv::Thing>(iv::Depot&)> get, bool person); void modelView(Box v, float close); void garagePage(float x0); void clothesPage(float x0, float y);
    // The radio (radio.cpp)
    static constexpr float barHeight = 52; struct Air { std::shared_ptr<iv::Library> of; bool reading = false, read = false, open = false, mute = false, changed = false; std::vector<iv::Station> stations; std::map<std::string, Picture> logos; std::map<std::string, std::string> versions; std::optional<iv::Station> on; std::shared_ptr<iv::Radio> player; std::unique_ptr<Stream> stream; float volume = 0.8f, scroll = 0; } air; void readRadio(); void keepRadio(); void tuneRadio(const iv::Station& s); void stopRadio(); void radioPage(float x0); void playingPage(float x0); void radioBar();
    // What can be heard there (hear.cpp)
    std::shared_ptr<iv::Library> shelfOf; std::shared_ptr<iv::Shelf> shelf; std::shared_ptr<iv::Ears> filmEars; bool shelving = false, hearing = true; void readShelf(); void hearCity(double dt); void bringSound(std::vector<fs::path> from); static bool soundFile(const fs::path& p); void listen(const iv::Noise& n); void useSound(const iv::Noise& n); const std::vector<iv::Noise>& noises(); void soundPanel(float x0, float y); void saying(Box view, const std::string& s, float lift);
    void leaveCity(); void enterCity(const std::string& episode); void cityPage(float x0); void cityKey(WPARAM k); Take cityTake(bool still);
    std::wstring within, soughtFor; std::vector<size_t> seen; const Content* soughtIn = nullptr;
    void seek() { if (soughtIn == content.get() && soughtFor == within) return; soughtIn = content.get(); soughtFor = within; seen.clear(); lines.at = 0; auto q = iv::lower(narrow(within)); for (size_t i = 0; i < content->lines.size(); i++) if (q.empty() || iv::lower(narrow(content->lines[i])).find(q) != std::string::npos) seen.push_back(i); }

    void start() { if (auto f = settings(); !f.empty()) return load(iv::path(f)); for (auto& g : guesses()) if (auto p = iv::Library::locate(g)) return load(*p); }
    void load(const fs::path& p) {
        if (busy) return; busy = true; trouble.clear(); uint64_t memo = this->memo;
        work([this, p, memo]() mutable -> Act { std::shared_ptr<iv::Library> l; std::string bad; try { l = std::make_shared<iv::Library>(p, memo); } catch (const std::exception& e) { bad = e.what(); }
            return [this, l, bad, p, memo] { busy = false; if (!l) { trouble = bad; return; } this->memo = memo; if (!silent) keep(iv::text(l->root)); take(l); if (!l->problems.empty() && notice.empty()) notice = number(l->problems.size()) + L" archives couldn't be read"; }; });
    }
    void take(std::shared_ptr<iv::Library> l) { leaveCity(); bill.clear(); closeMovie(); stopTV(); closeCafe(); net.of.reset(); net.cafe.reset(); net.worlds = {}; net.sounds.reset(); net.wanted.reset(); telly.of.reset(); telly.roomOf.reset(); telly.room.reset(); reel.reset(); foundIn.reset(); shelf.reset(); making.mine.clear(); making.all.reset(); making.moves.reset(); making.brush.reset(); making.foundFor = "-"; shed.all.reset(); shed.shown.clear(); shed.thing.reset(); shed.idle.reset(); shed.pieces.clear(); stopRadio(); air.of.reset(); air.stations.clear(); air.logos.clear(); if (gpu) gpu->forgetImages(); pocket.handy.reset(); pocket.book.reset(); pocket.of.reset(); pocket.chosen = false; lib = l; scenes = size_t(std::count_if(l->items.begin(), l->items.end(), [](auto& i) { return i.name.size() > 4 && iv::lower(i.name.substr(i.name.size() - 4)) == ".cut"; })); compare.reset(); plan.reset(); shop.reset(); coming.reset(); paint.reset(); typing = nullptr; quests.of.reset(); quests.all.clear(); quests.looked.reset(); maker.site.reset(); maker.of.reset(); maker.like.reset(); maker.world.reset(); for (auto& c : count) c = 0; for (auto& i : l->items) count[int(i.kind)]++; item = SIZE_MAX; content.reset(); kind = -1; archive.clear(); search.clear(); go(Page::start); sift(); }
    friend int tour(const fs::path&, const fs::path&); void go(Page p) { if (p != page && !leave()) return; if (p != page) notice.clear(); if (p != page) since = now(); if (page == Page::scenes && p != page) { bill.clear(); setFull(false); closeMovie(); } if (page == Page::tv && p != page) { setFull(false); stopTV(); } if (page == Page::web && p != page) { if (maker.site) closeSite(); maker.on = false; closeCafe(); } if (p == Page::web && p != page) net.tuned = false; if (page == Page::city && p != page) { setFull(false); leaveCity(); } if (page == Page::garage && p != page) { keepGarage(true); shed.shown.clear(); shed.thing.reset(); if (reel) reel->depot->forget(); if (gpu) gpu->forgetStage(); } if (p != page || p == Page::phone) { pocket.keys.forget(); pocket.ring.forget(); pocket.down.reset(); if (gpu) gpu->forgetPicture(); pocket.shown = {}; } page = p; typing = nullptr; if (p != Page::files) speaker.stop(); if (p == Page::mods || compare) { compare.reset(); item = SIZE_MAX; content.reset(); coming.reset(); paint.reset(); } }
    void sift() {
        shown.clear(); files.at = 0; if (!lib) return; auto q = iv::lower(narrow(search));
        for (size_t i = 0; i < lib->items.size(); i++) { auto& x = lib->items[i]; if (kind >= 0 && int(x.kind) != kind) continue; if (!archive.empty() && x.archive != archive) continue; if (!q.empty() && iv::lower(x.name).find(q) == std::string::npos) continue; shown.push_back(i); }
    }
    void open(size_t n) { if (!leave()) return; item = n; show(lib->items[n]); }
    void show(iv::Item i) {
        subject = i; content.reset(); within.clear(); soughtIn = nullptr; if (typing == &within) typing = nullptr; trouble.clear(); speaker.forget(); chosen = -1; camera = {}; picture = 0; part = -1; coming.reset(); paint.reset(); lines.at = names.at = 0; opening = true; gpu->forgetPicture(); gpu->forgetScene(); int t = ++ticket; auto l = lib;
        work([this, i, t, l]() -> Act { std::shared_ptr<Content> c; try { c = reader(*l, i); } catch (const std::exception& e) { c = std::make_shared<Content>(); c->note = e.what(); } return [this, c, t] { if (t != ticket) return; opening = false; content = c; }; });
    }

    // Drawing -----------------------------------------------------------------
    /// False when everything on the graphics card has to be made anew.
    bool draw() {
        hits.clear(); moving = false; gpu->begin(scale); float t = calm ? 1 : std::min(1.0f, float(now() - since) / 0.45f), ease = 1 - std::pow(1 - t, 4.0f); gpu->fade = 1;
        // The radio keeps the bottom of every page, except where it fills the page or a picture fills the screen.
        bool bar = lib && air.on && !full && !(page == Page::radio && air.open); if (bar) h -= barHeight;
        if (!lib) setup(); else { header(); gpu->fade = ease; float dx = (1 - ease) * 70; if (page == Page::start) startPage(28 + dx); else if (page == Page::mods) modsPage(28 + dx); else if (page == Page::scenes) scenesPage(28 + dx); else if (page == Page::missions) missionsPage(28 + dx); else if (page == Page::city) cityPage(28 + dx); else if (page == Page::garage) garagePage(28 + dx); else if (page == Page::radio) radioPage(28 + dx); else if (page == Page::saves) savesPage(28 + dx); else if (page == Page::phone) phonePage(28 + dx); else if (page == Page::tv) tvPage(28 + dx); else if (page == Page::web) webPage(28 + dx); else filesPage(28 + dx); gpu->fade = 1; } if (bar) { radioBar(); h += barHeight; }
        if (!notice.empty()) { float x = gpu->width(notice, 13) + 28; Box b{w - x - 28, 32, x, 32}; gpu->fill(b, look::cobalt); gpu->text(notice, b, 13, 0xFFFFFF, 1, 400, 1); tap(b, [this] { notice.clear(); }); }
        moving = moving || t < 1 || busy || opening || speaker.playing(); return gpu->end();
    }
    void setup() {
        float x = std::max(40.0f, w * 0.12f), y = h * 0.2f; gpu->logo({x, y, 92, 92}, true); gpu->text(L"WinIV", {x + 116, y - 6, 400, 100}, 64, 0xFFFFFF, 1, 200);
        if (busy) { gpu->text(L"reading your game", {x, y + 130, 700, 40}, 26, 0xFFFFFF, 1, 300); dots(x, y + 184, 420); return; }
        gpu->text(L"where is your GTA IV?", {x, y + 130, 700, 40}, 26, 0xFFFFFF, 1, 300); gpu->text(L"Choose the folder with GTAIV.exe in it. WinIV only reads the files, until you install a mod or change something yourself.", {x, y + 174, std::min(620.0f, w - 2 * x), 50}, 15, 0xFFFFFF, look::dim, 400, 0, true);
        button(L"choose the folder", x, y + 236, [this] { if (auto p = pickFolder()) load(*p); }); if (!trouble.empty()) gpu->text(wide(trouble), {x, y + 288, std::min(620.0f, w - 2 * x), 80}, 15, 0xFF8A5C, 1, 400, 0, true);
    }
    /// The names of the pages, a little smaller where the window is narrow.
    void header() {
        static const std::pair<Page, const wchar_t*> pages[] = {{Page::start, L"start"}, {Page::files, L"files"}, {Page::scenes, L"cutscenes"}, {Page::missions, L"missions"}, {Page::city, L"city"}, {Page::garage, L"garage"}, {Page::radio, L"radio"}, {Page::saves, L"saves"}, {Page::phone, L"phone"}, {Page::tv, L"tv"}, {Page::web, L"tw@"}, {Page::mods, L"mods"}}; gpu->logo({28, 26, 40, 40}, true); float x = 90, size = 40, gap = 36, need = -gap; for (auto& [p, n] : pages) need += gpu->width(n, size, 200) + gap; float room = w - x - 28, k = std::clamp(room / std::max(1.f, need), 0.5f, 1.f); size = std::floor(size * k); gap *= k;
        for (auto& [p, n] : pages) { float a = gpu->width(n, size, 200); Box b{x, 14, a + 4, 60}; gpu->text(n, b, size, 0xFFFFFF, page == p ? 1 : over(b) ? 0.7f : 0.4f, 200); tap(b, [this, q = p] { go(q); }); x += a + gap; }
    }
    void startPage(float x0) {
        if (!direct) readMissions(); struct Tile { std::wstring name, value; wchar_t sign; uint32_t c; bool big; Act go; }; std::vector<Tile> all; auto add = [&](const std::wstring& name, const std::wstring& value, wchar_t sign, uint32_t c, bool big, Act go) { all.push_back({name, value, sign, c, big, std::move(go)}); }; auto to = [this](Page p) -> Act { return [this, p] { go(p); }; }; auto shedAt = [this](int tab) -> Act { return [this, tab] { shed.tab = tab; go(Page::garage); }; };
        add(L"cutscenes", scenes ? number(scenes) : L"cutscenes", 0xE768, look::cobalt, true, to(Page::scenes)); add(L"walk around and build", L"city", 0xE707, look::violet, true, to(Page::city)); add(L"missions", quests.of == lib && !quests.all.empty() ? number(quests.all.size()) : L"story", 0xE7C1, look::steel, true, to(Page::missions));
        add(L"tune cars", L"cars", 0xE804, look::magenta, false, shedAt(0)); add(L"change weapons", L"weapons", 0xE81D, look::steel, false, shedAt(1)); add(L"dress niko", L"clothes", 0xE77B, look::cyan, false, shedAt(2)); add(L"listen while you look around", L"radio", 0xEC05, look::orange, true, to(Page::radio)); add(L"go online", L"tw@", 0xE774, look::emerald, false, to(Page::web));
        add(L"copy your saves and go back to them", L"saves", 0xE81C, look::cobalt, true, to(Page::saves)); add(L"traffic, people, light", L"city life", 0xE9E9, look::teal, false, [this] { making.tab = 8; go(Page::city); }); add(L"niko's phone", L"phone", 0xE8EA, look::teal, false, to(Page::phone)); add(L"watch television", L"tv", 0xE7F4, look::orange, false, [this] { telly.stage = false; go(Page::tv); }); add(L"comedy club and cabaret", L"live on stage", 0xE720, look::magenta, true, [this] { telly.stage = true; go(Page::tv); }); add(L"add and switch", L"mods", 0xEA86, look::violet, false, to(Page::mods));
        add(L"files", number(lib->items.size()), 0xE8B7, look::teal, true, [this] { kind = -1; archive.clear(); search.clear(); sift(); go(Page::files); });
        /* a box, a picture, someone walking, a note, a film, code, a shield, a sheet, three dots */ static const wchar_t signs[iv::kinds] = {0xE7B8, 0xE8B9, 0xE805, 0xE8D6, 0xE714, 0xE943, 0xEA18, 0xE8A5, 0xE712};
        for (int k = 0; k < iv::kinds; k++) if (count[k]) add(wide(iv::title(iv::Kind(k))), number(count[k]), signs[k], color(iv::Kind(k)), false, [this, k] { kind = k; archive.clear(); search.clear(); sift(); go(Page::files); });
        // Each row takes the next box that still fits, so none has a hole at its end.
        const float side = 150, gap = 8, top = 92; size_t across = std::max<size_t>(2, size_t((w - x0 - 28 + gap) / (side + gap))); std::vector<Box> at(all.size()); std::vector<bool> placed(all.size()); size_t left = all.size(); int rows = 0; for (; left; rows++) { size_t used = 0; for (size_t i = 0; i < all.size() && used < across; i++) { size_t n = all[i].big ? 2 : 1; if (placed[i] || used + n > across) continue; at[i] = {x0 + float(used) * (side + gap), float(rows) * (side + gap), float(n) * (side + gap) - gap, side}; placed[i] = true; used += n; left--; } }
        float tall = 40 + float(rows) * (side + gap), need = tall + 26 + 66 + 32 + (busy || !trouble.empty() ? 90.f : 24.f); Box view{0, top, w, h - top}; startAt = std::clamp(startAt, 0.f, std::max(0.f, need - view.h)); auto wheel = [this](float n) { startAt -= n * 80; }; Hit m; m.b = view; m.wheel = wheel; hits.push_back(m); gpu->clip(view); float y = top + 6 - startAt; gpu->text(L"your game", {x0, y, 500, 30}, 20, 0xFFFFFF, 1, 300); y += 34;
        for (size_t i = 0; i < all.size(); i++) { auto& t = all[i]; Box b = at[i]; b.y += y; if (b.y + b.h <= top || b.y >= h) continue; Box seen{b.x, std::max(b.y, top), b.w, b.y + b.h - std::max(b.y, top)}; gpu->fill(b, t.c); if (over(seen)) gpu->frame(b, 0xFFFFFF, 0.7f, 2); gpu->icon(t.sign, {b.x + 14, b.y + 14, 40, 40}, 30); gpu->text(t.value, {b.x + 14, b.y + 66, b.w - 18, 44}, t.big ? 38.0f : 27.0f, 0xFFFFFF, 1, 300); gpu->text(t.name, {b.x + 14, b.y + 112, b.w - 18, 24}, 14); Hit q; q.b = seen; q.click = std::move(t.go); q.wheel = wheel; hits.push_back(std::move(q)); }
        y += float(rows) * (side + gap) + 20; gpu->text(L"game folder", {x0, y, 500, 28}, 20, 0xFFFFFF, 1, 300); gpu->text(wide(iv::text(lib->root)), {x0, y + 32, w - x0 - 28, 24}, 14, 0xFFFFFF, look::dim); button(L"choose another", x0, y + 66, [this] { if (auto p = pickFolder()) load(*p); });
        if (busy) dots(x0, y + 116, 300); if (!trouble.empty()) gpu->text(wide(trouble), {x0, y + 108, 600, 60}, 14, 0xFF8A5C, 1, 400, 0, true); gpu->unclip();
    }
    void filesPage(float x0) {
        float x = x0, y = 88; for (int k = -1; k < iv::kinds; k++) { if (k >= 0 && !count[k]) continue; std::wstring n = k < 0 ? L"all" : wide(iv::title(iv::Kind(k))); float a = gpu->width(n, 15); Box b{x, y, a + 2, 28}; gpu->text(n, b, 15, 0xFFFFFF, kind == k ? 1 : over(b) ? 0.75f : 0.45f); tap(b, [this, k] { kind = k; sift(); }); x += a + 16; }
        float top = 126, tall = h - top - 20; bool into = !archive.empty() && archive != iv::Library::loose; Box a{x0, top, 210, tall - (into ? 42 : 0)}, f{x0 + 226, top + 42, 330, tall - 42}, v{x0 + 576, top, w - x0 - 576 - 28, tall};
        list(a, archives, lib->archives.size() + 1, 28, [&](size_t n, Box r, bool o) { std::string id = n ? lib->archives[n - 1].id : ""; bool on = archive == id; if (on) gpu->fill(r, look::cobalt); else if (o) gpu->fill(r, 0xFFFFFF, 0.09f); gpu->text(n ? wide(iv::text(iv::path(id).filename())) : L"everywhere", {r.x + 8, r.y, r.w - 16, r.h}, 13, 0xFFFFFF, on || o ? 1 : 0.75f); }, [this](size_t n) { archive = n ? lib->archives[n - 1].id : ""; sift(); });
        if (into) button(L"add files here", x0, top + tall - 32, [this] { addFiles(); }, look::grey);
        Box s{f.x, top, f.w, 32}; gpu->fill(s, 0xFFFFFF, 0.92f); gpu->text(search.empty() ? L"search " + number(shown.size()) + L" files" : search, {s.x + 10, s.y, s.w - 44, 32}, 14, 0, search.empty() ? 0.5f : 1); if (!search.empty()) { float c = std::min(gpu->width(search, 14), s.w - 46); gpu->fill({s.x + 11 + c, s.y + 7, 1, 18}, 0); Box q{s.x + s.w - 32, s.y, 32, 32}; gpu->text(L"\u2715", q, 13, 0, 0.6f, 400, 1); tap(q, [this] { search.clear(); sift(); }); }
        if (shown.empty()) gpu->text(L"nothing here has that name", {f.x, f.y + 8, f.w, 28}, 14, 0xFFFFFF, look::dim);
        list(f, files, shown.size(), 44, [&](size_t n, Box r, bool o) { auto& i = lib->items[shown[n]]; bool on = shown[n] == item; if (on) gpu->fill(r, look::cobalt); else if (o) gpu->fill(r, 0xFFFFFF, 0.09f); gpu->fill({r.x, r.y + 6, 4, r.h - 12}, on ? 0xFFFFFF : color(i.kind)); gpu->text(wide(i.name), {r.x + 14, r.y + 3, r.w - 24, 22}, 14); gpu->text(bytes(i.size) + L"   " + wide(i.archive), {r.x + 14, r.y + 22, r.w - 24, 18}, 11, 0xFFFFFF, look::dim); }, [this](size_t n) { open(shown[n]); });
        if (v.w > 120) viewer(v);
    }
    void viewer(Box v) {
        if (item == SIZE_MAX && !compare) { gpu->fill(v, look::panel); gpu->text(L"pick a file to look at it", v, 20, 0xFFFFFF, 0.4f, 300, 1); return; }
        auto& i = subject; if (paint && content) return paintView(v); gpu->text(coming ? coming->from.filename().wstring() + L" in place of " + wide(i.name) : wide(i.name), {v.x, v.y - 8, v.w, 40}, 26, 0xFFFFFF, 1, 300); if (coming) return modelView({v.x, v.y + 60, v.w, v.h - 60 - 84}, v.x, v.y + v.h - 32); std::wstring d = bytes(i.size); Box area{v.x, v.y + 60, v.w, v.h - 60 - 44}; float bx = v.x, by = v.y + v.h - 32;
        bx = button(L"save the file", bx, by, [this] { saveRaw(); }) + 8; if (!compare) { bx = button(L"replace", bx, by, [this] { replaceFile(); }, look::grey) + 8; bx = button(L"remove", bx, by, [this] { removeFile(); }, look::grey) + 8; } if (opening || !content) { gpu->fill(area, look::panel); dots(area.x + 20, area.y + area.h / 2, std::max(60.0f, area.w - 40)); gpu->text(d, {v.x, v.y + 32, v.w, 20}, 13, 0xFFFFFF, look::dim); return; }
        auto& c = *content;
        switch (c.what) {
        case What::scene: { d += L"   " + number(c.model.model.triangles()) + L" triangles   " + number(c.model.pictures.size()) + (!c.unit.empty() ? L" " + wide(c.unit) : c.model.pictures.size() == 1 ? L" texture" : L" textures"); { auto& l = c.model.model.parts; bool many = l.size() > 1 && area.w > 300; if (part >= int(l.size())) part = -1; c.model.first = part < 0 ? 0 : l[size_t(part)].first; c.model.count = part < 0 ? SIZE_MAX : l[size_t(part)].count; if (many) { Box side{area.x + area.w - 170, area.y, 170, area.h}; area.w -= 176; gpu->fill(side, look::panel); list(side, names, l.size() + 1, 30, [&](size_t n, Box r, bool o) { bool on = int(n) - 1 == part; if (on) gpu->fill(r, look::cobalt); else if (o) gpu->fill(r, 0xFFFFFF, 0.09f); auto s = n ? wide(l[n - 1].name) : L"everything"; std::replace(s.begin(), s.end(), L'_', L' '); gpu->text(s, {r.x + 8, r.y, r.w - 16, r.h}, 12); }, [this](size_t n) { part = int(n) - 1; }); } }
            gpu->scene(c.model, area, camera); bool own = !compare && i.kind == iv::Kind::model; bx = button(own ? L"save as 3D" : L"save as a 3D model", bx, by, [this] { saveModel(); }) + 8; if (own) { bx = button(L"put your own in", bx, by, [this] { bringModel(); }, look::magenta) + 8; button(L"paint", bx, by, [this] { startPaint(); }, look::magenta); }
            Hit m; m.b = area; m.drag = [this](float dx, float dy, float, float) { camera.turn -= dx * 0.01f; camera.tilt = std::clamp(camera.tilt + dy * 0.01f, -1.5f, 1.5f); }; m.wheel = [this](float n) { camera.zoom = std::clamp(camera.zoom * std::pow(0.88f, n), 0.08f, 6.0f); }; m.twice = [this] { camera = {}; }; hits.push_back(m); break; }
        case What::pictures: { picture = std::clamp(picture, 0, int(c.sheet.size()) - 1); auto& p = c.sheet[size_t(picture)]; d += L"   " + wide(p.first) + L"   " + std::to_wstring(p.second.width) + L" \u00D7 " + std::to_wstring(p.second.height); float side = c.sheet.size() > 1 && area.w > 300 ? 170.0f : 0.0f; gpu->fill(area, look::panel); gpu->picture(p.second, {area.x + 12, area.y + 12, area.w - side - 24, area.h - 24});
            if (side > 0) list({area.x + area.w - side, area.y, side, area.h}, names, c.sheet.size(), 30, [&](size_t n, Box r, bool o) { bool on = int(n) == picture; if (on) gpu->fill(r, look::cobalt); else if (o) gpu->fill(r, 0xFFFFFF, 0.09f); gpu->text(wide(c.sheet[n].first), {r.x + 8, r.y, r.w - 16, r.h}, 12); }, [this](size_t n) { picture = int(n); });
            bx = button(L"save the picture", bx, by, [this] { savePicture(); }) + 8; if (!compare && iv::extension(i.name) == "wtd") { bx = button(L"change", bx, by, [this] { changePicture(); }, look::magenta) + 8; bx = button(L"add", bx, by, [this] { addPictures(); }, look::magenta) + 8; if (c.sheet.size() > 1) button(L"take out", bx, by, [this] { dropPicture(); }, look::grey); } break; }
        case What::text: { seek(); bool can = !compare && (c.words || c.unit == "text"); d += L"   " + (within.empty() ? L"" : number(seen.size()) + L" of ") + number(c.lines.size()) + L" lines"; if (can) d += L"   click one to change it"; gpu->fill(area, look::panel); field({area.x, area.y, area.w, 30}, within, L"search in here");
            std::function<void(size_t)> pick; if (can) pick = [this](size_t n) { if (n < seen.size()) changeLine(seen[n]); }; list({area.x, area.y + 36, area.w, area.h - 42}, lines, seen.size(), 18, [&](size_t k, Box r, bool o) { size_t n = seen[k]; if (o) gpu->fill(r, 0xFFFFFF, 0.09f); gpu->text(std::to_wstring(n + 1), {r.x, r.y, 46, r.h}, 12, 0xFFFFFF, 0.3f, 400, 2, false, true); gpu->text(c.lines[n], {r.x + 58, r.y, r.w - 66, r.h}, 13, 0xFFFFFF, 0.9f, 400, 0, false, true); }, pick);
            if (c.changed) button(L"save " + number(c.changed) + (c.changed == 1 ? L" changed line" : L" changed lines"), bx, by, [this] { saveLines(); }); else if (can && !c.words) button(L"change the text", bx, by, [this] { changeText(0); }); break; }
        case What::clips: clipsView(area, bx, by, d); break;
        case What::effects: effectsView(area, d); break;
        case What::sound: d += L"   " + clock(c.sound.seconds()) + L"   " + number(size_t(c.sound.rate)) + L" Hz"; gpu->fill(area, look::panel); wave(area, c.sound); player(area, [this] { auto k = content; speaker.play(k->sound); }); bx = button(L"save as WAV", bx, by, [this] { auto k = content; saveSound(iv::stem(subject.name), [k] { return k->sound; }); }) + 8; if (!compare) button(L"put your own in", bx, by, [this] { changeSound(); }, look::magenta); break;
        case What::bank: { auto& e = c.bank->entries; d += L"   " + number(e.size()) + (e.size() == 1 ? L" sound" : L" sounds"); gpu->fill(area, look::panel);
            list({area.x, area.y, area.w, area.h - 64}, names, e.size(), 30, [&](size_t n, Box r, bool o) { bool on = int(n) == chosen; if (on) gpu->fill(r, look::cobalt); else if (o) gpu->fill(r, 0xFFFFFF, 0.09f); wchar_t b[16]; swprintf(b, 16, L"%08x", e[n].hash); gpu->text(b, {r.x + 14, r.y, 120, r.h}, 13, 0xFFFFFF, 1, 400, 0, false, true); swprintf(b, 16, L"%.1f s", e[n].seconds()); gpu->text(b, {r.x + 140, r.y, 80, r.h}, 13, 0xFFFFFF, look::dim); }, [this](size_t n) { chosen = int(n); playChosen(); });
            player(area, [this] { if (chosen < 0) chosen = 0; playChosen(); }); if (chosen >= 0) bx = button(L"save as WAV", bx, by, [this] { auto k = content; size_t n = size_t(chosen); char b[12]; snprintf(b, sizeof b, "%08x", k->bank->entries[n].hash); saveSound(b, [k, n] { return k->bank->decode(k->bank->entries[n]); }); }) + 8; if (chosen >= 0 && !compare) button(L"put your own in", bx, by, [this] { changeSound(); }, look::magenta); break; }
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
    void field(Box b, std::wstring& s, const std::wstring& hint) { bool on = typing == &s; gpu->fill(b, 0xFFFFFF, on ? 1 : 0.85f); gpu->text(s.empty() ? hint : s, {b.x + 10, b.y, b.w - 20, b.h}, 14, 0, s.empty() ? 0.5f : 1); if (on) gpu->fill({b.x + 11 + std::min(s.empty() ? 0 : gpu->width(s, 14), b.w - 24), b.y + 7, 1, b.h - 14}, 0); tap(b, [this, &s] { typing = &s; }); }
    void box(float x, float y, bool on, float a = 1) { gpu->frame({x, y, 18, 18}, 0xFFFFFF, 0.8f * a, 1.5f); if (on) gpu->fill({x + 4, y + 4, 10, 10}, 0x3D7BFF, a); }
    float button(const std::wstring& s, float x, float y, Act go, uint32_t c = look::cobalt) { float k = gpu->width(s, 13) + 28; Box b{x, y, k, 32}; gpu->fill(b, c); if (over(b)) gpu->frame(b, 0xFFFFFF, 0.7f, 2); gpu->text(s, b, 13, 0xFFFFFF, 1, 400, 1); tap(b, go); return x + k; }
    void list(Box b, Scroll& s, size_t n, float row, const std::function<void(size_t, Box, bool)>& paint, std::function<void(size_t)> pick) {
        float all = float(n) * row, most = std::max(0.0f, all - b.h); s.at = std::clamp(s.at, 0.0f, most); Hit r; r.b = b; r.wheel = [&s, row](float k) { s.at -= k * std::max(row, 28.0f) * 3; };
        if (pick) r.click = [this, &s, b, row, n, pick] { size_t k = size_t(std::max(0.0f, my - b.y + s.at) / row); if (k < n) pick(k); }; hits.push_back(r); gpu->clip(b);
        for (size_t k = size_t(s.at / row); k < n && float(k) * row < s.at + b.h; k++) { Box q{b.x, b.y + float(k) * row - s.at, b.w - (most > 0 ? 10 : 0), row}; paint(k, q, pick && b.has(mx, my) && q.has(mx, my)); }
        if (most > 0) { float th = std::max(28.0f, b.h * b.h / all), ty = b.y + s.at / most * (b.h - th); Box q{b.x + b.w - 6, ty, 6, th}, grab{b.x + b.w - 12, b.y, 12, b.h}; gpu->fill(q, 0xFFFFFF, over(grab) ? 0.5f : 0.22f); Hit g; g.b = grab; g.drag = [&s, b, th, most](float, float, float, float y) { s.at = std::clamp((y - b.y - th / 2) / (b.h - th), 0.0f, 1.0f) * most; }; hits.push_back(g); }
        gpu->unclip();
    }

    // The mouse and the keys ---------------------------------------------------
    void move(float x, float y) { if (held) held(x - mx, y - my, x, y); mx = x; my = y; }
    void down() { held = nullptr; pressed = {}; for (size_t i = hits.size(); i-- > 0;) if (hits[i].b.has(mx, my) && (hits[i].click || hits[i].drag)) { held = hits[i].drag; released = hits[i].release; if (auto p = hits[i].press) p(); pressed = hits[i].b; armed = bool(hits[i].click); return; } }
    void up() { held = nullptr; if (auto r = released) { released = nullptr; r(); } if (!armed || !pressed.has(mx, my)) { armed = false; return; } armed = false; for (size_t i = hits.size(); i-- > 0;) if (hits[i].b.has(mx, my) && hits[i].click) { auto c = hits[i].click; c(); return; } }
    void twice() { for (size_t i = hits.size(); i-- > 0;) if (hits[i].b.has(mx, my)) { if (hits[i].twice) { auto c = hits[i].twice; c(); } else { down(); } return; } }
    void wheel(float n) { for (size_t i = hits.size(); i-- > 0;) if (hits[i].b.has(mx, my) && hits[i].wheel) { auto c = hits[i].wheel; c(n); return; } }
    void type(wchar_t c) { if (!lib || paint || coming) return; if (typing) { if (c == 27 || c == 13) typing = nullptr; else if (c == 8) { if (!typing->empty()) typing->pop_back(); } else if (c >= 32 && c != 127 && typing->size() < 80) *typing += c; return; } if (page == Page::mods || page == Page::scenes || page == Page::missions || page == Page::city || page == Page::garage || page == Page::radio || page == Page::saves || page == Page::tv) return; if (page == Page::web) { if (net.cafe && !net.reading && !maker.on) net.cafe->type(c); return; } if (page == Page::phone) { if ((c >= '0' && c <= '9') || c == '#') phonePress({iv::Handy::Key::digit, std::string(1, char(c))}); return; } if (c == L' ' && page == Page::files && content && content->what == What::clips && search.empty()) return; if (c == 27) { search.clear(); sift(); return; } if (c == 8) { if (!search.empty()) { search.pop_back(); sift(); } return; } if (c < 32 || c == 127) return; if (page != Page::files) go(Page::files); search += c; sift(); }
    void key(WPARAM k) {
        if (paint) { if (k == 'Z' && GetKeyState(VK_CONTROL) < 0) paint->easel.undo(); return; } if (coming) return; if (page == Page::scenes) { sceneKey(k); return; } if (page == Page::city) { cityKey(k); return; } if (page == Page::phone) { phoneKey(k); return; } if (page == Page::tv) { tvKey(k); return; } if (page == Page::web) { webKey(k); return; } if (k == VK_SPACE && !typing && page == Page::files && content && (content->what == What::clips || content->what == What::effects)) { run = !run; ticked = now(); return; }
        if (!lib || page != Page::files) return; if (GetKeyState(VK_CONTROL) < 0 && k == 'V') { if (IsClipboardFormatAvailable(CF_UNICODETEXT) && OpenClipboard(hwnd)) { if (auto d = GetClipboardData(CF_UNICODETEXT)) if (auto p = static_cast<const wchar_t*>(GlobalLock(d))) { for (; *p && search.size() < 200; p++) if (*p >= 32) search += *p; GlobalUnlock(d); } CloseClipboard(); sift(); } return; }
        if (shown.empty() || (k != VK_UP && k != VK_DOWN)) return; auto p = std::find(shown.begin(), shown.end(), item); size_t n = p == shown.end() ? 0 : size_t(p - shown.begin()); if (p != shown.end()) { if (k == VK_DOWN && n + 1 < shown.size()) n++; if (k == VK_UP && n) n--; } float room = h - 126 - 20 - 42; files.at = std::clamp(files.at, float(n + 1) * 44 - room, float(n) * 44); open(shown[n]);
    }
    void later(Act a) { if (direct) { a(); return; } { std::lock_guard g(lock); waiting.push_back(std::move(a)); } PostMessageW(hwnd, WM_APP, 0, 0); }
    void deliver() { std::vector<Act> a; { std::lock_guard g(lock); a.swap(waiting); } for (auto& f : a) f(); }
    bool moving = false; std::atomic<int> saving{0};
private:
    size_t count[iv::kinds]{}; Scroll archives, files, names, lines; Scroll mods, parts; std::vector<Hit> hits; float mx = -1, my = -1; std::function<void(float, float, float, float)> held; std::function<void()> released; Box pressed; bool armed = false; double since = -10; std::atomic<int> ticket{0}; std::mutex lock; std::vector<Act> waiting; uint64_t memo = 0;
    static double now() { static const auto t = std::chrono::steady_clock::now(); return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); }
    bool over(Box b) const { return b.has(mx, my); }
    void tap(Box b, Act a) { Hit t; t.b = b; t.click = std::move(a); hits.push_back(std::move(t)); }
    void work(std::function<Act()> f) { if (direct) { f()(); return; } std::thread([this, f = std::move(f)]() mutable { CoInitializeEx(nullptr, COINIT_MULTITHREADED); Act a = f(); CoUninitialize(); later(std::move(a)); }).detach(); }
    void save(const std::wstring& name, const wchar_t* ext, std::function<void(const fs::path&)> f) {
        auto to = pickSave(name, ext); if (!to) return; std::error_code e; auto inside = iv::lower(iv::text(fs::weakly_canonical(*to, e))), root = iv::lower(iv::text(fs::weakly_canonical(lib->root, e))) + "/"; if (inside.rfind(root, 0) == 0) { notice = L"pick a place outside the game's own folder"; return; }
        if (!f) { try { startFilm(*to); } catch (const std::exception& x) { notice = wide(x.what()); } return; }
        notice = L"saving"; saving++; work([this, f, p = *to]() -> Act { std::wstring n; try { f(p); n = L"saved " + p.filename().wstring(); } catch (const std::exception& e) { n = wide(e.what()); } saving--; return [this, n] { notice = n; }; });
    }
    void saveRaw() { auto i = subject; save(wide(i.name), nullptr, [i](const fs::path& p) { auto d = i.load(); std::ofstream o(p, std::ios::binary); o.write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size())); o.flush(); if (!o) throw iv::Problem("The file couldn't be written."); }); }
    void saveModel() { auto c = content; std::optional<size_t> q; if (part >= 0) q = size_t(part); save(wide(iv::stem(subject.name)) + L".obj", L"obj", [c, q](const fs::path& p) { saveObj(c->model, p, q); }); }
    void savePicture() { auto c = content; size_t n = size_t(picture); save(wide(c->sheet[n].first) + L".png", L"png", [c, n](const fs::path& p) { auto& q = c->sheet[n].second; writePng(p, q.width, q.height, q.rgba.data()); }); }
    std::optional<fs::path> ask(IFileDialog* d) { if (d->Show(hwnd) != S_OK) return {}; ComPtr<IShellItem> i; PWSTR p = nullptr; if (FAILED(d->GetResult(&i)) || FAILED(i->GetDisplayName(SIGDN_FILESYSPATH, &p))) return {}; fs::path o(p); CoTaskMemFree(p); return o; }
    std::optional<fs::path> pickFolder() { ComPtr<IFileOpenDialog> d; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return {}; d->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM); d->SetTitle(L"Choose your GTA IV folder"); return ask(d.Get()); }
    std::optional<fs::path> pickSave(const std::wstring& name, const wchar_t* ext) { ComPtr<IFileSaveDialog> d; if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return {}; std::wstring n = name; for (auto& c : n) if (wcschr(L"\\/:*?\"<>|", c)) c = L'_'; d->SetFileName(n.c_str()); if (ext) d->SetDefaultExtension(ext); d->SetOptions(FOS_OVERWRITEPROMPT | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST); return ask(d.Get()); }
    static fs::path place() { PWSTR p = nullptr; if (FAILED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &p))) return {}; fs::path o = fs::path(p) / "WinIV"; CoTaskMemFree(p); return o; }
    std::string settings() { std::ifstream f(place() / "settings.txt"); std::string a, b; std::getline(f, a); std::getline(f, b); std::getline(f, agreed); if (std::string c; std::getline(f, c)) { std::istringstream q(c); float x; int y; if (q >> x >> y && x >= 0 && x < 24 && y >= 0 && y < iv::weathers) { hour = x; weather = y; } } memo = std::strtoull(b.c_str(), nullptr, 10); return a; }
    void keep(const std::string& folder) { std::error_code e; fs::create_directories(place(), e); std::ofstream(place() / "settings.txt", std::ios::trunc) << folder << "\n" << memo << "\n" << agreed << "\n" << hour << " " << weather << "\n"; }
    std::vector<fs::path> pickFiles(const wchar_t* title, bool many, bool folders = false) { ComPtr<IFileOpenDialog> d; std::vector<fs::path> o; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return o; d->SetOptions(FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | (many ? FOS_ALLOWMULTISELECT : 0) | (folders ? FOS_PICKFOLDERS : 0)); d->SetTitle(title); if (d->Show(hwnd) != S_OK) return o; ComPtr<IShellItemArray> l; DWORD n = 0; if (FAILED(d->GetResults(&l)) || FAILED(l->GetCount(&n))) return o; for (DWORD i = 0; i < n; i++) { ComPtr<IShellItem> x; PWSTR p = nullptr; if (SUCCEEDED(l->GetItemAt(i, &x)) && SUCCEEDED(x->GetDisplayName(SIGDN_FILESYSPATH, &p))) { o.push_back(p); CoTaskMemFree(p); } } return o; }
};

