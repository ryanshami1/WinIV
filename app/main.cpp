// WinIV: where it starts, and the pictures the build machine takes of every page.
#include "app.h"

/// Pictures of every page with made-up things, for the build machine, which has no game.
static int shots(const fs::path& to) {
    fs::create_directories(to); App a; a.direct = a.calm = true; a.gpu = std::make_unique<Gpu>(true); a.gpu->offscreen(1280, 800); auto shoot = [&](const char* n) { a.draw(); a.gpu->savePng(to / n); }; shoot("1-setup.png");
    auto l = std::make_shared<iv::Library>(); l->root = L"C:\\Games\\Grand Theft Auto IV\\GTAIV"; auto t = to / "sample.txt"; { std::ofstream o(t); for (int i = 0; i < 300; i++) o << "line " << i << ", a made-up file to try the text page\n"; }
    const std::pair<const char*, iv::Kind> made[] = {{"cube.wdr", iv::Kind::model}, {"checks.wtd", iv::Kind::texture}, {"sample.txt", iv::Kind::text}, {"walk.wad", iv::Kind::animation}, {"start.sco", iv::Kind::script}, {"music", iv::Kind::audio}, {"bank", iv::Kind::collision}};
    for (int i = 0; i < 400; i++) { auto& m = made[size_t(i) % 7]; iv::Item x; x.name = i < 7 ? m.first : std::to_string(i) + m.first; x.file = x.name; x.archive = i < 200 ? "pc/models/cdimages/sample.img" : "pc/data/maps/made up.img"; x.size = size_t(i) * 7919 + 300; x.kind = m.second; x.loose = t; l->items.push_back(x); } l->archives = {{"pc/models/cdimages/sample.img", 0, 200}, {"pc/data/maps/made up.img", 200, 200}};
    Picture checks{128, 128, iv::Data(128 * 128 * 4)}; for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++) { auto p = &checks.rgba[size_t(y * 128 + x) * 4]; bool on = (x / 16 + y / 16) % 2; p[0] = on ? 246 : 2; p[1] = on ? 80 : 164; p[2] = on ? 34 : 239; p[3] = uint8_t(255 - y); }
    a.reader = [checks](const iv::Library& b, const iv::Item& i) { auto c = std::make_shared<Content>(); if (i.kind == iv::Kind::audio) { c->what = What::sound; c->sound.rate = 32000; for (int k = 0; k < 320000; k++) { auto v = int16_t(20000 * std::sin(k * 0.05) * std::fabs(std::sin(k * 0.00003))); c->sound.samples.push_back(v); c->sound.samples.push_back(v); } return c; }
        if (i.kind == iv::Kind::collision) { c->what = What::bank; c->bank.emplace(); for (uint32_t k = 0; k < 40; k++) { iv::SoundBank::Entry e; e.hash = k * 0x1234567; e.rate = 24000; e.samples = 9000 * (k + 1); c->bank->entries.push_back(e); } return c; } if (i.kind != iv::Kind::model && i.kind != iv::Kind::texture) return readItem(b, i); if (i.kind == iv::Kind::texture) { c->what = What::pictures; c->sheet = {{"checks", checks}, {"checks again", checks}}; return c; }
        c->what = What::scene; auto q = checks; for (size_t k = 3; k < q.rgba.size(); k += 4) q.rgba[k] = 255; c->model.pictures["checks"] = q; iv::Mesh m; m.material.textures[iv::Material::diffuse] = "checks";
        for (int s = 0; s < 6; s++) { int ax = s / 2; float d = s % 2 ? 1.f : -1.f; for (int k = 0; k < 4; k++) { float v[3], n[3] = {0, 0, 0}; v[ax] = d; n[ax] = d; v[(ax + 1) % 3] = k & 1 ? 1.f : -1.f; v[(ax + 2) % 3] = k & 2 ? 1.f : -1.f; iv::Vertex p; p.at = {v[0], v[1], v[2]}; p.normal = {n[0], n[1], n[2]}; p.u = float(k & 1); p.v = float(k >> 1); m.vertices.push_back(p); } uint16_t o = uint16_t(s * 4); for (int k : {0, 1, 2, 2, 1, 3}) m.indices.push_back(uint16_t(o + k)); }
        c->model.model.meshes.push_back(m); c->model.model.low = {-1, -1, -1}; c->model.model.high = {1, 1, 1}; return c; };
    a.take(l); shoot("2-start.png"); a.go(App::Page::files); shoot("3-files.png"); a.open(0); shoot("4-model.png"); saveObj(a.content->model, to / "cube.obj"); a.open(1); shoot("5-pictures.png"); a.open(2); shoot("6-text.png"); a.open(3); shoot("7-other.png"); a.type(L'9'); shoot("8-search.png");
    a.type(27); a.open(5); shoot("a-sound.png"); a.open(6); a.chosen = 2; shoot("b-bank.png"); a.w = 960; a.h = 600; a.scale = 1.5f; a.gpu->offscreen(1440, 900); a.open(0); shoot("9-smaller window, bigger text.png");
    a.w = 1280; a.h = 800; a.scale = 1; a.gpu->offscreen(1280, 800); a.go(App::Page::mods); shoot("c-mods-empty.png");
    { // a made-up game folder, to try the whole way of a mod
        auto g = to / "game"; fs::remove_all(g); fs::create_directories(g / "common/data"); std::ofstream(g / "common/data/handling.dat") << "one\ntwo\nthree\n"; auto k = std::make_shared<iv::Library>(); k->root = g; k->key = l->key; uint8_t zero[32]{}; k->key = std::make_shared<iv::Key>(zero); iv::Item x; x.name = "common/data/handling.dat"; x.file = "handling.dat"; x.archive = iv::Library::loose; x.kind = iv::Kind::text; x.size = 14; x.loose = g / x.name; k->items = {x}; k->archives = {{iv::Library::loose, 0, 1}};
        a.take(k); a.shop = std::make_shared<iv::Workshop>(*k, to / "keep"); auto m = to / "Better handling"; fs::create_directories(m / "common/data"); std::ofstream(m / "common/data/handling.dat") << "one\n2\nthree\nfour\n"; std::ofstream(m / "common/data/extra.asi") << "MZ"; std::ofstream(m / "odd.xyz") << "?"; auto p = iv::ModPlan::read({m}, *k); a.plan = std::make_shared<iv::ModPlan>(p); a.go(App::Page::mods); shoot("d-plan.png"); if (p.count() != 2) return 6; a.plan.reset();
        a.shop->apply("Better handling", p.writes(), true); a.shop->apply("edited handling.dat", {{"", "common/data/handling.dat", iv::Data{'x', '\n'}}}, false); a.mod = a.shop->edits()[0].id; shoot("e-mods.png"); a.compare = App::Compare{a.shop->edits()[0], 1, true, {}}; for (size_t i = 0; i < 2; i++) if (a.compare->edit.parts[i].name.find("handling") != std::string::npos) a.compare->part = i; a.showPart(); shoot("f-compare.png"); a.compare.reset(); a.packing = true; a.packName = L"My mod"; for (auto& e : a.shop->edits()) a.packed.insert(e.id); shoot("g-pack.png"); a.packing = false;
        a.shop->restoreAll(); if (iv::readAll(g / "common/data/handling.dat").size() < 14 || fs::exists(g / "common/data/extra.asi")) return 7; auto zip = to / "t.zip"; iv::writeAll(zip, iv::packOiv("Zipped", "me", {{"", "common/data/handling.dat", iv::Data{'z'}}})); auto z = iv::ModPlan::read({zip}, *k); if (z.title != "Zipped" || z.count() != 1) return 8; a.shop.reset(); fs::remove_all(g); fs::remove_all(m); fs::remove_all(to / "keep"); fs::remove(zip); a.take(l); a.go(App::Page::files); }
    { // changing things: a picture from a file, a line of game text, and the window to type in
        auto made = loadPicture(to / "5-pictures.png"); if (made.width != 1280 || made.height != 800 || made.rgba[3] != 255) return 9; Picture sent{2, 1, {255, 0, 0, 255, 0, 0, 255, 128}}; writePng(to / "two.png", 2, 1, sent.rgba.data()); if (loadPicture(to / "two.png").rgba != sent.rgba) return 10; fs::remove(to / "two.png");
        iv::Words w; w.tables = {{"MAIN", {{0x1234, "Hey ~y~cousin~w~, let's go bowling", 0}, {0x5678, "Press ~INPUT_PICKUP~ to answer", 80}}}}; auto old = a.reader; auto back = to / "made.gxt"; iv::writeAll(back, w.data()); iv::Item g; g.name = "made.gxt"; g.kind = iv::Kind::text; g.loose = back; a.reader = readItem; a.show(g); a.item = 0; if (!a.content || !a.content->words) return 11; a.content->changed = 1; shoot("h-game text.png"); a.content->changed = 0; a.within = L"cousin"; shoot("i-search in text.png"); if (a.seen.size() != 1) return 12; a.reader = old; fs::remove(back);
        std::wstring s = L"one\ntwo\n"; for (int i = 0; i < 300; i++) s += L"INFERNUS\t1700.0\t2.0\t" + std::to_wstring(i) + L"\n"; TextWindow t(nullptr, L"handling.dat", s, 40, false); if (t.text() != s) return 13; ShowWindow(t.window, SW_SHOWNOACTIVATE); UpdateWindow(t.window); RECT r; GetWindowRect(t.window, &r); int x = r.right - r.left, y = r.bottom - r.top; HDC scr = GetDC(nullptr), mem = CreateCompatibleDC(scr); BITMAPINFO bi{}; bi.bmiHeader = {sizeof(BITMAPINFOHEADER), x, -y, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; void* px = nullptr; HBITMAP bm = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &px, nullptr, 0); auto was = SelectObject(mem, bm); PrintWindow(t.window, mem, 2); GdiFlush(); auto q = static_cast<uint8_t*>(px); iv::Data out(size_t(x) * size_t(y) * 4); for (size_t i = 0; i < out.size(); i += 4) { out[i] = q[i + 2]; out[i + 1] = q[i + 1]; out[i + 2] = q[i]; out[i + 3] = 255; } writePng(to / "j-typing.png", x, y, out.data()); SelectObject(mem, was); DeleteObject(bm); DeleteDC(mem); ReleaseDC(nullptr, scr);
        SendMessageW(t.edit, EM_SETSEL, 0, 3); SendMessageW(t.edit, EM_REPLACESEL, TRUE, LPARAM(L"1")); PostMessageW(t.yes, BM_CLICK, 0, 0); auto got = t.run(nullptr); if (!got || *got != L"1" + s.substr(3)) return 14; TextWindow u(nullptr, L"x", L"y", 0, true); PostMessageW(u.window, WM_CLOSE, 0, 0); if (u.run(nullptr)) return 15; }
    a.go(App::Page::files); a.open(2); if (safeName("..\\..\\x/y") != ".._.._x_y" || safeName("..") != "_" || safeName("nul") != "_nul") return 5; if (a.shown.size() != 400) return 3; a.type(L'9'); bool less = a.shown.size() < 400 && !a.shown.empty(); a.type(8); return less && a.shown.size() == 400 ? 0 : 4;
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
    case WM_DROPFILES: { auto d = reinterpret_cast<HDROP>(a); std::vector<fs::path> l; UINT n = DragQueryFileW(d, 0xFFFFFFFF, nullptr, 0); for (UINT i = 0; i < n; i++) { std::wstring s(DragQueryFileW(d, i, nullptr, 0) + 1, 0); DragQueryFileW(d, i, s.data(), UINT(s.size())); s.pop_back(); l.push_back(s); } DragFinish(d); app->readMod(l); again(); return 0; }
    case WM_APP: app->deliver(); again(); return 0;
    case WM_CLOSE: if (app->leave()) DestroyWindow(w); return 0;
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
    DragAcceptFiles(w, TRUE); ShowWindow(w, show); for (MSG m; GetMessageW(&m, nullptr, 0, 0) > 0;) { TranslateMessage(&m); DispatchMessageW(&m); }
    for (int i = 0; a.saving && i < 1200; i++) Sleep(50); ExitProcess(0);
}
