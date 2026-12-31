#include "core.h"
#include <algorithm>
#include <atomic>
#include <fstream>
#include <mutex>
#include <thread>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace iv {

// MARK: small things

std::string Blob::str(size_t at, size_t most) const {
    std::string s;
    for (size_t i = at; i < bytes.size() && i - at < most && bytes[i]; i++) s.push_back(char(bytes[i]));
    return s;
}
Data Blob::slice(size_t at, size_t n) const {
    if (at >= bytes.size()) return {};
    n = std::min(n, bytes.size() - at);
    return Data(bytes.begin() + ptrdiff_t(at), bytes.begin() + ptrdiff_t(at + n));
}
std::string lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }
uint32_t joaat(const std::string& s) {
    uint32_t h = 0;
    for (char c : lower(s)) { h += uint8_t(c == '\\' ? '/' : c); h += h << 10; h ^= h >> 6; }
    h += h << 3; h ^= h >> 11; return h + (h << 15);
}
std::string extension(const std::string& s) { auto d = s.find_last_of("./"); return d == std::string::npos || s[d] == '/' ? "" : lower(s.substr(d + 1)); }
std::string stem(const std::string& s) { auto d = s.find_last_of("./"); return d == std::string::npos || s[d] == '/' ? s : s.substr(0, d); }
std::string text(const fs::path& p) { auto s = p.generic_u8string(); return std::string(s.begin(), s.end()); }
fs::path path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }

static bool starts(const std::string& s, const char* with) { return s.rfind(with, 0) == 0; }
static bool ends(const std::string& s, const std::string& with) { return s.size() >= with.size() && s.compare(s.size() - with.size(), with.size(), with) == 0; }
/// Runs the same work for many numbers on all cores.
// MARK: AES-256, only the way back, one block at a time

namespace {
struct Boxes {
    uint8_t s[256], inv[256]; uint32_t t[4][256];
    static uint8_t twice(uint8_t x) { return uint8_t(x << 1 ^ (x & 0x80 ? 0x1b : 0)); }
    Boxes() {
        uint8_t p = 1, q = 1; // q is always one divided by p
        do {
            p = uint8_t(p ^ twice(p));
            q ^= uint8_t(q << 1); q ^= uint8_t(q << 2); q ^= uint8_t(q << 4); if (q & 0x80) q ^= 9;
            auto r = [&](int n) { return uint8_t(q << n | q >> (8 - n)); };
            s[p] = uint8_t(q ^ r(1) ^ r(2) ^ r(3) ^ r(4) ^ 0x63);
        } while (p != 1);
        s[0] = 0x63;
        for (int i = 0; i < 256; i++) inv[s[i]] = uint8_t(i);
        for (int i = 0; i < 256; i++) {
            uint8_t a = inv[i], b = twice(a), c = twice(b), d = twice(c);
            uint32_t w = uint32_t(d ^ c ^ b) | uint32_t(d ^ a) << 8 | uint32_t(d ^ c ^ a) << 16 | uint32_t(d ^ b ^ a) << 24;
            for (int k = 0; k < 4; k++) { t[k][i] = w; w = w << 8 | w >> 24; }
        }
    }
};
const Boxes box;

void expand(const uint8_t* k, uint32_t* w, uint32_t* forth = nullptr) {
    std::memcpy(w, k, 32); uint8_t rc = 1;
    auto sub = [](uint32_t x) { return uint32_t(box.s[x & 255]) | uint32_t(box.s[x >> 8 & 255]) << 8 | uint32_t(box.s[x >> 16 & 255]) << 16 | uint32_t(box.s[x >> 24]) << 24; };
    for (int i = 8; i < 60; i++) {
        uint32_t x = w[i - 1];
        if (i % 8 == 0) { x = sub(x >> 8 | x << 24) ^ rc; rc = Boxes::twice(rc); } else if (i % 8 == 4) x = sub(x);
        w[i] = w[i - 8] ^ x;
    }
    if (forth) std::memcpy(forth, w, 240);
    // Turned round once, so that every round of the way back is only table lookups.
    for (int i = 4; i < 56; i++) { uint32_t x = w[i]; w[i] = box.t[0][box.s[x & 255]] ^ box.t[1][box.s[x >> 8 & 255]] ^ box.t[2][box.s[x >> 16 & 255]] ^ box.t[3][box.s[x >> 24]]; }
}
void back(const uint32_t* w, uint8_t* b) {
    uint32_t a[4], n[4]; std::memcpy(a, b, 16);
    for (int i = 0; i < 4; i++) a[i] ^= w[56 + i];
    for (int r = 13; r > 0; r--) {
        for (int i = 0; i < 4; i++) n[i] = box.t[0][a[i] & 255] ^ box.t[1][a[(i + 3) & 3] >> 8 & 255] ^ box.t[2][a[(i + 2) & 3] >> 16 & 255] ^ box.t[3][a[(i + 1) & 3] >> 24] ^ w[r * 4 + i];
        std::memcpy(a, n, 16);
    }
    for (int i = 0; i < 4; i++) n[i] = (uint32_t(box.inv[a[i] & 255]) | uint32_t(box.inv[a[(i + 3) & 3] >> 8 & 255]) << 8 | uint32_t(box.inv[a[(i + 2) & 3] >> 16 & 255]) << 16 | uint32_t(box.inv[a[(i + 1) & 3] >> 24]) << 24) ^ w[i];
    std::memcpy(b, n, 16);
}
void ahead(const uint32_t* w, uint8_t* b) {
    uint32_t a[4]; std::memcpy(a, b, 16); for (int i = 0; i < 4; i++) a[i] ^= w[i];
    for (int r = 1; r < 15; r++) { uint8_t s[16], n[16]; std::memcpy(s, a, 16); for (int c = 0; c < 4; c++) for (int k = 0; k < 4; k++) n[4 * c + k] = box.s[s[4 * ((c + k) & 3) + k]];
        if (r < 14) for (int c = 0; c < 4; c++) { uint8_t* q = n + 4 * c; uint8_t all = uint8_t(q[0] ^ q[1] ^ q[2] ^ q[3]), f = q[0]; for (int k = 0; k < 4; k++) q[k] = uint8_t(q[k] ^ all ^ Boxes::twice(uint8_t(q[k] ^ (k < 3 ? q[k + 1] : f)))); }
        std::memcpy(a, n, 16); for (int i = 0; i < 4; i++) a[i] ^= w[4 * r + i]; }
    std::memcpy(b, a, 16);
}
constexpr uint32_t imgMagic = 0xA94E2A52;
}

Key::Key(const uint8_t* k) { expand(k, round.data(), forth.data()); }
void Key::encrypt(Data& d) const { for (size_t i = 0; i + 16 <= d.size(); i += 16) for (int n = 0; n < 16; n++) ahead(forth.data(), d.data() + i); }
void Key::decrypt(Data& d) const { for (size_t i = 0; i + 16 <= d.size(); i += 16) for (int n = 0; n < 16; n++) back(round.data(), d.data() + i); }

/// Tries every aligned piece of 32 bytes of the program on the start of an archive whose first bytes are known.
Key Key::find(const fs::path& exe, const fs::path& sample, uint64_t& memo) {
    Data head = ReadFile(sample).read(0, 16), all;
    if (head.size() != 16) throw Problem("Can't read " + text(sample.filename()) + ".");
    { std::error_code e; auto n = fs::file_size(exe, e); if (!e) all = ReadFile(exe).read(0, size_t(n)); }
    if (all.size() < 64) throw Problem("Can't read GTAIV.exe.");
    auto fits = [&](size_t at) { uint32_t w[60], first; uint8_t x[16]; expand(all.data() + at, w); std::memcpy(x, head.data(), 16); for (int n = 0; n < 16; n++) back(w, x); std::memcpy(&first, x, 4); return first == imgMagic; };
    if (memo && memo + 32 <= all.size() && fits(size_t(memo))) return Key(all.data() + memo);
    std::atomic<size_t> found{0}; const size_t piece = 1 << 16, last = all.size() - 32;
    together(last / piece + 1, [&](size_t k) { for (size_t o = k * piece; o < (k + 1) * piece && o <= last && !found; o += 4) if (fits(o)) { found = o; return; } });
    if (!found) throw Problem("No archive key was found in GTAIV.exe. This version of the game may not be supported.");
    memo = found; return Key(all.data() + found);
}

// MARK: files

#ifdef _WIN32
ReadFile::ReadFile(const fs::path& p) {
    handle = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) throw Problem("Can't open " + text(p.filename()) + ".");
}
ReadFile::~ReadFile() { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }
Data ReadFile::read(uint64_t at, size_t n) const {
    if (!n || n >= size_t(1) << 30) return {};
    Data d(n); OVERLAPPED o{}; o.Offset = DWORD(at); o.OffsetHigh = DWORD(at >> 32); DWORD got = 0;
    if (!::ReadFile(handle, d.data(), DWORD(n), &got, &o)) got = 0;
    d.resize(got); return d;
}
#else
ReadFile::ReadFile(const fs::path& p) { fd = ::open(p.c_str(), O_RDONLY); if (fd < 0) throw Problem("Can't open " + text(p.filename()) + "."); }
ReadFile::~ReadFile() { if (fd >= 0) ::close(fd); }
Data ReadFile::read(uint64_t at, size_t n) const {
    if (!n || n >= size_t(1) << 30) return {};
    Data d(n); auto got = ::pread(fd, d.data(), n, off_t(at)); d.resize(got > 0 ? size_t(got) : 0); return d;
}
#endif

Table openImg(const fs::path& p, const Key& key) {
    auto f = std::make_shared<ReadFile>(p); Data h = f->read(0, 20); if (h.empty()) return {}; if (h.size() != 20) throw Problem(text(p.filename()) + " is cut off.");
    uint32_t m; std::memcpy(&m, h.data(), 4); bool locked = m != imgMagic; if (locked) key.decrypt(h);
    Blob b(std::move(h)); if (b.u32(0) != imgMagic) throw Problem(text(p.filename()) + " isn't an IMG archive.");
    size_t n = b.u32(8); Data raw = f->read(20, b.u32(12)); if (locked) key.decrypt(raw);
    Blob t(std::move(raw)); Table out; size_t s = n * 16; if (s > t.size()) throw Problem(text(p.filename()) + " is cut off.");
    for (size_t i = 0; i < n; i++) {
        std::string name = t.str(s); s += name.size() + 1;
        size_t size = size_t(t.u16(i * 16 + 12)) * 2048, spare = t.u16(i * 16 + 14) & 0x7FF;
        out[lower(name)] = Entry{f, uint64_t(t.u32(i * 16 + 8)) * 2048, size > spare ? size - spare : 0};
    }
    return out;
}
Table openRpf(const fs::path& p, const Key& key) {
    auto f = std::make_shared<ReadFile>(p); Blob h(f->read(0, 20));
    bool named = h.u32(0) == 0x32465052; if (!named && h.u32(0) != 0x33465052) throw Problem(text(p.filename()) + " isn't an RPF archive.");
    Data raw = f->read(0x800, h.u32(4)); if (h.u32(16)) key.decrypt(raw);
    Blob t(std::move(raw)); size_t n = h.u32(8); Table out; if (n * 16 > t.size()) throw Problem(text(p.filename()) + " is cut off.");
    for (size_t i = 0; i < n; i++) {
        uint32_t a = t.u32(i * 16), size = t.u32(i * 16 + 4), at = t.u32(i * 16 + 8), flags = t.u32(i * 16 + 12);
        if (at & 0x80000000) continue;                       // a folder
        bool resource = named && flags & 0xC0000000;         // these keep their type in the lowest byte
        out[named ? lower(t.str(n * 16 + a)) : "#" + std::to_string(a)] = Entry{f, resource ? at & 0x7FFFFF00 : at, size};
    }
    return out;
}

// MARK: deflate

namespace {
struct Codes {
    uint16_t count[16]{}, symbol[288]{};
    void make(const uint8_t* len, int n) {
        std::memset(count, 0, sizeof count); for (int i = 0; i < n; i++) count[len[i]]++;
        count[0] = 0; uint16_t at[16]{}; for (int i = 1; i < 15; i++) at[i + 1] = uint16_t(at[i] + count[i]);
        for (int i = 0; i < n; i++) if (len[i]) symbol[at[len[i]]++] = uint16_t(i);
    }
};
struct Bits {
    const uint8_t* in; size_t n, at = 0; uint32_t held = 0; int have = 0; bool dry = false;
    int one() { if (!have) { if (at >= n) { dry = true; return 0; } held = in[at++]; have = 8; } int b = held & 1; held >>= 1; have--; return b; }
    int get(int k) { int v = 0; for (int i = 0; i < k; i++) v |= one() << i; return v; }
    int symbol(const Codes& c) { int code = 0, first = 0, at0 = 0; for (int l = 1; l < 16; l++) { code |= one(); int k = c.count[l]; if (code - k < first) return c.symbol[at0 + code - first]; at0 += k; first = (first + k) << 1; code <<= 1; if (dry) return -1; } return -1; }
};
}
size_t inflate(const uint8_t* in, size_t n, uint8_t* out, size_t room) {
    static const uint16_t lbase[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258}, lmore[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const uint16_t dbase[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577}, dmore[] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    Bits b{in, n}; size_t o = 0; bool last = false;
    while (!last && !b.dry && o < room) {
        last = b.one(); int way = b.get(2);
        if (way == 0) {
            b.have = 0; if (b.at + 4 > n) break;
            size_t k = size_t(in[b.at] | in[b.at + 1] << 8); b.at += 4; k = std::min({k, n - b.at, room - o});
            std::memcpy(out + o, in + b.at, k); o += k; b.at += k; continue;
        }
        if (way == 3) break;
        Codes lit, dist; uint8_t len[320]{};
        if (way == 1) {
            for (int i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            lit.make(len, 288); for (int i = 0; i < 30; i++) len[i] = 5; dist.make(len, 30);
        } else {
            static const uint8_t order[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
            int nl = b.get(5) + 257, nd = b.get(5) + 1, nc = b.get(4) + 4; if (nl > 286 || nd > 30) break;
            for (int i = 0; i < nc; i++) len[order[i]] = uint8_t(b.get(3));
            Codes c; c.make(len, 19); std::memset(len, 0, sizeof len); int i = 0;
            while (i < nl + nd) {
                int s = b.symbol(c); if (s < 0) return o;
                if (s < 16) { len[i++] = uint8_t(s); continue; }
                uint8_t v = 0; int k; if (s == 16) { if (!i) return o; v = len[i - 1]; k = 3 + b.get(2); } else k = s == 17 ? 3 + b.get(3) : 11 + b.get(7);
                if (i + k > nl + nd) return o; while (k--) len[i++] = v;
            }
            lit.make(len, nl); dist.make(len + nl, nd);
        }
        for (;;) {
            int s = b.symbol(lit); if (s < 0) return o; if (s == 256) break;
            if (s < 256) { if (o >= room) return o; out[o++] = uint8_t(s); continue; }
            s -= 257; if (s >= 29) return o; size_t l = size_t(lbase[s] + b.get(lmore[s]));
            int d = b.symbol(dist); if (d < 0 || d >= 30) return o; size_t gap = size_t(dbase[d] + b.get(dmore[d]));
            if (gap > o) return o; l = std::min(l, room - o); for (; l; l--, o++) out[o] = out[o - gap];
        }
    }
    return o;
}

// MARK: resources

std::shared_ptr<Resource> Resource::open(const Data& d) {
    if (d.size() < 15 || std::memcmp(d.data(), "RSC\x05", 4)) return nullptr;
    auto r = std::make_shared<Resource>(); uint32_t f; std::memcpy(&r->type, d.data() + 4, 4); std::memcpy(&f, d.data() + 8, 4);
    size_t vs = size_t(f & 0x7FF) << ((f >> 11 & 0xF) + 8), ps = size_t(f >> 15 & 0x7FF) << ((f >> 26 & 0xF) + 8);
    Data all(vs + ps); if (!inflate(d.data() + 14, d.size() - 14, all.data(), all.size())) return nullptr;
    r->p = Blob(Data(all.begin() + ptrdiff_t(vs), all.end())); all.resize(vs); r->v = Blob(std::move(all)); return r;
}
std::optional<size_t> Resource::ptr(size_t at) const { uint32_t x = v.u32(at); if (x >> 28 == 5 && (x & 0xFFFFFFF) < v.size()) return x & 0xFFFFFFF; return {}; }
std::optional<size_t> Resource::phys(size_t at) const { uint32_t x = v.u32(at); if (x >> 28 == 6 && (x & 0xFFFFFFF) < p.size()) return x & 0xFFFFFFF; return {}; }
std::vector<size_t> Resource::list(size_t at) const { std::vector<size_t> out; if (auto a = ptr(at)) for (size_t i = 0; i < v.u16(at + 4); i++) if (auto q = ptr(*a + 4 * i)) out.push_back(*q); return out; }
std::string Resource::str(size_t at) const { auto a = ptr(at); return a ? v.str(*a) : ""; }
std::vector<std::pair<uint32_t, size_t>> Resource::dictionary() const {
    std::vector<std::pair<uint32_t, size_t>> out; auto k = ptr(16), a = ptr(24); if (!k || !a) return out;
    for (size_t i = 0; i < v.u16(20); i++) if (auto q = ptr(*a + 4 * i)) out.push_back({v.u32(*k + 4 * i), *q});
    return out;
}

// MARK: the game

const char* title(Kind k) { static const char* t[] = {"models", "textures", "animations", "audio", "scene files", "scripts", "collision", "text", "other"}; return t[int(k)]; }
Kind kindOf(const std::string& name) {
    static const std::map<std::string, Kind> k = {{"wdr", Kind::model}, {"wdd", Kind::model}, {"wft", Kind::model}, {"wtd", Kind::texture}, {"wad", Kind::animation}, {"cut", Kind::cutscene}, {"sco", Kind::script}, {"wbn", Kind::collision}, {"wbd", Kind::collision},
        {"gxt", Kind::text}, {"txt", Kind::text}, {"dat", Kind::text}, {"ide", Kind::text}, {"ipl", Kind::text}, {"xml", Kind::text}, {"csv", Kind::text}, {"ini", Kind::text}, {"cfg", Kind::text}, {"fxl", Kind::text}, {"cmb", Kind::text}, {"sps", Kind::text}, {"meta", Kind::text}, {"srl", Kind::text}, {"ped", Kind::text}};
    auto i = k.find(extension(name)); return i == k.end() ? Kind::other : i->second;
}
std::string episodeOf(const std::string& p) { std::string l = lower(p.substr(0, 13)); if (starts(l, "update/")) l.erase(0, 7); l = l.substr(0, 6); return starts(l, "tlad/") ? "TLAD/" : l == "tbogt/" ? "TBoGT/" : ""; }

Data Item::load() const {
    if (entry) return entry->load();
    try { std::error_code e; auto n = fs::file_size(loose, e); return e ? Data{} : ReadFile(loose).read(0, size_t(n)); } catch (const Problem&) { return {}; }
}
bool Library::looksRight(const fs::path& p) { std::error_code e; return fs::exists(p / "GTAIV.exe", e) && fs::exists(p / "pc/anim/cuts.img", e); }
std::optional<fs::path> Library::locate(const fs::path& p) { if (looksRight(p)) return p; if (looksRight(p / "GTAIV")) return p / "GTAIV"; return {}; }

Library::Library(const fs::path& where, uint64_t& memo) {
    auto r = locate(where); if (!r) throw Problem("That folder doesn't have GTAIV.exe and pc/anim/cuts.img in it."); root = *r;
    Key key = Key::find(root / "GTAIV.exe", root / "pc/anim/cuts.img", memo); this->key = std::make_shared<Key>(key);
    std::vector<std::string> packed; std::vector<std::pair<std::string, size_t>> plain; std::error_code e;
    for (fs::recursive_directory_iterator i(root, fs::directory_options::skip_permission_denied, e), z; i != z; i.increment(e)) {
        if (e) break; std::error_code q; if (i->is_symlink(q) || !i->is_regular_file(q)) continue;
        std::string p = text(i->path().lexically_relative(root)), l = lower(p); if (starts(l, ".maciv-") || starts(l, ".winiv-")) continue;
        if (ends(l, ".img") || ends(l, ".rpf")) packed.push_back(p); else plain.push_back({p, size_t(i->file_size(q))});
    }
    std::sort(packed.begin(), packed.end()); std::sort(plain.begin(), plain.end());
    std::vector<Table> tables(packed.size()); std::vector<char> wrong(packed.size());
    together(packed.size(), [&](size_t i) { try { auto p = root / path(packed[i]); tables[i] = ends(lower(packed[i]), ".rpf") ? openRpf(p, key) : openImg(p, key); } catch (const std::exception&) { wrong[i] = 1; } });
    archives.push_back({loose, 0, plain.size()});
    for (auto& [p, s] : plain) { auto n = lower(p.substr(p.find_last_of('/') + 1)); items.push_back({p, n, loose, s, kindOf(n), episodeOf(p), {}, root / path(p)}); }
    for (size_t i = 0; i < packed.size(); i++) {
        if (tables[i].empty()) { /* some archives have nothing in them */ if (wrong[i]) problems.push_back(packed[i]); continue; }
        std::string l = lower(packed[i]); bool sound = ends(l, ".rpf") && l.find("audio") != std::string::npos, img = ends(l, ".img");
        archives.push_back({packed[i], items.size(), tables[i].size()});
        for (auto& [n, f] : tables[i]) {
            std::string shown = n; if (n[0] == '#') { char b[16]; std::snprintf(b, sizeof b, "%08x", unsigned(std::stoul(n.substr(1)))); shown = b; }
            if (starts(l, "update/")) over.push_back({l.substr(7), items.size()}); else if (img) home.emplace(episodeOf(packed[i]) + n, items.size());
            items.push_back({shown, shown, packed[i], f.size, sound ? Kind::audio : kindOf(n), episodeOf(packed[i]), f, {}});
        }
    }
    for (size_t i = 0; i < plain.size(); i++) if (auto n = lower(items[i].name); starts(n, "update/")) { n.erase(0, 7); updated.insert(n); auto cut = n.find(".img/"); if (cut == n.npos) cut = n.find(".rpf/"); if (cut != n.npos) over.push_back({n.substr(0, cut + 4), i}); }
    for (auto& o : over) if (ends(o.archive, ".img")) home[items[o.item].episode + lower(items[o.item].file)] = o.item;
    for (const char* f : {"common/data/vehicles.ide", "TLAD/common/data/vehicles.ide", "TBoGT/common/data/vehicles.ide"}) {
        std::ifstream in(root / path(live(f))); std::string l; bool on = false;
        while (std::getline(in, l)) {
            l = lower(l); std::string t; for (char c : l) if (!std::isspace(uint8_t(c))) t.push_back(c);
            if (t == "txdp") on = true; else if (t == "end") on = false; else if (auto c = t.find(','); on && c != std::string::npos && t.find(',', c + 1) == std::string::npos) parents[t.substr(0, c)] = t.substr(c + 1);
        }
    }
}
bool Library::is(const Item& i, const std::string& p) const { if (i.entry) return false; auto n = lower(i.name), w = lower(p); return updated.count(w) ? n == "update/" + w : n == w; }
std::string Library::live(const std::string& p) const { if (!updated.count(lower(p))) return p; for (auto& i : items) if (is(i, p)) return i.name; return p; }
const Item* Library::find(const std::string& name, const std::string& ep) const {
    for (const std::string& e : {ep, std::string(), std::string("TLAD/"), std::string("TBoGT/")}) if (auto i = home.find(e + lower(name)); i != home.end()) return &items[i->second];
    return nullptr;
}
} // namespace iv
