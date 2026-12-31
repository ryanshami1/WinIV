#include "edit.h"
#include "mods.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <limits>
#include <thread>

namespace iv {
static bool ends(const std::string& s, const std::string& w) { return s.size() >= w.size() && s.compare(s.size() - w.size(), w.size(), w) == 0; }
// Packing ------------------------------------------------------------------------
Data deflate(const Data& d) {
    // Repeats are looked for in the last 32 KB, and written with the codes every reader has built in.
    Data o{0x78, 0xDA}; uint32_t bits = 0; int have = 0; auto put = [&](uint32_t v, int n) { bits |= v << have; have += n; while (have >= 8) { o.push_back(uint8_t(bits)); bits >>= 8; have -= 8; } };
    auto code = [&](uint32_t v, int n) { uint32_t r = 0; for (int i = 0; i < n; i++) r |= (v >> i & 1) << (n - 1 - i); put(r, n); };
    auto symbol = [&](uint32_t s) { if (s < 144) code(0x30 + s, 8); else if (s < 256) code(0x190 + s - 144, 9); else if (s < 280) code(s - 256, 7); else code(0xC0 + s - 280, 8); };
    static const uint16_t lbase[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258}, dbase[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    const size_t n = d.size(); std::vector<int64_t> head(1 << 15, -1), prev(1 << 15, -1); auto hash = [&](size_t i) { return (uint32_t(d[i] | d[i + 1] << 8 | d[i + 2] << 16) * 0x9E3779B1u) >> 17; }; auto note = [&](size_t i) { if (i + 3 > n) return; auto h = hash(i); prev[i & 32767] = head[h]; head[h] = int64_t(i); };
    put(1, 1); put(1, 2);
    for (size_t i = 0; i < n;) {
        size_t best = 0, back = 0; if (i + 3 <= n) { int64_t p = head[hash(i)]; for (int tries = 0; p >= 0 && i - size_t(p) <= 32768 && tries < 48; tries++) { size_t k = 0, most = std::min<size_t>(258, n - i); while (k < most && d[size_t(p) + k] == d[i + k]) k++; if (k > best) { best = k; back = i - size_t(p); if (k == most) break; } int64_t q = prev[size_t(p) & 32767]; if (q >= p) break; p = q; } }
        if (best < 3 || (best == 3 && back > 4096)) { symbol(d[i]); note(i++); continue; }
        int l = 28; while (lbase[l] > best) l--; symbol(uint32_t(257 + l)); if (l >= 8 && l < 28) put(uint32_t(best - lbase[l]), (l - 4) / 4); int s = 29; while (dbase[s] > back) s--; code(uint32_t(s), 5); if (s >= 4) put(uint32_t(back - dbase[s]), (s - 2) / 2); for (size_t e = i + best; i < e;) note(i++);
    }
    symbol(256); if (have) put(0, 8 - have); uint32_t a = 1, b = 0; for (size_t i = 0; i < n;) { size_t e = std::min(i + 5552, n); for (; i < e; i++) { a += d[i]; b += a; } a %= 65521; b %= 65521; } uint32_t sum = b << 16 | a; for (int k = 24; k >= 0; k -= 8) o.push_back(uint8_t(sum >> k)); return o;
}

// Pictures -----------------------------------------------------------------------
Rgba resized(const Rgba& p, int w, int h) {
    if (p.width < 1 || p.height < 1 || p.dots.size() != size_t(p.width) * size_t(p.height) * 4 || w < 1 || h < 1) throw Problem("That picture couldn't be read."); if (w == p.width && h == p.height) return p;
    // Which dots of the old size each new one is made of, and how much of each.
    auto plan = [](int from, int to) { std::vector<std::vector<std::pair<int, float>>> o(static_cast<size_t>(to)); double k = double(from) / to, r = std::max(1.0, k); for (int i = 0; i < to; i++) { double c = (i + 0.5) * k; float all = 0; auto& l = o[size_t(i)]; for (int j = int(std::floor(c - r)); j <= int(std::ceil(c + r)); j++) { float a = float(1 - std::abs(j + 0.5 - c) / r); if (a > 0) { l.push_back({std::clamp(j, 0, from - 1), a}); all += a; } } for (auto& x : l) x.second /= all; } return o; };
    // Clear dots don't lend their colour to their neighbours.
    auto across = plan(p.width, w), down = plan(p.height, h); std::vector<float> half(size_t(w) * size_t(p.height) * 4); for (int y = 0; y < p.height; y++) for (int x = 0; x < w; x++) { float s[4] = {}; for (auto [j, a] : across[size_t(x)]) { auto q = &p.dots[(size_t(y) * size_t(p.width) + size_t(j)) * 4]; float t = a * float(q[3]) / 255; for (int c = 0; c < 3; c++) s[c] += float(q[c]) * t; s[3] += t; } std::copy(s, s + 4, &half[(size_t(y) * size_t(w) + size_t(x)) * 4]); }
    Rgba o{w, h, Data(size_t(w) * size_t(h) * 4)}; for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { float s[4] = {}; for (auto [j, a] : down[size_t(y)]) { auto q = &half[(size_t(j) * size_t(w) + size_t(x)) * 4]; for (int c = 0; c < 4; c++) s[c] += q[c] * a; } auto to = &o.dots[(size_t(y) * size_t(w) + size_t(x)) * 4]; for (int c = 0; c < 3; c++) to[c] = uint8_t(std::clamp(s[3] > 0.0001f ? s[c] / s[3] + 0.5f : 0.f, 0.f, 255.f)); to[3] = uint8_t(std::clamp(s[3] * 255 + 0.5f, 0.f, 255.f)); }
    return o;
}
namespace {
struct Col { float r = 0, g = 0, b = 0; Col operator+(Col o) const { return {r + o.r, g + o.g, b + o.b}; } Col operator-(Col o) const { return {r - o.r, g - o.g, b - o.b}; } Col operator*(float k) const { return {r * k, g * k, b * k}; } float dot(Col o) const { return r * o.r + g * o.g + b * o.b; } };
void alphaBlock(const int* a, uint8_t* d) {
    int hi = *std::max_element(a, a + 16), lo = *std::min_element(a, a + 16); d[0] = uint8_t(hi); d[1] = uint8_t(lo); uint64_t bits = 0;
    if (hi > lo) { int t[8] = {hi, lo}; for (int k = 1; k < 7; k++) t[k + 1] = ((7 - k) * hi + k * lo) / 7; for (int i = 0; i < 16; i++) { int b = 0; for (int k = 1; k < 8; k++) if (std::abs(t[k] - a[i]) < std::abs(t[b] - a[i])) b = k; bits |= uint64_t(b) << (3 * i); } }
    for (int k = 0; k < 6; k++) d[2 + k] = uint8_t(bits >> (8 * k));
}
/// Fits a line through the block's colours, then moves its ends to suit the colours that chose them.
void colorBlock(const Col* p, const int* al, bool holes, uint8_t* d) {
    int use[16], n = 0; bool cut = false; for (int i = 0; i < 16; i++) { if (holes && al[i] < 128) cut = true; else use[n++] = i; }
    auto pack = [](Col c) { auto q = [](float v, int m) { return int(std::clamp(v, 0.f, 255.f) * float(m) / 255 + 0.5f); }; return uint16_t(q(c.r, 31) << 11 | q(c.g, 63) << 5 | q(c.b, 31)); }; auto open = [](uint16_t c) { return Col{float(c >> 11) * 255 / 31, float(c >> 5 & 63) * 255 / 63, float(c & 31) * 255 / 31}; };
    auto store = [&](uint16_t a, uint16_t b, const int* s) { d[0] = uint8_t(a); d[1] = uint8_t(a >> 8); d[2] = uint8_t(b); d[3] = uint8_t(b >> 8); for (int r = 0; r < 4; r++) d[4 + r] = uint8_t(s[r * 4] | s[r * 4 + 1] << 2 | s[r * 4 + 2] << 4 | s[r * 4 + 3] << 6); };
    int best[16]; std::fill(best, best + 16, 3); if (!n) { store(0, 0xFFFF, best); return; }
    Col mean; for (int i = 0; i < n; i++) mean = mean + p[use[i]]; mean = mean * (1 / float(n)); Col axis{1, 1, 1}; for (int t = 0; t < 6; t++) { Col q; for (int i = 0; i < n; i++) { Col v = p[use[i]] - mean; q = q + v * v.dot(axis); } float l = std::sqrt(q.dot(q)); if (l < 1e-3f) break; axis = q * (1 / l); } axis = axis * (1 / std::max(std::sqrt(axis.dot(axis)), 1e-6f));
    float hi = -1e9f, lo = 1e9f; for (int i = 0; i < n; i++) { float t = (p[use[i]] - mean).dot(axis); hi = std::max(hi, t); lo = std::min(lo, t); } Col a = mean + axis * hi, b = mean + axis * lo; float least = std::numeric_limits<float>::infinity(); uint16_t bx = 0, by = 0;
    for (int t = 0; t < 3; t++) {
        uint16_t x = pack(a), y = pack(b); if (cut ? x > y : x < y) std::swap(x, y); Col u = open(x), v = open(y); bool three = cut || x == y; // x > y means four colours, otherwise three and a hole
        Col pal[4] = {u, v, three ? (u + v) * 0.5f : (u * 2 + v) * (1 / 3.f), (u + v * 2) * (1 / 3.f)}; const float part[4] = {1, 0, three ? 0.5f : 2 / 3.f, 1 / 3.f}; int sel[16]; std::fill(sel, sel + 16, 3); float err = 0, uu = 0, uv = 0, vv = 0; Col pu, pv;
        for (int i = 0; i < n; i++) { Col c = p[use[i]]; int k = 0; float e = std::numeric_limits<float>::infinity(); for (int j = 0; j < (three ? 3 : 4); j++) { Col z = c - pal[j]; float w = z.dot(z); if (w < e) { e = w; k = j; } } sel[use[i]] = k; err += e; float s = part[k], q = 1 - s; uu += s * s; uv += s * q; vv += q * q; pu = pu + c * s; pv = pv + c * q; }
        if (err < least) { least = err; bx = x; by = y; std::copy(sel, sel + 16, best); } float det = uu * vv - uv * uv; if (std::abs(det) < 1e-4f) break; a = (pu * vv - pv * uv) * (1 / det); b = (pv * uu - pu * uv) * (1 / det);
    }
    store(bx, by, best);
}
}
Data encodeTexture(const Rgba& p, uint32_t f) {
    size_t w = size_t(p.width), h = size_t(p.height), n = w * h; const auto& q = p.dots; Data o(Texture::bytes(f, p.width, p.height));
    if (f == 50) { for (size_t i = 0; i < n; i++) o[i] = uint8_t((q[4 * i] * 77 + q[4 * i + 1] * 150 + q[4 * i + 2] * 29) >> 8); return o; }
    if (f == 21 || f == 22) { for (size_t i = 0; i < n; i++) { o[4 * i] = q[4 * i + 2]; o[4 * i + 1] = q[4 * i + 1]; o[4 * i + 2] = q[4 * i]; o[4 * i + 3] = q[4 * i + 3]; } return o; }
    if (f != DXT1 && f != DXT3 && f != DXT5) throw Problem("This texture has a format WinIV can't write.");
    size_t each = f == DXT1 ? 8 : 16, bw = (w + 3) / 4, bh = (h + 3) / 4; std::atomic<size_t> next{0};
    auto rows = [&] { for (size_t y; (y = next++) < bh;) for (size_t x = 0; x < bw; x++) { Col c[16]; int a[16]; for (size_t i = 0; i < 16; i++) { size_t k = (std::min(y * 4 + i / 4, h - 1) * w + std::min(x * 4 + i % 4, w - 1)) * 4; c[i] = {float(q[k]), float(q[k + 1]), float(q[k + 2])}; a[i] = q[k + 3]; } uint8_t* d = &o[(y * bw + x) * each]; if (f == DXT3) for (int i = 0; i < 8; i++) d[i] = uint8_t((a[2 * i] * 15 + 127) / 255 | (a[2 * i + 1] * 15 + 127) / 255 << 4); if (f == DXT5) alphaBlock(a, d); colorBlock(c, a, f == DXT1, d + each - 8); } };
    std::vector<std::thread> crew; for (unsigned i = 1; i < std::min(8u, std::max(1u, std::thread::hardware_concurrency())) && bh > 32; i++) crew.emplace_back(rows); rows(); for (auto& t : crew) t.join(); return o;
}
Data replaceTexture(const Data& file, const std::string& name, const Rgba& p) {
    auto r = Resource::open(file); if (!r) throw Problem("This file can't be read as a set of pictures."); std::vector<Texture> all; auto take = [&](Textures l) { for (auto& [k, t] : l) if (t.name == name && std::none_of(all.begin(), all.end(), [&](auto& o) { return o.at == t.at; })) all.push_back(std::move(t)); }; if (r->type == 8) take(textures(*r)); else if (r->type == 111) for (auto& [h, d] : r->dictionary()) take(embedded(*r, d)); else take(embedded(*r, r->type == 112 ? r->ptr(0xB4).value_or(0) : 0)); if (all.empty()) throw Problem("There is no picture called " + name + " in this file.");
    Data v = r->v.slice(0, r->v.size()), d = r->p.slice(0, r->p.size()); for (auto& t : all) { if (t.data.size() != t.wanted()) throw Problem("This texture is damaged."); Data fresh; Rgba top = resized(p, t.width, t.height); for (int l = 0; l < t.levels; l++) { auto d = encodeTexture(l ? resized(top, std::max(1, l < 16 ? t.width >> l : 0), std::max(1, l < 16 ? t.height >> l : 0)) : top, t.format); fresh.insert(fresh.end(), d.begin(), d.end()); }
    if (fresh.size() != t.data.size() || t.at + fresh.size() > d.size()) throw Problem("The picture came out the wrong size."); std::copy(fresh.begin(), fresh.end(), d.begin() + ptrdiff_t(t.at)); }
    v.insert(v.end(), d.begin(), d.end());
    Data o(file.begin(), file.begin() + 12), z = deflate(v); o.insert(o.end(), z.begin(), z.end()); return o;
}

// Text ---------------------------------------------------------------------------
static bool marked(const Data& d) { return d.size() > 2 && !std::memcmp(d.data(), "\xEF\xBB\xBF", 3); }
std::optional<std::string> editable(const Data& d) {
    bool utf = marked(d); std::string o; if (d.size() > 8000000) return {};
    for (size_t i = utf ? 3 : 0; i < d.size(); i++) { uint8_t c = d[i]; if (c < 9 || c == 127 || (c > 13 && c < 32 && c != 26)) return {}; if (c == '\r' && i + 1 < d.size() && d[i + 1] == '\n') continue; if (c < 128 || utf) o += char(c); else { o += char(0xC0 | c >> 6); o += char(0x80 | (c & 63)); } }
    return o;
}
Data edited(const Data& old, const std::string& text) {
    bool utf = marked(old); std::string fresh; for (size_t i = 0; i < text.size(); i++) { uint8_t c = uint8_t(text[i]); if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n') continue; if (c < 128 || utf) fresh += char(c); else if ((c == 0xC2 || c == 0xC3) && i + 1 < text.size()) fresh += char(uint8_t((c & 3) << 6 | (uint8_t(text[++i]) & 63))); else throw Problem("There is a letter in it that the game's files can't hold."); }
    // Cut into lines, each with its own line end, so that untouched ones keep theirs.
    auto cut = [](const std::string& s) { std::vector<std::string> o; for (size_t i = 0; i < s.size();) { size_t e = s.find('\n', i); e = e == s.npos ? s.size() : e + 1; o.push_back(s.substr(i, e - i)); i = e; } return o; };
    auto was = cut(std::string(old.begin() + (utf ? 3 : 0), old.end())), now = cut(fresh); auto bare = [](std::string s) { if (ends(s, "\r\n")) s.erase(s.size() - 2, 1); return s; };
    size_t lone = 0, pair = 0; for (auto& l : was) ends(l, "\r\n") ? pair++ : lone += ends(l, "\n"); bool two = pair >= lone; size_t a = 0, z = 0; while (a < was.size() && a < now.size() && bare(was[a]) == now[a]) a++; while (z < was.size() - a && z < now.size() - a && bare(was[was.size() - 1 - z]) == now[now.size() - 1 - z]) z++;
    std::string o = utf ? "\xEF\xBB\xBF" : ""; for (size_t i = 0; i < a; i++) o += was[i]; for (size_t i = a; i < now.size() - z; i++) { auto l = now[i]; if (two && ends(l, "\n")) l.insert(l.size() - 1, "\r"); o += l; } for (size_t i = was.size() - z; i < was.size(); i++) o += was[i]; return Data(o.begin(), o.end());
}

static void unit(Data& o, uint32_t c) { o.push_back(uint8_t(c)); o.push_back(uint8_t(c >> 8)); }
Data Words::data() const {
    Data list, body; auto four = [](Data& d, size_t v) { for (int k = 0; k < 4; k++) d.push_back(uint8_t(v >> 8 * k)); }; auto name = [](Data& d, const std::string& s) { for (size_t k = 0; k < 8; k++) d.push_back(k < s.size() ? uint8_t(s[k]) : 0); }; auto say = [](Data& d, const char* s) { d.insert(d.end(), s, s + 4); }; size_t start = 12 + 12 * tables.size();
    for (size_t i = 0; i < tables.size(); i++) {
        auto& t = tables[i]; while (body.size() % 4) body.push_back(0); name(list, t.name); four(list, start + body.size()); if (i) name(body, t.name);
        Data keys, words; std::vector<size_t> order(t.lines.size()), at(t.lines.size()); for (size_t k = 0; k < order.size(); k++) order[k] = k; std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return t.lines[a].rank < t.lines[b].rank; });
        for (size_t k : order) { at[k] = words.size(); auto& s = t.lines[k].text; for (size_t p = 0; p < s.size();) { uint8_t c = uint8_t(s[p]); int more = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3; uint32_t v = more == 0 ? c : more == 1 ? c & 31 : more == 2 ? c & 15 : c & 7; p++; for (; more && p < s.size(); more--) v = v << 6 | (uint8_t(s[p++]) & 63); if (v >= 0x10000) { v -= 0x10000; unit(words, 0xD800 + (v >> 10)); unit(words, 0xDC00 + (v & 1023)); } else unit(words, v); } unit(words, 0); }
        for (size_t k = 0; k < t.lines.size(); k++) { four(keys, at[k]); four(keys, t.lines[k].key); } say(body, "TKEY"); four(body, keys.size()); body.insert(body.end(), keys.begin(), keys.end()); say(body, "TDAT"); four(body, words.size()); body.insert(body.end(), words.begin(), words.end());
    }
    Data o; four(o, mark); if (bare) { o.insert(o.end(), body.begin(), body.end()); return o; } say(o, "TABL"); four(o, list.size()); o.insert(o.end(), list.begin(), list.end()); o.insert(o.end(), body.begin(), body.end()); return o;
}
} // namespace iv
