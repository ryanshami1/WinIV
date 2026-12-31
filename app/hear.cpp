// WinIV: a stream of sound that never stops, and the list of everything there is to hear.
#include "app.h"
using Sort_ = iv::Noise::Kind;

/// Four short pieces go round: whenever Windows is done with one it is filled again.
Stream::Stream(std::shared_ptr<iv::Ears> e) : Stream(Fill([this, e](float* l, float* r, int n) { e->mixer.volume = on && clock_() - beat < 0.4 ? 1.f : 0.f; e->mixer.render(l, r, n); })) {}
Stream::Stream(Fill f_) : make(std::move(f_)), beat(clock_()) {
    WAVEFORMATEX f{WAVE_FORMAT_PCM, 2, iv::Mixer::rate, iv::Mixer::rate * 4, 4, 16, 0}; bell = CreateEventW(nullptr, FALSE, FALSE, nullptr); if (!bell || waveOutOpen(&out, WAVE_MAPPER, &f, DWORD_PTR(bell), 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) { out = nullptr; return; } hand = std::thread([this] { run(); });
}
Stream::~Stream() { stop = true; if (bell) SetEvent(bell); if (hand.joinable()) hand.join(); if (out) { waveOutReset(out); for (auto& h : heads) if (h.dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(out, &h, sizeof h); waveOutClose(out); } if (bell) CloseHandle(bell); }
double Stream::clock_() { return double(GetTickCount64()) / 1000; }
void Stream::run() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST); std::vector<float> l(size), r(size); auto fill = [&](size_t i) { make(l.data(), r.data(), int(size)); for (size_t k = 0; k < size; k++) { data[i][2 * k] = int16_t(l[k] * 32767); data[i][2 * k + 1] = int16_t(r[k] * 32767); } auto& h = heads[i]; h.dwFlags &= ~DWORD(WHDR_DONE); waveOutWrite(out, &h, sizeof h); };
    for (size_t i = 0; i < pieces; i++) { data[i].resize(size * 2); heads[i] = {}; heads[i].lpData = reinterpret_cast<LPSTR>(data[i].data()); heads[i].dwBufferLength = DWORD(size * 4); if (waveOutPrepareHeader(out, &heads[i], sizeof heads[i]) != MMSYSERR_NOERROR) return; fill(i); } while (!stop) { WaitForSingleObject(bell, 200); for (size_t i = 0; i < pieces && !stop; i++) if (heads[i].dwFlags & WHDR_DONE) fill(i); }
}

/// The sounds are read once for a game and then shared by every visit.
void App::readShelf() {
    if (shelf || shelving || !lib) return; shelving = true; auto l = lib; auto own = makingPlace() / "Sounds"; work([this, l, own]() -> Act { std::shared_ptr<iv::Shelf> s; std::string wrong; try { s = std::make_shared<iv::Shelf>(*l, own, [](const fs::path& p) -> std::optional<iv::Sound> { thread_local struct Com { HRESULT h = CoInitializeEx(nullptr, COINIT_MULTITHREADED); ~Com() { if (SUCCEEDED(h)) CoUninitialize(); } } com; return loadSound(p); }); } catch (const std::exception& e) { wrong = e.what(); } return [this, l, s, wrong] { shelving = false; if (!wrong.empty()) notice = wide(wrong); if (lib == l) { shelf = s; shelfOf = l; making.foundFor = "-"; } }; });
}
/// Goes on listening from where the camera is. Called once for every picture.
void App::hearCity(double dt) {
    auto& o = *outing; if (o.show != o.town && !direct) return; readShelf(); if (!shelf) return; if (!o.ears) { o.ears = std::make_shared<iv::Ears>(*o.town, shelf); if (!direct && !silent) { o.stream = std::make_unique<Stream>(o.ears); if (!o.stream->works()) { o.stream.reset(); notice = L"Windows has nowhere to play sound."; } } }
    if (o.stream) { o.stream->beat = Stream::clock_(); o.stream->on = hearing && !film; } if (!film && dt > 0) o.ears->hear(dt, iv::Weather(sky));
}
void App::bringSound(std::vector<fs::path> from) {
    if (!shelf || from.empty()) return; auto s = shelf; notice = L"reading"; work([this, s, from]() -> Act { std::wstring n; for (auto& p : from) try { auto x = s->bring(p); n = L"added " + wide(x.title); } catch (const std::exception& e) { n = wide(e.what()); } return [this, n] { notice = n; making.sounds = int(Sort_::mine); making.foundFor = "-"; }; });
}
bool App::soundFile(const fs::path& p) { auto x = iv::lower(iv::text(p.extension())); for (auto e : {".wav", ".mp3", ".m4a", ".aac", ".wma", ".flac"}) if (x == e) return true; return false; }
void App::listen(const iv::Noise& n) {
    if (!outing || !outing->ears) return; auto e = outing->ears; if (e->trying() == n.id) { e->hush(); return; } e->hush(); auto s = shelf; making.wanted = n.id; work([this, e, s, id = n.id]() -> Act { auto x = s->read(id); return [this, e, x, id] { if (!outing || outing->ears != e || making.wanted != id) return; if (x) e->test(x, id); else notice = L"That sound can't be played"; }; });
}
/// Whoever is chosen says it; music and places come from everywhere.
void App::useSound(const iv::Noise& n) {
    auto& t = *outing->town; if (!t.story) { listen(n); return; } if (outing->ears) outing->ears->hush(); bool wideOne = n.kind == Sort_::music || n.kind == Sort_::place; auto p = t.picked(); t.cueHere(n.id, n.title, n.length, wideOne ? 0.5f : 1.f, wideOne || n.kind == Sort_::mine || !p ? "" : p->id, n.said, n.kind == Sort_::line || n.kind == Sort_::voice);
}
const std::vector<iv::Noise>& App::noises() {
    static const std::vector<iv::Noise> none; if (!shelf) return none; if (making.sounds == int(Sort_::mine)) return making.mine; if (making.sounds == int(Sort_::voice) && making.sameVoice && outing && outing->town) if (auto p = outing->town->picked(); p && p->kind == iv::Added::Kind::person) if (auto v = shelf->voices.find(shelf->voice(p->model)); v != shelf->voices.end()) return v->second; return shelf->lists[making.sounds];
}
void App::soundPanel(float x0, float y) {
    auto& m = making; auto& t = *outing->town; static const wchar_t* const names[] = {L"lines", L"voices", L"effects", L"places", L"radio", L"mine"}; float x = x0; for (int i = 0; i < 6; i++) { float a = gpu->width(names[i], 12); Box b{x, y, a + 2, 22}; gpu->text(names[i], b, 12, 0xFFFFFF, m.sounds == i ? 1 : over(b) ? 0.75f : 0.45f); tap(b, [this, i] { making.sounds = i; making.foundFor = "-"; making.scroll.at = 0; }); x += a + 11; } y += 28; auto p = t.picked(); bool person = p && p->kind == iv::Added::Kind::person;
    if (m.sounds == int(Sort_::mine)) { button(L"add a sound file", x0, y, [this] { bringSound(pickFiles(L"Choose a sound", true)); }, look::magenta); y += 38; } if (m.sounds == int(Sort_::voice) && person) { float b = x0; for (bool own : {true, false}) b = button(own ? L"their voice" : L"everyone", b, y, [this, own] { making.sameVoice = own; making.foundFor = "-"; }, m.sameVoice == own ? look::cobalt : look::grey) + 6; y += 38; }
    auto who = m.sounds == int(Sort_::voice) && person && m.sameVoice ? p->model : std::string(); auto key = "sound " + std::to_string(m.sounds) + who + "|" + iv::lower(narrow(m.sought)) + (shelf ? "" : "?"); if (key != m.foundFor) { m.foundFor = key; m.found.clear(); m.scroll.at = 0; if (shelf && m.sounds == int(Sort_::mine)) m.mine = shelf->own(); std::vector<std::string> q; std::istringstream in(iv::lower(narrow(m.sought))); for (std::string s; in >> s;) q.push_back(s); auto& l = noises(); for (size_t i = 0; i < l.size(); i++) { if (!q.empty()) { auto s = iv::lower(l[i].title) + " " + l[i].detail; if (!std::all_of(q.begin(), q.end(), [&](auto& w) { return s.find(w) != std::string::npos; })) continue; } m.found.push_back(i); } }
    field({x0, y, 240, 32}, m.sought, L"search " + number(m.found.size()) + L" sounds"); y += 40; if (!shelf) { dots(x0, y + 16, 240); moving = true; } auto on = outing->ears ? outing->ears->trying() : std::string(); auto& l = noises(); const float foot = 50;
    list({x0, y, 240, std::max(40.f, h - y - 20 - foot)}, m.scroll, m.found.size(), 40, [&](size_t k, Box r, bool o) { if (m.found[k] >= l.size()) return; auto& n = l[m.found[k]]; bool runs = n.id == on; if (o) gpu->fill(r, 0xFFFFFF, 0.09f); Box q{r.x + 4, r.y + 6, 28, 28}; gpu->fill(q, runs ? look::emerald : look::grey); if (runs) gpu->fill({q.x + 9, q.y + 9, 10, 10}, 0xFFFFFF); else gpu->text(L"\u25B6", q, 10, 0xFFFFFF, 1, 400, 1); wchar_t b[24]; swprintf(b, 24, L"%.1f s   ", n.length); gpu->text(wide(n.title), {r.x + 40, r.y + 3, r.w - 46, 20}, 13); gpu->text((n.length < 60 ? std::wstring(b) : clock(n.length) + L"   ") + wide(n.detail), {r.x + 40, r.y + 20, r.w - 46, 16}, 11, 0xFFFFFF, look::dim); },
        [this, x0](size_t k) { if (!outing || !outing->town || film) return; auto& v = noises(); if (k >= making.found.size() || making.found[k] >= v.size()) return; auto n = v[making.found[k]]; if (mx < x0 + 36) listen(n); else useSound(n); });
    static const wchar_t* const hints[] = {L"What the characters say. It comes with its subtitle, and whoever is chosen says it.", L"What people say in passing. Whoever is chosen says it.", L"Doors, engines, guns, steps. From whoever is chosen, or from everywhere.", L"Bars, shops, a busker.", L"The radio stations, adverts and news.", L"Your own sounds, also by dropping them on the window."}; gpu->text(!shelf ? L"reading the game's sounds" : t.story ? hints[m.sounds] : L"Click to listen. Open a scene to use them in it.", {x0, h - 20 - foot + 4, 240, foot}, 11, 0xFFFFFF, look::dim, 400, 0, true);
}
