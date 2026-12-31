// WinIV: writing sounds the way the game keeps them: 4 bits a sample, in pieces of 4096 samples whose starting state is stored apart.
#include "edit.h"
#include "sound.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>

namespace iv {
std::optional<Sound> openWav(const Data& d) {
    Blob b(d); if (d.size() < 44 || std::memcmp(d.data(), "RIFF", 4) || std::memcmp(d.data() + 8, "WAVE", 4)) return {}; int kind = 0; size_t channels = 0, bits = 0; Sound s;
    for (size_t p = 12; p + 8 <= d.size();) {
        size_t n = b.u32(p + 4), at = p + 8; if (!std::memcmp(&d[p], "fmt ", 4)) { kind = b.u16(at); channels = b.u16(at + 2); s.rate = int(b.u32(at + 4)); bits = b.u16(at + 14); if (kind == 0xFFFE && n >= 40) kind = b.u16(at + 24); }
        if (!std::memcmp(&d[p], "data", 4)) { size_t w = bits / 8; if (!channels || channels > 16 || s.rate < 1000 || s.rate > 400000 || !((kind == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) || (kind == 3 && bits == 32))) return {}; size_t m = std::min(n, d.size() - at) / (w * channels); s.samples.resize(m * 2);
            for (size_t i = 0; i < m; i++) for (size_t c = 0; c < 2; c++) { size_t o = at + (i * channels + std::min(c, channels - 1)) * w; int v = bits == 8 ? (int(d[o]) - 128) * 256 : kind == 3 ? int(std::lround(std::clamp(std::isfinite(b.f32(o)) ? b.f32(o) : 0.f, -1.f, 1.f) * 32767)) : int16_t(b.u16(o + w - 2)); s.samples[i * 2 + c] = int16_t(v); } if (!m) return {}; return s; }
        p = at + n + (n & 1); } return {};
}
Sound resampled(const Sound& s, int rate) {
    if (s.rate < 1 || rate < 1 || s.samples.size() < 2) throw Problem("That sound is empty."); if (s.rate == rate) return s;
    // A smooth curve through the samples around each new one. Going down, it's wide enough to leave out what the slower speed can't hold.
    double k = double(s.rate) / rate, wide = std::max(1.0, k) * 16, cut = std::min(1.0, 1 / k) * 0.97; auto n = int64_t(s.samples.size() / 2), m = std::max<int64_t>(1, int64_t(double(n) / k)); Sound o; o.rate = rate; o.samples.resize(size_t(m) * 2); const double pi = 3.14159265358979323846;
    // The curve is worked out once, finely enough that nobody hears the steps.
    const int fine = 512; std::vector<float> curve(size_t(wide * fine) + 2); for (size_t i = 0; i < curve.size(); i++) { double x = double(i) / fine, w = std::min(1.0, x / wide), z = pi * x * cut; curve[i] = float((x < 1e-9 ? 1 : std::sin(z) / z) * cut * (0.42 + 0.5 * std::cos(pi * w) + 0.08 * std::cos(2 * pi * w))); }
    for (int64_t i = 0; i < m; i++) { double c = double(i) * k; float l = 0, r = 0, all = 0; for (auto j = std::max<int64_t>(0, int64_t(std::ceil(c - wide))); j < n && double(j) <= c + wide; j++) { float w = curve[size_t(std::abs(double(j) - c) * fine + 0.5)]; l += w * s.samples[size_t(j) * 2]; r += w * s.samples[size_t(j) * 2 + 1]; all += w; } if (std::abs(all) < 0.5f) all = 1; auto put = [&](float v) { return int16_t(std::lround(std::clamp(v / all, -32768.f, 32767.f))); }; o.samples[size_t(i) * 2] = put(l); o.samples[size_t(i) * 2 + 1] = put(r); }
    return o;
}

namespace {
struct Packed { Data bytes, states; };
Packed pack(const std::vector<int16_t>& x) {
    Adpcm s{x.empty() ? 0 : x[0], 0}; Packed o; o.bytes.resize((x.size() + 1) / 2);
    // Start with a step that suits the first samples.
    int first = 0; for (size_t i = 1; i < std::min<size_t>(x.size(), 33); i++) first = std::max(first, std::abs(x[i] - x[i - 1])); while (s.x < 88 && stepOf[s.x] * 2 < first) s.x++;
    for (size_t i = 0; i < x.size(); i++) {
        if (!(i & 4095)) { auto p = uint16_t(int16_t(s.p)); o.states.push_back(uint8_t(p)); o.states.push_back(uint8_t(p >> 8)); o.states.push_back(uint8_t(s.x)); }
        int step = stepOf[s.x], d = x[i] - s.p, c = 0; if (d < 0) { c = 8; d = -d; } if (d >= step) { c |= 4; d -= step; } if (d >= step >> 1) { c |= 2; d -= step >> 1; } if (d >= step >> 2) c |= 1;
        s.next(c); o.bytes[i / 2] |= uint8_t(c << (i & 1 ? 4 : 0));
    } return o;
}
std::vector<int16_t> one(const Sound& s, int side) { std::vector<int16_t> o(s.samples.size() / 2); for (size_t i = 0; i < o.size(); i++) { int l = s.samples[2 * i], r = s.samples[2 * i + 1]; o[i] = int16_t(side == 0 ? l : side == 1 ? r : (l + r) / 2); } return o; }
void set(Data& d, size_t at, uint32_t v) { for (size_t k = 0; k < 4; k++) d.at(at + k) = uint8_t(v >> 8 * k); }
void four(Data& d, size_t v) { for (int k = 0; k < 4; k++) d.push_back(uint8_t(v >> 8 * k)); }
void pad(Data& d) { d.resize((d.size() + 2047) / 2048 * 2048); }
void add(Data& d, const Data& x) { d.insert(d.end(), x.begin(), x.end()); }
}

Data replaceSound(const Data& file, size_t id, const Sound& s) {
    Blob b(file); size_t n = b.u32(0x10), table = 0x1C + 16 * n, start = b.u32(0x18); if (file.size() < 0x1C || b.u32(0) != 0x1C || id >= n || n >= 20000 || table >= start || start > file.size()) throw Problem("This sound file couldn't be read.");
    std::vector<size_t> at(n), size(n); for (size_t i = 0; i < n; i++) { at[i] = table + b.u32(0x1C + 16 * i); size[i] = b.u32(0x1C + 16 * i + 12); if (size[i] < 0x20 || at[i] + size[i] > start || start + size_t(b.u32(at[i])) > file.size()) throw Problem("This sound file couldn't be read."); }
    size_t o = at[id]; if (b.u32(o + 0x1C) == 0x200 && size[id] > 0x38) throw Problem("This one is kept in a format WinIV can't write."); auto mono = one(s, 2); if (mono.empty()) throw Problem("That sound is empty.");
    Data info = b.slice(o, std::min<size_t>(size[id], 0x38)), bytes; if (size[id] > 0x38) { auto p = pack(mono); bytes = std::move(p.bytes); set(info, 0xC, uint32_t(bytes.size())); set(info, 0x28, uint32_t(mono.size())); set(info, 0x34, uint32_t(p.states.size() / 3)); add(info, p.states); }
    else { for (auto v : mono) { bytes.push_back(uint8_t(v)); bytes.push_back(uint8_t(uint16_t(v) >> 8)); } set(info, 0xC, uint32_t(bytes.size())); } set(info, 0x10, uint32_t(mono.size())); if (b.u32(o + 0x14) != 0xFFFFFFFF) set(info, 0x14, 0);
    // The sounds lie behind the tables, each starting at a multiple of 2048.
    std::set<size_t> places; for (auto a : at) places.insert(b.u32(a)); Data data; std::map<size_t, size_t> moved;
    for (auto p = places.begin(); p != places.end(); ++p) { bool used = false; for (size_t i = 0; i < n && !used; i++) used = b.u32(at[i]) == *p && at[i] != o; if (!used) continue; auto q = std::next(p); pad(data); moved[*p] = data.size(); add(data, b.slice(start + *p, (q == places.end() ? file.size() - start : *q) - *p)); }
    pad(data); size_t mine = data.size(); add(data, bytes); pad(data);
    Data out = b.slice(0, table); std::map<size_t, size_t> put; for (size_t i = 0; i < n; i++) { if (!put.count(at[i])) { put[at[i]] = out.size() - table; Data x = at[i] == o ? info : b.slice(at[i], size[i]); set(x, 0, uint32_t(at[i] == o ? mine : moved.at(b.u32(at[i])))); set(x, 4, 0); add(out, x); } set(out, 0x1C + 16 * i, uint32_t(put[at[i]])); if (at[i] == o) set(out, 0x1C + 16 * i + 12, uint32_t(info.size())); }
    set(out, 8, uint32_t(out.size())); pad(out); set(out, 0x18, uint32_t(out.size())); add(out, data); return out;
}

std::optional<std::string> soundRoom(const std::string& text, const std::string& name, const Data& was, const Data& now) {
    Blob a(was), b(now); if (b.u32(0) != 0x1C) return {}; size_t head = b.u32(0x18), before = a.u32(0x18); if (now.size() > std::max<size_t>(was.size(), 2048) + (24u << 20)) throw Problem("This sound is too long for " + name + ": the game keeps all of it in memory.");
    std::string out = text, mark = "\\" + lower(name) + "<"; bool alone = lower(text).find(mark) != text.npos, any = false;
    for (size_t p = 0; (p = out.find("<Slot>", p)) != out.npos;) {
        size_t e = out.find("</Slot>", p); if (e == out.npos) break; auto slot = out.substr(p, e - p); auto number = [&](const std::string& tag, size_t& from, size_t& to) -> std::optional<size_t> { auto t = "<" + tag + " value=\""; from = slot.find(t); if (from == slot.npos) return {}; from += t.size(); to = slot.find('"', from); if (to == slot.npos || to == from || to - from > 10 || slot.find_first_not_of("0123456789", from) < to) return {}; return size_t(std::stoull(slot.substr(from, to - from))); };
        // A file with a room of its own only needs that one; the others share rooms, so every one that it fitted in so far has to do.
        bool own = lower(slot).find(mark) != slot.npos, shared = !alone && slot.find(">BANK<") != slot.npos && slot.find("<StaticBank") == slot.npos; size_t f, t; auto size = number("Size", f, t), top = number("MaxHeaderSize", f, t);
        if ((own || shared) && size && top && (own || (*size >= was.size() && *top >= before))) for (auto [tag, need] : {std::pair<const char*, size_t>{"Size", now.size()}, {"MaxHeaderSize", head}}) if (auto v = number(tag, f, t); v && *v < need) { slot.replace(f, t - f, std::to_string((need + 2047) / 2048 * 2048)); any = true; }
        out.replace(p, e - p, slot); p += slot.size();
    } if (!any) return {}; return out;
}

Data replaceTrack(const Data& file, const std::string& name, const Sound& s) {
    Blob b(file); size_t n = b.u32(0x24), blocks = b.u32(8), size = b.u32(12), ds = b.u32(0x2C), infos = 0x30 + 16 * n; if (!n || n >= 16 || !blocks || !size || ds < infos || ds >= file.size() || uint64_t(ds) + uint64_t(blocks) * size > file.size() + size) throw Problem("This sound file couldn't be read.");
    if (b.u32(infos + b.u32(0x30) + 0x1C) == 1) throw Problem("This recording is kept in a way WinIV can't replace yet."); size_t total = s.samples.size() / 2; if (!total) throw Problem("That sound is empty.");
    auto channel = [&](const char* side) { uint32_t h = sideName(name, side); for (size_t i = 0; i < n; i++) if (b.u32(0x30 + 16 * i + 8) == h) return int(i); return -1; }; int l = channel("_left"), r = channel("_right"); if (l < 0) l = 0; if (r < 0) r = n > 1 ? (l == 1 ? 0 : 1) : 0;
    std::vector<Packed> packed; for (size_t c = 0; c < n; c++) packed.push_back(pack(n == 1 ? one(s, 2) : int(c) == l ? one(s, 0) : int(c) == r ? one(s, 1) : std::vector<int16_t>(total))); size_t parts = (total + 4095) / 4096; auto head = [&](size_t m) { return (0x18 + 16 * n + 8 * n * m + 2047) / 2048 * 2048; };
    size_t most = 1; while (head(most + 1) + n * (most + 1) * 2048 <= size) most++; if (n == 2) most = std::min<size_t>(most, 123); if (blocks > 1) most = std::min<size_t>(most, b.u32(ds + b.u32(ds) + 4)); if (!most || head(most) + n * most * 2048 > size) throw Problem("This sound file couldn't be read."); size_t count = (parts + most - 1) / most;
    // The table of contents, with whatever the game keeps between the channels and the list of blocks.
    Data w = b.slice(0, infos); for (size_t c = 0; c < n; c++) { size_t o = infos + b.u32(0x30 + 16 * c), at = w.size(); set(w, 0x30 + 16 * c, uint32_t(at - infos)); set(w, 0x30 + 16 * c + 12, uint32_t(0x38 + packed[c].states.size())); auto x = b.slice(o, 0x38); if (x.size() != 0x38) throw Problem("This sound file couldn't be read."); set(x, 0xC, uint32_t(packed[c].bytes.size())); set(x, 0x10, uint32_t(total)); set(x, 0x28, uint32_t(total)); set(x, 0x34, uint32_t(parts)); add(w, x); add(w, packed[c].states); }
    size_t extra = b.u32(0x1C), list = b.u32(0); set(w, 0x1C, uint32_t(w.size())); if (b.u32(0x28) > 0 && extra < list && list < ds) add(w, b.slice(extra, list - extra)); set(w, 0, uint32_t(w.size())); for (size_t k = 0; k < count; k++) { four(w, k * most * 4096); four(w, size_t(s.rate)); }
    w.resize(w.size() + 8); pad(w); set(w, 8, uint32_t(count)); set(w, 0x2C, uint32_t(w.size()));
    for (size_t k = 0; k < count; k++) { size_t from = w.size(), m = std::min(most, parts - k * most), seek = 0x18 + 16 * n; for (size_t x : {size_t(0x18), size_t(0), seek, size_t(0), seek, size_t(0)}) four(w, x);
        for (size_t c = 0; c < n; c++) for (size_t x : {c * m, m, size_t(0), std::min(total, (k * most + m) * 4096) - k * most * 4096}) four(w, x); for (size_t c = 0; c < n; c++) for (size_t j = 0; j < m; j++) { size_t a = (k * most + j) * 4096; four(w, a); four(w, std::min(total, a + 4096) - 1); }
        w.resize(from + head(most)); for (auto& p : packed) { size_t a = k * most * 2048, e = std::min(p.bytes.size(), a + m * 2048), end = w.size() + m * 2048; w.insert(w.end(), p.bytes.begin() + ptrdiff_t(a), p.bytes.begin() + ptrdiff_t(e)); w.resize(end); } w.resize(from + size); }
    return w;
}
} // namespace iv
