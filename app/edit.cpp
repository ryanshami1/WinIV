// WinIV: changing pictures, game text and text files.
#include "app.h"
#include "../src/edit.h"
#include <wincodec.h>
#include <uxtheme.h>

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
bool App::leave() { if (!content || !content->changed) return true; if (!sure(L"Leave without saving?", L"You changed " + number(content->changed) + (content->changed == 1 ? L" line" : L" lines") + L" of " + wide(subject.name) + L". They aren't in the game yet.", L"Leave")) return false; content->changed = 0; return true; }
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
