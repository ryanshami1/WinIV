// WinIV: changing pictures, game text and text files.
#include "app.h"
#include "../src/edit.h"
#include <wincodec.h>
#include <uxtheme.h>
#include <commdlg.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>

Picture loadPicture(const fs::path& p) {
    ComPtr<IWICImagingFactory> f; ok(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f)), "pictures"); ComPtr<IWICBitmapDecoder> d; ComPtr<IWICBitmapFrameDecode> one; ComPtr<IWICFormatConverter> c; UINT w = 0, h = 0;
    if (FAILED(f->CreateDecoderFromFilename(p.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d)) || FAILED(d->GetFrame(0, &one)) || FAILED(one->GetSize(&w, &h)) || !w || !h) throw iv::Problem(iv::text(p.filename()) + " isn't a picture WinIV can read."); if (w > 16384 || h > 16384) throw iv::Problem("That picture is too big.");
    Picture o{int(w), int(h), iv::Data(size_t(w) * h * 4)}; if (FAILED(f->CreateFormatConverter(&c)) || FAILED(c->Initialize(one.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) || FAILED(c->CopyPixels(nullptr, w * 4, UINT(o.rgba.size()), o.rgba.data()))) throw iv::Problem("That picture couldn't be read."); return o;
}

// The window text is typed in ------------------------------------------------------
static float dpi(HWND w) { return float(GetDpiForWindow(w)) / 96; }
LRESULT CALLBACK TextWindow::proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    auto t = reinterpret_cast<TextWindow*>(GetWindowLongPtrW(w, GWLP_USERDATA)); if (m == WM_NCCREATE) { t = static_cast<TextWindow*>(reinterpret_cast<CREATESTRUCTW*>(b)->lpCreateParams); SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(t)); } if (!t) return DefWindowProcW(w, m, a, b);
    switch (m) {
    case WM_SIZE: { float k = dpi(w); int x = LOWORD(b), y = HIWORD(b), g = int(12 * k), bh = int(34 * k); MoveWindow(t->edit, g, g, std::max(10, x - 2 * g), std::max(10, y - 3 * g - bh), TRUE); MoveWindow(t->yes, g, y - g - bh, int(110 * k), bh, TRUE); MoveWindow(t->no, 2 * g + int(110 * k), y - g - bh, int(90 * k), bh, TRUE); return 0; }
    case WM_SETFOCUS: SetFocus(t->edit); return 0;
    case WM_CTLCOLOREDIT: SetTextColor(HDC(a), RGB(235, 235, 235)); SetBkColor(HDC(a), RGB(0x1D, 0x1D, 0x21)); return LRESULT(t->back);
    case WM_DRAWITEM: { auto d = reinterpret_cast<DRAWITEMSTRUCT*>(b); HBRUSH c = CreateSolidBrush(d->hwndItem == t->yes ? RGB(0, 0x4F, 0xF0) : RGB(0x4B, 0x4B, 0x52)); FillRect(d->hDC, &d->rcItem, c); DeleteObject(c); wchar_t s[40]; GetWindowTextW(d->hwndItem, s, 40); SetTextColor(d->hDC, RGB(255, 255, 255)); SetBkMode(d->hDC, TRANSPARENT); SelectObject(d->hDC, t->face); DrawTextW(d->hDC, s, -1, &d->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE); if (d->itemState & ODS_FOCUS) { InflateRect(&d->rcItem, -3, -3); DrawFocusRect(d->hDC, &d->rcItem); } return TRUE; }
    case WM_COMMAND: if (HWND(b) == t->yes && HIWORD(a) == BN_CLICKED) { t->kept = true; t->done = true; } else if (HWND(b) == t->no && HIWORD(a) == BN_CLICKED) SendMessageW(w, WM_CLOSE, 0, 0); return 0;
    case WM_CLOSE: if (!SendMessageW(t->edit, EM_GETMODIFY, 0, 0) || MessageBoxW(w, L"Leave without keeping what you changed?", L"WinIV", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) t->done = true; return 0;
    } return DefWindowProcW(w, m, a, b);
}
TextWindow::TextWindow(HWND owner, const std::wstring& title, const std::wstring& text, size_t line, bool brief) {
    auto me = GetModuleHandleW(nullptr); static ATOM once = [&] { WNDCLASSEXW c{sizeof c}; c.lpfnWndProc = proc; c.hInstance = me; c.hCursor = LoadCursorW(nullptr, IDC_ARROW); c.hIcon = LoadIconW(me, MAKEINTRESOURCEW(1)); c.hbrBackground = HBRUSH(GetStockObject(BLACK_BRUSH)); c.lpszClassName = L"WinIVText"; return RegisterClassExW(&c); }(); (void)once;
    back = CreateSolidBrush(RGB(0x1D, 0x1D, 0x21)); float k = owner ? dpi(owner) : float(GetDpiForSystem()) / 96; auto font = [&](const wchar_t* n) { return CreateFontW(-int(15 * k), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, n); }; face = font(L"Segoe UI"); fixed = font(L"Consolas");
    int ww = int((brief ? 640 : 1000) * k), hh = int((brief ? 260 : 720) * k), x = CW_USEDEFAULT, y = CW_USEDEFAULT; RECT r; if (owner && GetWindowRect(owner, &r)) { x = (r.left + r.right - ww) / 2; y = std::max(LONG(0), (r.top + r.bottom - hh) / 2); }
    // The words go in before the window gets its size, so nothing is drawn twice.
    window = CreateWindowExW(0, L"WinIVText", title.c_str(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x, y, ww, hh, owner, nullptr, me, this); if (!window) throw iv::Problem("The window couldn't be opened."); BOOL dark = TRUE; DwmSetWindowAttribute(window, 20, &dark, sizeof dark);
    edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_WANTRETURN | ES_NOHIDESEL | (brief ? ES_AUTOVSCROLL : WS_HSCROLL | ES_AUTOHSCROLL | ES_AUTOVSCROLL), 0, 0, 10, 10, window, nullptr, me, nullptr); yes = CreateWindowExW(0, L"BUTTON", L"keep it", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 10, 10, window, nullptr, me, nullptr); no = CreateWindowExW(0, L"BUTTON", L"cancel", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 10, 10, window, nullptr, me, nullptr);
    SetWindowTheme(edit, L"DarkMode_Explorer", nullptr); SendMessageW(edit, WM_SETFONT, WPARAM(brief ? face : fixed), 0); SendMessageW(edit, EM_SETLIMITTEXT, 0x7FFFFFFE, 0); int tab = 16; SendMessageW(edit, EM_SETTABSTOPS, 1, LPARAM(&tab)); std::wstring s; s.reserve(text.size() + 1000); for (size_t i = 0; i < text.size(); i++) { if (text[i] == L'\n' && (!i || text[i - 1] != L'\r')) s += L'\r'; s += text[i]; } SetWindowTextW(edit, s.c_str());
    RECT c; GetClientRect(window, &c); SendMessageW(window, WM_SIZE, 0, MAKELPARAM(c.right, c.bottom)); auto at = SendMessageW(edit, EM_LINEINDEX, line, 0); if (at > 0) { SendMessageW(edit, EM_SETSEL, WPARAM(at), at); SendMessageW(edit, EM_LINESCROLL, 0, LPARAM(line > 8 ? line - 8 : 0) - SendMessageW(edit, EM_GETFIRSTVISIBLELINE, 0, 0)); } SendMessageW(edit, EM_SETMODIFY, FALSE, 0);
}
TextWindow::~TextWindow() { if (window) DestroyWindow(window); DeleteObject(back); DeleteObject(face); DeleteObject(fixed); }
std::wstring TextWindow::text() const { std::wstring s(size_t(GetWindowTextLengthW(edit)) + 1, 0); s.resize(size_t(GetWindowTextW(edit, s.data(), int(s.size())))); std::wstring o; o.reserve(s.size()); for (size_t i = 0; i < s.size(); i++) if (s[i] != L'\r' || i + 1 >= s.size() || s[i + 1] != L'\n') o += s[i]; return o; }
std::optional<std::wstring> TextWindow::run(HWND owner) {
    if (owner) EnableWindow(owner, FALSE); ShowWindow(window, SW_SHOW); SetFocus(edit);
    for (MSG m; !done && GetMessageW(&m, nullptr, 0, 0) > 0;) {
        if (m.message == WM_KEYDOWN && (m.hwnd == window || IsChild(window, m.hwnd))) { bool ctrl = GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0; if (m.wParam == VK_ESCAPE) { SendMessageW(window, WM_CLOSE, 0, 0); continue; } if (ctrl && (m.wParam == 'S' || m.wParam == VK_RETURN)) { kept = done = true; continue; } if (ctrl && m.wParam == 'A') { SendMessageW(edit, EM_SETSEL, 0, -1); continue; } if (m.hwnd != edit && (m.wParam == VK_TAB || m.wParam == VK_RETURN)) { if (m.wParam == VK_TAB) SetFocus(m.hwnd == yes ? no : edit); else SendMessageW(m.hwnd, BM_CLICK, 0, 0); continue; } if (ctrl && m.wParam == VK_TAB) { SetFocus(yes); continue; } }
        TranslateMessage(&m); DispatchMessageW(&m);
    }
    // First the main window can be used again, then this one goes; otherwise Windows brings another program to the front.
    if (owner) EnableWindow(owner, TRUE); if (!done) PostQuitMessage(0); if (!kept) return {}; return text();
}

// What the pages do with it ----------------------------------------------------------
bool App::leave() { if (paint && paint->easel.dirty() && !sure(L"Throw your paint away?", L"What you painted on " + wide(iv::stem(subject.name)) + L" isn't in the game yet.", L"Throw it away")) return false; if (!content || !content->changed) return true; if (!sure(L"Leave without saving?", L"You changed " + number(content->changed) + (content->changed == 1 ? L" line" : L" lines") + L" of " + wide(subject.name) + L". They aren't in the game yet.", L"Leave")) return false; content->changed = 0; return true; }
bool App::quiet() { if (!iv::Workshop::gameRuns()) return true; notice = L"The game is running. Quit it first, then try again."; return false; }
void App::changePicture() {
    if (!quiet() || !mayChange()) return; auto p = pickFiles((L"Choose a picture for " + wide(content->sheet[size_t(picture)].first)).c_str(), false); if (p.empty()) return; auto name = content->sheet[size_t(picture)].first; auto i = subject; auto from = p[0];
    change(L"changing " + wide(name), [name, i, from](iv::Workshop& s) { auto q = loadPicture(from); s.apply("new picture for " + name, {writeOf(i, iv::replaceTexture(i.load(), name, {q.width, q.height, std::move(q.rgba)}))}, false); return L"changed " + wide(name); });
}
void App::changeLine(size_t n) {
    auto c = content; if (n >= c->lines.size()) return;
    if (c->words) { auto [t, l] = c->spots[n]; auto& line = c->words->tables[t].lines[l]; auto was = wide(line.text); TextWindow w(hwnd, L"Line " + c->lines[n].substr(0, 17), was, 0, true); auto s = w.run(hwnd); if (!s || *s == was) return; line.text = narrow(*s); c->lines[n] = wordLine(c->words->tables[t], line); c->changed++; return; }
    if (c->unit == "text") changeText(n);
}
void App::changeText(size_t line) {
    if (!quiet()) return; try {
        auto d = subject.load(); auto s = iv::editable(d); if (!s) { notice = L"This file isn't plain text, so it can't be changed here"; return; } auto was = wide(*s); auto name = subject.name; TextWindow w(hwnd, wide(name), was, line, false); auto now = w.run(hwnd); if (!now || *now == was) return;
        auto fresh = iv::edited(d, narrow(*now)); if (fresh != d) write("changed " + name, {writeOf(subject, std::move(fresh))});
    } catch (const std::exception& e) { notice = wide(e.what()); }
}
void App::saveLines() { if (!content || !content->words || !content->changed || !quiet()) return; auto n = content->changed; auto d = content->words->data(); if (!mayChange()) return; content->changed = 0; write("changed " + std::to_string(n) + (n == 1 ? " line" : " lines") + " of " + subject.name, {writeOf(subject, std::move(d))}); }

// Sounds -------------------------------------------------------------------------------
iv::Sound loadSound(const fs::path& p) {
    std::error_code e; if (fs::file_size(p, e) < 400000000 && !e && iv::extension(iv::text(p.filename())) == "wav") if (auto s = iv::openWav(iv::readAll(p))) return *s;
    auto name = iv::text(p.filename()); if (!LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32) || !LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) throw iv::Problem("This Windows can't read " + name + ". A .wav file always works."); if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE))) throw iv::Problem("Windows couldn't start reading sounds."); struct End { ~End() { MFShutdown(); } } end;
    iv::Sound s; { ComPtr<IMFSourceReader> r; ComPtr<IMFMediaType> want, is; auto bad = [&] { return iv::Problem(name + " isn't a sound WinIV can read."); }; if (FAILED(MFCreateSourceReaderFromURL(p.c_str(), nullptr, &r)) || FAILED(MFCreateMediaType(&want))) throw bad(); const DWORD first = DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM); r->SetStreamSelection(DWORD(MF_SOURCE_READER_ALL_STREAMS), FALSE); r->SetStreamSelection(first, TRUE); want->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio); want->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM); want->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
        UINT32 rate = 0, ch = 0; if (FAILED(r->SetCurrentMediaType(first, nullptr, want.Get())) || FAILED(r->GetCurrentMediaType(first, &is)) || FAILED(is->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate)) || FAILED(is->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &ch)) || !rate || !ch) throw bad(); s.rate = int(rate);
        for (;;) { DWORD flags = 0; ComPtr<IMFSample> one; if (FAILED(r->ReadSample(first, 0, nullptr, &flags, nullptr, &one))) throw iv::Problem(name + " couldn't be read to the end."); if (one) { ComPtr<IMFMediaBuffer> b; BYTE* d = nullptr; DWORD n = 0; if (FAILED(one->ConvertToContiguousBuffer(&b)) || FAILED(b->Lock(&d, nullptr, &n))) throw bad(); auto q = reinterpret_cast<const int16_t*>(d); for (size_t i = 0; i + ch <= n / 2; i += ch) { s.samples.push_back(q[i]); s.samples.push_back(q[i + (ch > 1 ? 1 : 0)]); } b->Unlock(); } if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break; if (s.seconds() > 1800) throw iv::Problem(name + " is longer than half an hour."); } }
    if (s.samples.empty()) throw iv::Problem(name + " is empty."); return s;
}
void App::changeSound() {
    if (!quiet() || !mayChange()) return; bool bank = content->what == What::bank; if (bank && chosen < 0) return; auto p = pickFiles(L"Choose a sound: wav, mp3, m4a, wma or flac", false); if (p.empty()) return; auto i = subject; auto from = p[0]; size_t id = 0; int rate = content->sound.rate; if (bank) { auto& e = content->bank->entries[size_t(chosen)]; id = e.id; rate = e.rate; } auto l = lib;
    change(L"putting " + from.filename().wstring() + L" in", [i, from, id, rate, bank, l](iv::Workshop& s) { auto d = i.load(); auto x = iv::resampled(loadSound(from), rate); std::vector<iv::Write> w; if (!bank) w.push_back(writeOf(i, iv::replaceTrack(d, iv::stem(i.name), x))); else { auto now = iv::replaceSound(d, id, x); auto f = l->root / iv::path(iv::soundRooms); if (fs::exists(f)) { auto t = iv::readAll(f); if (auto r = iv::soundRoom(std::string(t.begin(), t.end()), iv::stem(i.name), d, now)) w.push_back({"", iv::soundRooms, iv::Data(r->begin(), r->end())}); } w.push_back(writeOf(i, std::move(now))); } auto n = iv::text(from.filename()); s.apply(n + " in " + i.name, w, false); return wide(n) + L" is in the game now"; });
}

// Pictures in and out ------------------------------------------------------------------
static iv::Rgba rgba(const fs::path& p) { auto q = loadPicture(p); return {q.width, q.height, std::move(q.rgba)}; }
void App::addPictures() {
    if (!quiet() || !mayChange()) return; auto p = pickFiles(L"Choose pictures to add. Each becomes a texture with the name of its file.", true); if (p.empty()) return; auto i = subject;
    change(L"adding pictures", [i, p](iv::Workshop& s) { std::vector<iv::NewPicture> l; for (auto& f : p) l.push_back({iv::plainName(iv::lower(iv::text(f.stem()))), rgba(f)}); auto t = "added " + std::to_string(l.size()) + (l.size() == 1 ? " texture to " : " textures to ") + i.name; s.apply(t, {writeOf(i, iv::changedTextures(i.load(), l))}, false); return wide(t); });
}
void App::dropPicture() { if (!quiet() || !mayChange()) return; auto n = content->sheet[size_t(picture)].first; auto i = subject; if (!sure(L"Take out " + wide(n) + L"?", L"It comes out of " + wide(i.name) + L". You can undo this on the mods page.", L"Take out")) return; change(L"taking it out", [i, n](iv::Workshop& s) { s.apply("took out " + n, {writeOf(i, iv::changedTextures(i.load(), {}, {n}))}, false); return wide(n) + L" is out"; }); }

// Models -------------------------------------------------------------------------------
void App::bringModel() {
    if (!quiet()) return; auto q = chosenPart(); if (!q || !content->model.model.parts[*q].own) { notice = L"Pick one of the pieces on the right first"; return; } auto p = pickFiles(L"Choose a 3D model: .obj or .stl", false); if (p.empty()) return; coming = std::make_shared<Coming>(); coming->from = p[0]; coming->part = *q; tryModel();
}
/// Works the new file out and shows it, without touching the game.
void App::tryModel() {
    auto c = coming; if (!c || c->working) return; c->working = true; c->wrong.clear(); camera = {}; auto i = subject; auto l = lib; auto old = content; bool z = c->zUp; auto want = c->fit; auto from = c->from; size_t q = c->part; gpu->forgetScene();
    work([c, i, l, old, z, want, from, q, this]() -> Act {
        auto r = std::make_shared<Coming>(); std::shared_ptr<Content> look; try {
            auto s = iv::Shape::read(from, z); auto& part = old->model.model.parts[q]; iv::Bounds b; for (size_t k = part.first; k < part.first + part.count; k++) for (auto& v : old->model.model.meshes[k].vertices) b.add(v.at); r->odd = !iv::fits(s, b); if (want.value_or(r->odd)) iv::fit(s, b);
            const iv::Item* like = nullptr; for (auto& x : l->items) if (iv::extension(x.name) == "wtd" && (!like || iv::lower(x.archive).find("weapons.img") != std::string::npos)) { like = &x; if (iv::lower(x.archive).find("weapons.img") != std::string::npos) break; } r->made = iv::replaceModel(i.load(), part.at, s, like ? like->load() : iv::Data{}, [&](const std::string& n) { return old->model.model.textures.count(n) > 0; }, rgba);
            auto f = fs::temp_directory_path() / ("WinIV-model-" + std::to_string(GetCurrentProcessId())); fs::create_directories(f); f /= iv::path(safeName(fs::path(iv::path(i.name)).filename().string())); iv::writeAll(f, r->made.data); auto x = i; x.entry = {}; x.loose = f; look = reader(*l, x); std::error_code e; fs::remove(f, e); if (look->what != What::scene || q >= look->model.model.parts.size()) throw iv::Problem("The new model couldn't be read again."); auto& n = look->model.model.parts[q]; look->model.first = n.first; look->model.count = n.count;
        } catch (const std::exception& e) { r->wrong = e.what(); look.reset(); }
        return [this, c, r, look] { c->working = false; c->odd = r->odd; c->made = std::move(r->made); c->wrong = r->wrong; c->look = look; if (coming == c) gpu->forgetScene(); }; });
}
void App::modelView(Box a, float bx, float by) {
    auto& c = *coming; if (c.look && !c.working) { gpu->scene(c.look->model, a, camera); Hit m; m.b = a; m.drag = [this](float dx, float dy, float, float) { camera.turn -= dx * 0.01f; camera.tilt = std::clamp(camera.tilt + dy * 0.01f, -1.5f, 1.5f); }; m.wheel = [this](float n) { camera.zoom = std::clamp(camera.zoom * std::pow(0.88f, n), 0.08f, 6.0f); }; m.twice = [this] { camera = {}; }; hits.push_back(m); } else { gpu->fill(a, look::panel); if (c.working) dots(a.x + 20, a.y + a.h / 2, std::max(60.0f, a.w - 40)); else gpu->text(wide(c.wrong), {a.x + 20, a.y + 20, a.w - 40, a.h - 40}, 16, 0xFF8A5C, 1, 400, 0, true); }
    std::wstring d = L"How it will look. Pieces whose material has an old texture's name keep it; the others bring their own picture. What the game bumps into stays as it was."; if (c.look) { auto count = [](const Scene& s, size_t from, size_t n) { size_t t = 0; for (size_t k = from; k < std::min(s.model.meshes.size(), from + n); k++) t += s.model.meshes[k].indices.size() / 3; return t; }; auto& old = content->model.model.parts[c.part]; d = number(count(c.look->model, c.look->model.first, c.look->model.count)) + L" triangles, was " + number(count(content->model, old.first, old.count)); for (size_t k = 0; k < c.made.notes.size() && k < 4; k++) d += L"   " + wide(c.made.notes[k]); gpu->text(d, {a.x, a.y - 28, a.w, 20}, 13, 0xFFFFFF, look::dim); d = L"Pieces whose material has an old texture's name keep it; the others bring their own picture. What the game bumps into stays as it was."; } float y = a.y + a.h + 12, x = a.x;
    auto toggle = [&](const std::wstring& s, bool on, Act go) { box(x, y + 1, on); float k = gpu->width(s, 13); gpu->text(s, {x + 26, y, k + 6, 20}, 13); tap({x, y - 4, k + 32, 28}, go); x += k + 56; }; toggle(L"Z is up in this file", c.zUp, [this] { if (coming->working) return; coming->zUp = !coming->zUp; tryModel(); }); bool on = c.fit.value_or(c.odd); toggle(L"as big as the old one", on, [this, on] { if (coming->working) return; coming->fit = !on; tryModel(); }); gpu->text(d, {x, y - 6, a.x + a.w - x, 34}, 11, 0xFFFFFF, look::dim, 400, 0, true);
    if (c.look && !c.working) bx = button(L"put it in the game", bx, by, [this] { auto k = coming; if (!quiet() || !mayChange()) return; auto w = writeOf(subject, k->made.data); write(iv::text(k->from.filename()) + " in " + subject.name, {w}); }) + 8; button(L"cancel", bx, by, [this] { coming.reset(); camera = {}; gpu->forgetScene(); }, look::grey);
}

// Paint --------------------------------------------------------------------------------
void App::startPaint() {
    auto& s = content->model; std::map<std::string, iv::Easel::Canvas> on; for (auto& [n, p] : s.pictures) on[n] = {p.width, p.height, &p.rgba}; bool car = iv::lower(subject.archive).find("vehicles") != std::string::npos; auto own = iv::stem(subject.name); auto& t = s.model.textures;
    // On cars only pictures of their own can be painted: glass, seats and trim are shared by all of them.
    paint = std::make_shared<Painting>(Painting{iv::Easel(s.model, s.first, s.count, std::move(on), [&](const iv::Mesh& m) { if (!car) return false; auto d = m.material.textures.find(iv::Material::diffuse); auto q = d == m.material.textures.end() ? t.end() : t.find(d->second); return q == t.end() || (!q->second.home.second.empty() && iv::lower(iv::stem(q->second.home.second)) != iv::lower(own)); }), L""}); notice.clear();
}
void App::paintView(Box v) {
    using Tool = iv::Easel::Tool; auto& e = paint->easel; gpu->text(L"paint on " + wide(iv::stem(subject.name)), {v.x, v.y - 8, v.w, 40}, 26, 0xFFFFFF, 1, 300); Box a{v.x, v.y + 40, v.w, v.h - 40 - 126}; for (auto& [n, r] : e.fresh()) gpu->repaint(content->model, n, r); gpu->scene(content->model, a, camera);
    auto sight = [this, a] { return iv::Sight(content->model.model.low, content->model.model.high, camera, a.w / a.h); }; auto guard = paint; Hit m; m.b = a;
    m.press = [this, a, sight, guard] { if (guard != paint) return; if (guard->easel.tool == Tool::sticker && guard->easel.sticker.dots.empty()) { notice = L"Choose a picture for the sticker first"; return; } stroke = guard->easel.grab(sight(), (mx - a.x) / a.w, (my - a.y) / a.h); if (guard->easel.missed) notice = L"This part shares its picture with other cars, so it can't be painted here"; }; m.release = [this, guard] { guard->easel.finish(); stroke = false; };
    m.drag = [this, a, sight, guard](float dx, float dy, float x, float y) { if (stroke) guard->easel.carry(sight(), (x - a.x) / a.w, (y - a.y) / a.h); else { camera.turn -= dx * 0.01f; camera.tilt = std::clamp(camera.tilt + dy * 0.01f, -1.5f, 1.5f); } }; m.wheel = [this](float n) { camera.zoom = std::clamp(camera.zoom * std::pow(0.88f, n), 0.08f, 6.0f); }; hits.push_back(m);
    float x = v.x, y = a.y + a.h + 10; for (auto [t, n] : {std::pair{Tool::brush, L"brush"}, {Tool::sticker, L"sticker"}, {Tool::eraser, L"eraser"}, {Tool::dropper, L"pick a colour"}, {Tool::turn, L"turn"}}) x = button(n, x, y, [this, t = t] { paint->easel.tool = t; if (t == Tool::sticker && paint->easel.sticker.dots.empty()) pickSticker(); }, e.tool == t ? look::cobalt : look::grey) + 6; x += 10; box(x, y + 7, e.mirror); gpu->text(L"both sides", {x + 26, y, 90, 32}, 13); tap({x, y, 110, 32}, [this] { paint->easel.mirror = !paint->easel.mirror; });
    x = v.x; y += 42; if (e.tool == Tool::sticker) { x = button(paint->sticker.empty() ? L"choose a picture" : paint->sticker, x, y, [this] { pickSticker(); }, look::magenta) + 14; gpu->text(L"turn", {x, y, 36, 32}, 12, 0xFFFFFF, look::dim); slider({x + 38, y, 90, 32}, e.turned / 6.2831853f + 0.5f, [this](float k) { paint->easel.turned = (k - 0.5f) * 6.2831853f; }); x += 150; }
    else if (e.tool != Tool::turn && e.tool != Tool::eraser) { for (uint32_t c : {0x0D0D0Fu, 0xF2F2F2u, 0xD91414u, 0xF2800Du, 0xFAD91Au, 0x1A9926u, 0x0D99D9u, 0x0D33D9u, 0x801ACCu, 0xE61A80u}) { Box b{x, y + 5, 22, 22}; gpu->fill(b, c); iv::Vec3 q{float(c >> 16) / 255, float(c >> 8 & 255) / 255, float(c & 255) / 255}; if (iv::length(q - e.color) < 0.01f || over(b)) gpu->frame(b, 0xFFFFFF, 1, 2); tap(b, [this, q] { paint->easel.color = q; paint->easel.tool = Tool::brush; }); x += 27; } auto byte = [](float f) { return uint32_t(std::clamp(f, 0.f, 1.f) * 255 + 0.5f); }; Box now{x + 4, y + 3, 26, 26}; gpu->fill(now, byte(e.color.x) << 16 | byte(e.color.y) << 8 | byte(e.color.z)); gpu->frame(now, 0xFFFFFF, 0.6f, 1); x = button(L"more", x + 38, y, [this] { static COLORREF mine[16]; auto& q = paint->easel.color; CHOOSECOLORW c{sizeof c}; c.hwndOwner = hwnd; c.rgbResult = RGB(int(q.x * 255 + 0.5f), int(q.y * 255 + 0.5f), int(q.z * 255 + 0.5f)); c.lpCustColors = mine; c.Flags = CC_FULLOPEN | CC_RGBINIT; if (ChooseColorW(&c)) q = {float(GetRValue(c.rgbResult)) / 255, float(GetGValue(c.rgbResult)) / 255, float(GetBValue(c.rgbResult)) / 255}; }, look::grey) + 14; }
    auto lo = content->model.model.low, hi = content->model.model.high; float whole = std::max(0.01f, iv::length(hi - lo) / 2); float from = x; auto knob = [&](const wchar_t* n, float value, std::function<void(float)> set) { float k = gpu->width(n, 12) + 8, wide = std::clamp((v.x + v.w - from - 130) / 3 - 14, 24.f, 90.f); gpu->text(n, {x, y, k, 32}, 12, 0xFFFFFF, look::dim); slider({x + k, y, wide, 32}, value, set); x += k + wide + 14; }; if (e.tool != Tool::turn) { knob(L"size", std::sqrt(e.size / whole), [this, whole](float k) { paint->easel.size = std::max(0.004f, k * k) * whole; }); knob(L"strength", e.strength, [this](float k) { paint->easel.strength = std::max(0.03f, k); }); if (e.tool != Tool::sticker) knob(L"soft", e.soft, [this](float k) { paint->easel.soft = k; }); }
    y = v.y + v.h - 32; x = v.x; bool any = e.canUndo(); if (any) x = button(L"put it in the game", x, y, [this] { savePaint(); }, look::orange) + 8; if (any) x = button(L"undo", x, y, [this] { paint->easel.undo(); }, look::grey) + 8; x = button(any ? L"throw away" : L"back", x, y, [this] { if (leave()) open(item); }, look::grey) + 14; gpu->text(L"Drag on it to paint, beside it to turn. A picture used in several places changes in all of them.", {x, y, v.x + v.w - x, 32}, 11, 0xFFFFFF, look::dim, 400, 0, true);
}
void App::pickSticker() { auto p = pickFiles(L"Choose a picture. See-through parts stay see-through.", false); if (p.empty()) return; try { paint->easel.sticker = rgba(p[0]); paint->sticker = p[0].filename().wstring(); } catch (const std::exception& e) { notice = wide(e.what()); } }
void App::savePaint() {
    if (!quiet() || !mayChange()) return; auto n = paint->easel.changed(); if (n.empty()) { notice = L"Nothing is painted yet"; return; } struct Job { iv::Item file; std::string name; iv::Rgba dots; }; std::vector<Job> jobs;
    for (auto& k : n) { auto& t = content->model.model.textures.at(k); auto& p = content->model.pictures.at(k); auto home = subject; if (!t.home.second.empty()) { auto i = std::find_if(lib->items.begin(), lib->items.end(), [&](auto& x) { return x.archive == t.home.first && x.name == t.home.second; }); if (i == lib->items.end()) { notice = L"The file with " + wide(k) + L" couldn't be found"; return; } home = *i; } jobs.push_back({home, k, {p.width, p.height, p.rgba}}); }
    auto title = "paint on " + iv::stem(subject.name); paint.reset(); change(L"putting your paint in", [jobs, title](iv::Workshop& s) { std::map<std::string, iv::Write> w; for (auto& j : jobs) { auto id = j.file.archive + "/" + j.file.name; auto i = w.find(id); if (i == w.end()) i = w.emplace(id, writeOf(j.file, j.file.load())).first; i->second.data = iv::replaceTexture(*i->second.data, j.name, j.dots); } std::vector<iv::Write> l; for (auto& [k, x] : w) l.push_back(x); s.apply(title, l, false); return std::wstring(L"your paint is in the game"); });
}
