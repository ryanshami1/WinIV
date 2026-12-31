// WinIV: television.
#include "tv.h"
#include <cmath>
#include <cstring>

namespace iv {
std::shared_ptr<const FilmTables> FilmTables::open(const fs::path& root) {
    static const uint8_t mark[] = {0, 1, 8, 9, 2, 3, 10, 11, 4, 5, 12, 13, 6, 7, 14, 15, 20, 21, 28, 29}; Data b; try { b = readAll(root / "binkw32.dll"); } catch (const std::exception&) { return nullptr; } auto r = std::search(b.begin(), b.end(), std::begin(mark), std::end(mark)); size_t at = size_t(r - b.begin()); if (r == b.end() || at < 512 || at + 64 + 1024 + 8192 > b.size()) return nullptr;
    auto o = std::make_shared<FilmTables>(); for (size_t i = 0; i < 64; i++) o->scan[i] = b[at + i] & 63; for (size_t p = 0; p < 16; p++) { std::set<int> seen; for (size_t i = 0; i < 64; i++) { o->ways[p][i] = b[at + 64 + 64 * p + i] & 63; seen.insert(b[at + 64 + 64 * p + i]); } if (seen.size() != 64 || *seen.rbegin() != 63) return nullptr; }
    Blob q(b); for (size_t i = 0; i < 1024; i++) { o->intra[i] = int32_t(q.u32(at + 1088 + 4 * i) & 0x7FFFFFFF); o->inter[i] = int32_t(q.u32(at + 5184 + 4 * i) & 0x7FFFFFFF); } if (o->intra[0] != 0x10000 || o->inter[0] != 0x10000) return nullptr;
    for (size_t t = 0; t < 16; t++) { o->codes[t].fill({0, 1}); for (size_t s = 0; s < 16; s++) { unsigned l = b[at - 512 + 16 * t + s], c = b[at - 256 + 16 * t + s]; if (l < 1 || l > 7 || c >= 1u << l) return nullptr; for (unsigned i = c; i < 128; i += 1u << l) o->codes[t][i] = {uint8_t(s), uint8_t(l)}; } } return o;
}
std::shared_ptr<FilmFile> FilmFile::open(const fs::path& p) {
    auto o = std::make_shared<FilmFile>(); o->file.open(p, std::ios::binary); Data h(44); if (!o->file.read(reinterpret_cast<char*>(h.data()), 44) || std::memcmp(h.data(), "BIKi", 4)) return nullptr; Blob b(h); uint32_t n = b.u32(8), w = b.u32(20), t = b.u32(24), k = b.u32(28), q = b.u32(32), c = b.u32(40); if (n < 1 || n > 1000000 || w < 8 || w > 4096 || t < 8 || t > 4096 || !q || c > 7 || b.u32(36) & 0x120000) return nullptr;
    o->frames = int(n); o->width = int(w); o->height = int(t); o->tracks = int(c); o->rate = double(k) / q; if (o->rate <= 1 || o->rate >= 200) return nullptr; Data l(12 * c + 4 * (n + 1)); if (!o->file.read(reinterpret_cast<char*>(l.data()), std::streamsize(l.size()))) return nullptr; Blob d(l); if (c) { uint32_t r = d.u32(4 * c); if (r >> 16 & 0x1000 && (r & 0xFFFF) >= 4000) { o->hertz = r & 0xFFFF; o->sides = r >> 16 & 0x2000 ? 2 : 1; } } for (size_t i = 0; i <= n; i++) o->at.push_back(d.u32(12 * c + 4 * i)); return o;
}
std::optional<FilmFile::Packet> FilmFile::packet(int n) {
    if (n < 0 || n >= frames) return {}; uint32_t a = at[size_t(n)] & ~1u, z = at[size_t(n) + 1] & ~1u; if (z <= a || z - a >= 1u << 24) return {}; Data d(z - a); file.clear(); file.seekg(std::streamoff(a)); if (!file.read(reinterpret_cast<char*>(d.data()), std::streamsize(d.size()))) return {};
    Blob b(d); size_t o = 0; Packet p; for (int t = 0; t < tracks; t++) { if (o + 4 > d.size()) return {}; size_t k = b.u32(o); if (k > d.size() - o - 4) return {}; if (!t) p.sound.assign(d.begin() + ptrdiff_t(o + 4), d.begin() + ptrdiff_t(o + 4 + k)); o += 4 + k; } p.picture.assign(d.begin() + ptrdiff_t(o), d.end()); return p;
}

/// Reads bits from the lowest up. After the end come zeros.
struct FilmPicture::Bits {
    const uint8_t* p; size_t end, at = 32; Bits(const Data& d) : p(d.data()), end(d.size() * 8) {} bool over() const { return at >= end; }
    uint32_t peek() const { size_t i = at >> 3, n = end >> 3; uint64_t v = 0; if (i + 8 <= n) std::memcpy(&v, p + i, 8); else for (size_t k = 0; k < 8 && i + k < n; k++) v |= uint64_t(p[i + k]) << (8 * k); return uint32_t(v >> (at & 7)); }
    int get(int n) { auto v = int(peek() & ((uint64_t(1) << n) - 1)); at += size_t(n); return v; } bool bit() { return get(1); } int sign(int v) { return v && bit() ? -v : v; } void align() { at = (at + 31) & ~size_t(31); }
};
FilmPicture::FilmPicture(const FilmFile& f, std::shared_ptr<const FilmTables> q) : t(std::move(q)), width(f.width), height(f.height) { for (size_t c = 0; c < 3; c++) { int bw = c ? (width + 15) >> 4 : (width + 7) >> 3, bh = c ? (height + 15) >> 4 : (height + 7) >> 3; now[c] = {c ? (width + 1) / 2 : width, c ? (height + 1) / 2 : height, bw * 8 + 8, std::vector<uint8_t>(size_t(bw * 8 + 8) * size_t(bh * 8 + 8), c ? 128 : 16)}; } old = now; }
void FilmPicture::read(const Data& d) { if (d.size() <= 4) return; std::swap(now, old); Bits g(d); bool first = true; for (size_t k : {0, 2, 1}) { if (!first && g.over()) { now[k].px = old[k].px; continue; } first = false; plane(k, g); } }
/// The picture as it is now, in the colours of old television.
Photo FilmPicture::image() const { Photo o(width, height); auto put = [](int v) { return uint8_t(std::clamp(v >> 8, 0, 255)); }; auto &l = now[0], &u = now[1], &v = now[2]; for (int y = 0; y < height; y++) { auto a = &l.px[size_t(y * l.stride)], b0 = &u.px[size_t((y >> 1) * u.stride)], c = &v.px[size_t((y >> 1) * v.stride)]; auto p = &o.rgba[size_t(y) * size_t(width) * 4]; for (int x = 0; x < width; x++, p += 4) { int light = 298 * (a[x] - 16) + 128, r = c[x >> 1] - 128, s = b0[x >> 1] - 128; p[0] = put(light + 409 * r); p[1] = put(light - 100 * s - 208 * r); p[2] = put(light + 516 * s); p[3] = 255; } } return o; }
FilmPicture::Tree FilmPicture::tree(Bits& g) {
    Tree o; o.kind = g.get(4); std::vector<uint8_t> a(16); for (size_t i = 0; i < 16; i++) a[i] = uint8_t(i); auto done = [&] { std::copy_n(a.begin(), 16, o.syms.begin()); return o; }; if (!o.kind) return done();
    if (g.bit()) { int l = g.get(3); bool used[16]{}; a.clear(); for (int i = 0; i <= l; i++) { int v = g.get(4); a.push_back(uint8_t(v)); used[v] = true; } for (int i = 0; i < 16; i++) if (!used[i] && a.size() < 16) a.push_back(uint8_t(i)); a.resize(16); return done(); }
    int n = g.get(2); for (int i = 0; i <= n; i++) { size_t z = size_t(1) << i; std::vector<uint8_t> q; for (size_t f = 0; f < 16; f += 2 * z) { size_t x = f, y = f + z; do { if (g.bit()) q.push_back(a[y++]); else q.push_back(a[x++]); } while (x < f + z && y < f + 2 * z); while (x < f + z) q.push_back(a[x++]); while (y < f + 2 * z) q.push_back(a[y++]); } a = q; } return done();
}
int FilmPicture::sym(Bits& g, const Tree& x) const { auto [s, l] = t->codes[size_t(x.kind)][g.peek() & 127]; g.at += l; return x.syms[s]; }
/// How many values follow, or nothing if there are still some left or none come any more.
std::optional<size_t> FilmPicture::count(size_t i, Bits& g) { auto& x = b[i]; if (x.done || x.put > x.take) return {}; size_t n = size_t(g.get(x.bits)); if (!n) { x.done = true; return {}; } x.put = x.take = 0; if (x.data.size() < n + 32) x.data.resize(n + 32); return n; }
void FilmPicture::fill(size_t i, int v, size_t n) { for (size_t k = 0; k < n; k++) add(i, v); }
void FilmPicture::types(size_t i, Bits& g) { auto n = count(i, g); if (!n) return; if (g.bit()) { fill(i, g.get(4), *n); return; } static const size_t run[] = {4, 8, 12, 32}; int l = 0; while (b[i].put < *n) { int v = sym(g, b[i].tree); if (v < 12) { l = v; add(i, v); } else fill(i, l, std::min(run[v - 12], *n - b[i].put)); } }
void FilmPicture::plain(size_t i, Bits& g, bool sign) { auto n = count(i, g); if (!n) return; if (g.bit()) { int v = g.get(4); fill(i, sign ? g.sign(v) : v, *n); return; } for (size_t k = 0; k < *n; k++) { int v = sym(g, b[i].tree); add(i, sign ? g.sign(v) : v); } }
void FilmPicture::colours(Bits& g) { auto n = count(2, g); if (!n) return; auto one = [&] { last = sym(g, high[size_t(last)]); int v = last << 4; return v | sym(g, b[2].tree); }; if (g.bit()) { int v = one(); fill(2, v, *n); } else for (size_t k = 0; k < *n; k++) add(2, one()); }
void FilmPicture::steps(size_t i, Bits& g, bool sign) { auto c = count(i, g); if (!c) return; size_t n = *c - 1; int v = g.get(sign ? 10 : 11); if (sign) v = g.sign(v); add(i, v); while (n) { size_t k = std::min<size_t>(8, n); int z = g.get(4); for (size_t q = 0; q < k; q++) { if (z) { int d = g.get(z); v += g.sign(d); } add(i, v); } n -= k; } }
/// From waves back to dots, first down the columns and then along the rows.
static void turn(int32_t* q) {
    auto mul = [](int32_t a, int32_t b) { return int32_t(uint32_t(a) * uint32_t(b)) >> 11; }; auto pass = [&](int o, int s, bool row) { int32_t x[8]; for (int i = 0; i < 8; i++) x[i] = q[o + i * s]; int32_t a0 = x[0] + x[4], a1 = x[0] - x[4], a2 = x[2] + x[6], a3 = mul(2896, x[2] - x[6]), a4 = x[5] + x[3], a5 = x[5] - x[3], a6 = x[1] + x[7], a7 = x[1] - x[7], b0 = a4 + a6, b1 = mul(3784, a5 + a7), b2 = mul(-5352, a5) - b0 + b1, b3 = mul(2896, a6 - a4) - b2, b4 = mul(2217, a7) + b3 - b1; int32_t r[8] = {a0 + a2 + b0, a1 + a3 - a2 + b2, a1 - a3 + a2 + b3, a0 - a2 - b4, a0 - a2 + b4, a1 - a3 + a2 - b3, a1 + a3 - a2 - b2, a0 + a2 - b0}; for (int i = 0; i < 8; i++) q[o + i * s] = row ? (r[i] + 0x7F) >> 8 : r[i]; }; for (int i = 0; i < 8; i++) pass(i, 8, false); for (int i = 0; i < 8; i++) pass(8 * i, 1, true);
}
/// The kinds of blocks that need nothing else, eight wide.
void FilmPicture::simple(int kind, uint8_t* p, int s, Bits& g) {
    switch (kind) {
    case 3: { auto& way = t->ways[size_t(g.get(4))]; int i = 0; auto put = [&](int v) { int c = way[size_t(i++)]; p[(c >> 3) * s + (c & 7)] = uint8_t(v); }; do { int n = std::clamp(next(8) + 1, 1, 64 - i); if (g.bit()) { int v = next(2); while (n--) put(v); } else while (n--) put(next(2)); } while (i < 63); if (i == 63) put(next(2)); break; }
    case 5: { int32_t q[64]{}; q[0] = next(6); waves(g, q, t->intra); turn(q); for (int i = 0; i < 64; i++) p[(i >> 3) * s + (i & 7)] = uint8_t(q[i]); break; }
    case 8: { uint8_t c[2]; c[0] = uint8_t(next(2)); c[1] = uint8_t(next(2)); for (int y = 0; y < 8; y++) { int v = next(3); for (int x = 0; x < 8; x++, v >>= 1) p[y * s + x] = c[v & 1]; } break; }
    case 9: for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) p[y * s + x] = uint8_t(next(2)); break;
    default: break; }
}
void FilmPicture::plane(size_t k, Bits& g) {
    int w = std::max(8, k ? width >> 1 : width), bw = k ? (width + 15) >> 4 : (width + 7) >> 3, bh = k ? (height + 15) >> 4 : (height + 7) >> 3, a = (w + 7) & ~7, stride = now[k].stride; auto size = ptrdiff_t(now[k].px.size()); const int most[9] = {a >> 3, a >> 4, bw * 64, bw << 3, a >> 3, a >> 3, a >> 3, a >> 3, bw * 48};
    for (size_t i = 0; i < 9; i++) { int bits = 0; for (int v = most[i] + 511; v; v >>= 1) bits++; b[i].bits = bits; b[i].put = b[i].take = 0; b[i].done = false; if (i == 2) { for (auto& h : high) h = tree(g); last = 0; } if (i != 6 && i != 7) b[i].tree = tree(g); }
    uint8_t* cur = now[k].px.data(); const uint8_t* prev = old[k].px.data(); auto copy = [&](ptrdiff_t from, ptrdiff_t to) { if (from >= 0 && from + 7 * stride + 8 <= size) for (int y = 0; y < 8; y++) std::memcpy(cur + to + y * stride, prev + from + y * stride, 8); }; auto moved = [&](ptrdiff_t o) { int x = next(4), y = next(5); copy(o + x + ptrdiff_t(y) * stride, o); };
    for (int by = 0; by < bh; by++) {
        types(0, g); types(1, g); colours(g); if (auto n = count(3, g)) for (size_t i = 0; i < *n; i++) { int v = sym(g, b[3].tree); add(3, v | sym(g, b[3].tree) << 4); } plain(4, g, true); plain(5, g, true); steps(6, g, false); steps(7, g, true); plain(8, g, false); if (g.at > g.end + 64) return;
        for (int bx = 0; bx < bw; bx++) { ptrdiff_t o = ptrdiff_t(by) * 8 * stride + bx * 8; auto p = cur + o; int kind = next(0); auto onto = [&](const int32_t* q) { for (int i = 0; i < 64; i++) { auto& c = p[(i >> 3) * stride + (i & 7)]; c = uint8_t(c + q[i]); } };
            switch (kind) {
            case 0: copy(o, o); break;
            // Twice as big. In every second row it was already drawn with the row above.
            case 1: if (!(by & 1)) { int inner = next(1), room = by + 1 < bh ? 16 : 8, side = bx + 1 < bw ? 16 : 8; if (inner == 6) { int v = next(2); for (int y = 0; y < room; y++) std::memset(p + y * stride, v, size_t(side)); } else { uint8_t u[64]{}; simple(inner, u, 8, g); for (int y = 0; y < room; y++) for (int x = 0; x < side; x++) p[y * stride + x] = u[(y >> 1) * 8 + (x >> 1)]; } } bx++; break;
            case 2: moved(o); break; case 4: { moved(o); int32_t q[64]{}; rest(g, q, g.get(7)); onto(q); break; } case 6: { int v = next(2); for (int y = 0; y < 8; y++) std::memset(p + y * stride, v, 8); break; }
            case 7: { moved(o); int32_t q[64]{}; q[0] = next(7); waves(g, q, t->inter); turn(q); onto(q); break; } default: simple(kind, p, stride, g); } }
    } g.align();
}
/// The strengths of the waves a block is made of, the most important bits first.
void FilmPicture::waves(Bits& g, int32_t* q, const std::array<int32_t, 1024>& quant) const {
    std::pair<int, int> l[160]{}; int a = 64, z = 70; l[64] = {4, 0}; l[65] = {24, 0}; l[66] = {44, 0}; l[67] = {1, 3}; l[68] = {2, 3}; l[69] = {3, 3}; int bits = g.get(4) - 1; auto one = [&](int c) { int v = bits ? g.get(bits) | 1 << bits : 1; q[t->scan[size_t(c & 63)]] = g.bit() ? -v : v; };
    for (; bits >= 0; bits--) for (int i = a; i < z;) { auto [c, m] = l[i]; if (!(c | m) || !g.bit()) { i++; continue; } if (m == 1) { l[i].second = 2; for (int k = 0; k < 3; k++) { c += 4; if (z < 160) l[z++] = {c, 2}; } } else if (m == 3) { one(c); l[i++] = {0, 0}; } else { if (!m) l[i] = {c + 4, 1}; else l[i++] = {0, 0}; for (int k = 0; k < 4; k++, c++) if (g.bit()) { if (a > 0) l[--a] = {c, 3}; } else one(c); } }
    size_t k = 64 * size_t(g.get(4)); for (size_t i = 0; i < 64; i++) if (q[i]) q[i] = int32_t(uint32_t(q[i]) * uint32_t(quant[k + i])) >> 11;
}
/// Small differences to the picture before, added up from powers of two.
void FilmPicture::rest(Bits& g, int32_t* q, int left) const {
    std::pair<int, int> l[160]{}; std::vector<size_t> set; int a = 64, z = 68; l[64] = {4, 0}; l[65] = {24, 0}; l[66] = {44, 0}; l[67] = {0, 2}; int mask = 1 << g.get(3); auto one = [&](int c) { size_t s = t->scan[size_t(c & 63)]; set.push_back(s); q[s] = g.bit() ? -mask : mask; return --left < 0; };
    for (; mask > 0; mask >>= 1) { for (size_t i = 0, n = set.size(); i < n; i++) if (g.bit()) { q[set[i]] += q[set[i]] < 0 ? -mask : mask; if (--left < 0) return; } for (int i = a; i < z;) { auto [c, m] = l[i]; if (!(c | m) || !g.bit()) { i++; continue; } if (m == 1) { l[i].second = 2; for (int k = 0; k < 3; k++) { c += 4; if (z < 160) l[z++] = {c, 2}; } } else if (m == 3) { if (one(c)) return; l[i++] = {0, 0}; } else { if (!m) l[i] = {c + 4, 1}; else l[i++] = {0, 0}; for (int k = 0; k < 4; k++, c++) if (g.bit()) { if (a > 0) l[--a] = {c, 3}; } else if (one(c)) return; } } }
}

// Sound --------------------------------------------------------------------------------
FilmSound::FilmSound(const FilmFile& f) : rate(f.hertz), sides(f.sides) {
    size = rate < 22050 ? 512 : rate < 44100 ? 1024 : 2048; lap = size / 16; static const size_t edges[25] = {100, 200, 300, 400, 510, 630, 770, 920, 1080, 1270, 1480, 1720, 2000, 2320, 2700, 3150, 3700, 4400, 5300, 6400, 7700, 9500, 12000, 15500, 24500}; size_t half = (size_t(rate) + 1) / 2, k = 25; for (size_t i = 0; i < 25; i++) if (half <= edges[i]) { k = i + 1; break; }
    bands.push_back(2); for (size_t i = 1; i < k; i++) bands.push_back((edges[i - 1] * size / half) & ~size_t(1)); bands.push_back(size); for (int i = 0; i < 96; i++) loud.push_back(float(std::exp(i * 0.15289164787221953823) / (std::sqrt(double(size)) * 32768) * 2)); for (size_t i = 0; i < 4 * size; i++) cosines.push_back(float(std::cos(3.14159265358979323846 * double(i) / double(2 * size))));
}
/// The inverse cosine transform, halved again and again.
void FilmSound::half(std::vector<float>& x, size_t o, size_t n, std::vector<float>& t) const { if (n == 1) return; size_t h = n / 2; for (size_t i = 0; i < h; i++) { t[o + i] = x[o + 2 * i]; t[o + h + i] = x[o + 2 * i + 1] + (i ? x[o + 2 * i - 1] : 0); } std::copy(t.begin() + ptrdiff_t(o), t.begin() + ptrdiff_t(o + n), x.begin() + ptrdiff_t(o)); half(x, o, h, t); half(x, o + h, h, t); size_t step = size / n; for (size_t i = 0; i < h; i++) { float a = x[o + i], c = x[o + h + i] / (2 * cosines[(2 * i + 1) * step]); t[o + i] = a + c; t[o + n - 1 - i] = a - c; } std::copy(t.begin() + ptrdiff_t(o), t.begin() + ptrdiff_t(o + n), x.begin() + ptrdiff_t(o)); }
std::vector<float> FilmSound::back(const std::vector<float>& q) const { auto x = q, t = q; half(x, 0, size, t); return x; }
std::vector<std::vector<float>> FilmSound::read(const Data& d) {
    struct Bits { const Data& d; size_t at = 32; uint32_t get(int n) { uint64_t v = 0; size_t i = at >> 3; for (size_t k = 0; k < 8 && i + k < d.size(); k++) v |= uint64_t(d[i + k]) << (8 * k); v >>= at & 7; at += size_t(n); return uint32_t(v & ((uint64_t(1) << n) - 1)); } } g{d}; std::vector<std::vector<float>> out; out.resize(size_t(sides)); if (d.size() <= 4) return out; static const size_t runs[] = {2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 14, 15, 16, 32, 64}; size_t end = d.size() * 8, many = size_t(sides);
    while (g.at + 64 < end) { g.at += 2; std::vector<std::vector<float>> now; for (size_t c = 0; c < many; c++) { std::vector<float> q(size); auto number = [&] { int e = int(g.get(5)); float v = std::ldexp(float(g.get(23)), e - 23); return g.get(1) ? -v : v; }; q[0] = number() * loud[0]; q[1] = number() * loud[0]; std::vector<float> l; for (size_t i = 0; i + 1 < bands.size(); i++) l.push_back(loud[std::min<size_t>(95, g.get(8))]); size_t i = 2, k = 0; float is = l[0];
            while (i < size) { size_t to = std::min(size, g.get(1) ? i + 8 * runs[g.get(4)] : i + 8); int w = int(g.get(4)); if (!w) { i = to; while (k < l.size() && bands[k] < i) is = l[k++]; } else for (; i < to; i++) { if (k < l.size() && bands[k] == i) is = l[k++]; if (uint32_t v = g.get(w)) q[i] = g.get(1) ? -is * float(v) : is * float(v); } } now.push_back(back(q)); }
        if (before.size() == many) { size_t n = lap * many; for (size_t c = 0; c < many; c++) for (size_t i = 0; i < lap; i++) { size_t j = c + i * many; now[c][i] = (before[c][i] * float(n - j) + now[c][i] * float(j)) / float(n); } }
        before.clear(); for (size_t c = 0; c < many; c++) { out[c].insert(out[c].end(), now[c].begin(), now[c].end() - ptrdiff_t(lap)); before.emplace_back(now[c].end() - ptrdiff_t(lap), now[c].end()); } g.at = (g.at + 31) & ~size_t(31); } return out;
}

// What is on ---------------------------------------------------------------------------
const std::vector<Channel>& Channel::all() { static const std::vector<Channel> l = {
    {"movies/CNT.bik", "cnt", "", {{0, "coming up", "What else is on CNT."}, {31, "i'm rich", "A look at people with far too much money."}, {943, "adverts", "A word from the sponsors."}, {1077, "the serrated edge", "Estell and Luther sell knives. All night."}, {1791, "adverts", "Helicopter tours and more."}, {1889, "a history of liberty city", "Part one, from the first settlers on."}, {3042, "coming up", "This fall on CNT."}}},
    {"movies/weazel.bik", "weazel", "", {{0, "the men's room", "Bas and Jeremy talk about being men."}, {575, "adverts", "A word from the sponsors."}, {642, "ricky gervais", "Live at Split Sides."}, {842, "adverts", "A word from the sponsors."}, {935, "republican space rangers", "Three soldiers bring freedom to other planets."}, {1475, "adverts", "Election time."}, {1593, "venturas poker challenge", "Celebrities who can't play cards."}, {2141, "adverts", "And a warning from Weazel News."}, {2231, "katt williams", "Live at Split Sides."}, {2495, "coming up", "New on Weazel."}}},
    {"TLAD/movies/CNTep1.bik", "cnt", "TLAD/", {{0, "adverts", "A word from the sponsors."}, {16, "a history of liberty city", "Part two: building big, ripping people off."}}},
    {"TLAD/movies/weazelep1.bik", "weazel", "TLAD/", {{0, "weazel news", "What to be afraid of tonight."}, {26, "republican space rangers", "The rangers guard the border of the universe."}}},
    {"TBoGT/movies/CNTep2.bik", "cnt", "TBoGT/", {{0, "adverts", "A word from the sponsors."}, {20, "princess robot bubblegum", "A cartoon that is not for children."}}},
    {"TBoGT/movies/weazelep2.bik", "weazel", "TBoGT/", {{0, "weazel news", "What to be afraid of tonight."}, {36, "the men's room", "Bas and Jeremy are back."}, {589, "adverts", "A word from the undertaker."}}}
}; return l; }
const std::vector<Evening>& Evening::all() { static const std::vector<Evening> l = {
    {"ricky gervais", "split sides comedy club", "Three evenings with the comedian from England.", {"cm1", "cm2", "cm3"}},
    {"katt williams", "split sides comedy club", "Three evenings, and no holding back.", {"cm5", "cm6", "cm7"}},
    {"frankie boyle", "split sides comedy club", "Four evenings from The Lost and Damned. Sit at the back.", {"TLAD/cm01_aa", "TLAD/cm02_aa", "TLAD/cm03_aa", "TLAD/cm04_aa"}},
    {"kleinman, first night", "perestroika cabaret", "The Incredible Kleinman and his assistant.", {"show_1"}},
    {"dusty cowpoke", "perestroika cabaret", "Just like a real Texas cowboy.", {"show_2"}},
    {"bluesy st. john", "perestroika cabaret", "She sings, and Kleinman is on too.", {"show_3"}},
    {"catch! and kleinman", "perestroika cabaret", "Juggling barbecue tools, then throwing knives.", {"show_4"}},
    {"a sad song", "perestroika cabaret", "Bluesy St. John takes it down.", {"show_5"}},
    {"master kleinman", "perestroika cabaret", "Kleinman explains who he is.", {"show_6"}},
    {"catch! is back", "perestroika cabaret", "More juggling, and the best magician in Hove Beach.", {"show_7"}},
    {"modern blues", "perestroika cabaret", "Bluesy St. John tries a little jazz.", {"show_8"}}
}; return l; }

// Playing ------------------------------------------------------------------------------
TVFeed::TVFeed(std::shared_ptr<FilmFile> f, std::shared_ptr<const FilmTables> t) : film(f), picture(*f, std::move(t)) { if (f->hertz > 0) { sound = std::make_unique<FilmSound>(*f); int n = std::min(f->frames, 240); lead = samples(n) / f->hertz - n / f->rate; } }
std::unique_ptr<TVFeed> TVFeed::open(const fs::path& p, std::shared_ptr<const FilmTables> t) { if (!t) return nullptr; auto f = FilmFile::open(p); return f ? std::unique_ptr<TVFeed>(new TVFeed(f, std::move(t))) : nullptr; }
/// Each packet starts with how many bytes its sound takes up when unpacked, two for a sample.
double TVFeed::samples(int n) { double o = 0; for (int i = 0; i < n; i++) if (auto p = film->packet(i); p && p->sound.size() > 4) o += Blob(p->sound).u32(0) / (2 * film->sides); return o; }
/// The pictures before it back to the last whole one are only unpacked, not shown.
void TVFeed::seek(double t) { from = std::clamp(int(t * film->rate), 0, film->frames - 1); next = film->start(from); double s = from / film->rate; if (sound) { sound->forget(); ear = lead > 0 && s < lead + 0.1 ? 0 : std::max(0, int((s - lead) * film->rate) - 2); double have = ear ? ear / film->rate + lead : 0; skip = int64_t((s - have) * sound->rate); } for (; next < from; next++) if (auto p = film->packet(next)) picture.read(p->picture); }
TVFeed::Piece TVFeed::piece(int n) {
    Piece o; int stop = std::min(film->frames, next + n); for (; next < stop; next++) if (auto p = film->packet(next)) { picture.read(p->picture); o.shots.push_back({next / film->rate, std::make_shared<const Photo>(picture.image())}); }
    // As much sound as belongs to these pictures: it lies in earlier packets.
    if (sound) { double to = next / film->rate - lead; for (; ear < film->frames && (ear / film->rate < to || next >= film->frames || !ear); ear++) if (auto p = film->packet(ear)) { auto c = sound->read(p->sound); auto &a = c[0], &z = c.size() > 1 ? c[1] : c[0]; o.left.insert(o.left.end(), a.begin(), a.end()); o.right.insert(o.right.end(), z.begin(), z.end()); } auto k = ptrdiff_t(std::clamp<int64_t>(skip, 0, int64_t(o.left.size()))); o.left.erase(o.left.begin(), o.left.begin() + k); o.right.erase(o.right.begin(), o.right.begin() + k); skip -= k; } o.end = next >= film->frames; return o;
}
Television::Television(const fs::path& root) : tables(FilmTables::open(root)) { hand = std::thread([this] { work(); }); }
Television::~Television() { { std::lock_guard g(lock); quit = true; turn++; } bell.notify_all(); hand.join(); }
void Television::watch(int c, const fs::path& f, double at) { { std::lock_guard g(lock); on = {}; on.channel = c; on.playing = true; on.time = wanted = std::max(0., at); file = f; hertz = 0; spot = 0; shots.clear(); sound.clear(); shown.reset(); ended = false; turn++; if (!tables) on.trouble = "The television needs binkw32.dll from the game's folder, and it isn't there."; } bell.notify_all(); }
void Television::off() { std::lock_guard g(lock); on = {}; file.clear(); shots.clear(); sound.clear(); shown.reset(); turn++; }
void Television::seek(double t) { { std::lock_guard g(lock); if (on.channel < 0) return; wanted = std::clamp(t, 0., std::max(0., on.length - 0.5)); on.time = wanted; on.over = false; shots.clear(); sound.clear(); spot = 0; ended = false; turn++; } bell.notify_all(); }
void Television::play(bool p) { if (p && now().over) seek(0); std::lock_guard g(lock); on.playing = p && on.channel >= 0; }
Television::Now Television::now() const { std::lock_guard g(lock); return on; }
std::shared_ptr<const Photo> Television::look() { std::lock_guard g(lock); bool took = false; while (!shots.empty() && (shots.front().time <= on.time + 0.001 || !shown)) { shown = shots.front().image; shots.pop_front(); took = true; } if (took) bell.notify_all(); return shown; }
void Television::render(float* l, float* r, int n) {
    std::lock_guard g(lock); float v = volume; for (int i = 0; i < n; i++) { l[i] = r[i] = 0; if (!on.playing || on.over || on.channel < 0 || (shots.empty() && !ended)) continue; if (hertz > 0 && sound.size() > 1) { auto f = float(spot); l[i] = v * (sound[0].first * (1 - f) + sound[1].first * f); r[i] = v * (sound[0].second * (1 - f) + sound[1].second * f); spot += hertz / rate; while (spot >= 1 && sound.size() > 1) { sound.pop_front(); spot -= 1; } } else if (hertz > 0 && !ended) continue; on.time += 1. / rate; } if (ended && on.length > 0 && on.time >= on.length - 0.05) { on.over = true; on.playing = false; } if (shots.size() < 24) bell.notify_all();
}
void Television::step(double dt) { std::vector<float> a(4800), b(4800); for (int n = int(std::min(dt, 1.) * rate); n > 0; n -= 4800) render(a.data(), b.data(), std::min(n, 4800)); }
void Television::work() {
    std::unique_ptr<TVFeed> feed; fs::path of; int did = -1; bool end = true; while (true) {
        fs::path f; double at; int t; { std::unique_lock g(lock); bell.wait(g, [&] { return quit || (on.channel >= 0 && on.trouble.empty() && (turn != did || (!end && shots.size() < 24))); }); if (quit) return; f = file; at = wanted; t = turn; }
        if (t != did) { did = t; end = false; if (f != of || !feed) { feed = TVFeed::open(f, tables); of = f; } if (!feed) { std::lock_guard g(lock); if (turn == t) on.trouble = "This channel isn't in your game."; continue; } feed->seek(at + 0.001); }
        auto p = feed->piece(6); std::lock_guard g(lock); if (turn != t) continue; on.length = feed->film->seconds(); hertz = feed->hertz(); end = ended = p.end; for (auto& s : p.shots) shots.push_back(std::move(s)); for (size_t i = 0; i < p.left.size(); i++) sound.emplace_back(p.left[i], p.right[i]); }
}
} // namespace iv
