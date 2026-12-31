// WinIV: a small reader and writer for JSON, which is how MacIV and WinIV keep scenes.
#pragma once
#include "core.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

namespace iv {
struct Json {
    enum class Is { none, yes, number, text, list, map } is = Is::none; bool on = false; double value = 0; std::string words; std::vector<Json> list; std::vector<std::pair<std::string, Json>> map;
    Json() = default; Json(bool b) : is(Is::yes), on(b) {} Json(double v) : is(Is::number), value(v) {} Json(float v) : is(Is::number), value(v) {} Json(int v) : is(Is::number), value(v) {} Json(std::string s) : is(Is::text), words(std::move(s)) {} Json(const char* s) : is(Is::text), words(s) {}
    static Json many(std::vector<Json> l = {}) { Json j; j.is = Is::list; j.list = std::move(l); return j; } static Json object() { Json j; j.is = Is::map; return j; } Json& put(const std::string& k, Json v) { map.emplace_back(k, std::move(v)); return *this; }
    /// What is under a name; nothing at all if there is none.
    const Json& operator[](const std::string& k) const { static const Json none; for (auto& [n, v] : map) if (n == k) return v; return none; } bool has(const std::string& k) const { return (*this)[k].is != Is::none; }
    /// Numbers from outside may be anything, so only sensible ones get through.
    double number(double other = 0) const { return is == Is::number && std::isfinite(value) && std::abs(value) < 1e9 ? value : other; } float real(float other = 0) const { return float(number(other)); } int whole(int other = 0) const { return int(number(other)); } std::string text(const std::string& other = "") const { return is == Is::text ? words : other; } bool yes(bool other = false) const { return is == Is::yes ? on : other; }
    std::string write() const {
        switch (is) { case Is::none: return "null"; case Is::yes: return on ? "true" : "false"; case Is::number: { char b[40]; if (!std::isfinite(value)) return "0"; snprintf(b, sizeof b, "%.9g", value); return b; } case Is::text: return quoted(words);
        case Is::list: { std::string o = "["; for (auto& x : list) o += (o.size() > 1 ? "," : "") + x.write(); return o + "]"; } case Is::map: { std::string o = "{"; for (auto& [k, v] : map) o += (o.size() > 1 ? "," : "") + quoted(k) + ":" + v.write(); return o + "}"; } } return "null";
    }
    static std::optional<Json> read(const std::string& s) { size_t p = 0; Json o; if (!take(s, p, o, 0)) return {}; blank(s, p); if (p != s.size()) return {}; return o; }
private:
    static std::string quoted(const std::string& s) { std::string o = "\""; for (char c : s) { if (c == '"' || c == '\\') { o += '\\'; o += c; } else if (static_cast<unsigned char>(c) < 32) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; } else o += c; } return o + "\""; }
    static void blank(const std::string& s, size_t& p) { while (p < s.size() && (s[p] == ' ' || s[p] == '\n' || s[p] == '\r' || s[p] == '\t')) p++; }
    static bool word(const std::string& s, size_t& p, const char* w) { std::string x = w; if (s.compare(p, x.size(), x)) return false; p += x.size(); return true; }
    static void utf8(std::string& o, uint32_t c) { if (c < 0x80) o += char(c); else if (c < 0x800) { o += char(0xC0 | c >> 6); o += char(0x80 | (c & 63)); } else if (c < 0x10000) { o += char(0xE0 | c >> 12); o += char(0x80 | (c >> 6 & 63)); o += char(0x80 | (c & 63)); } else { o += char(0xF0 | c >> 18); o += char(0x80 | (c >> 12 & 63)); o += char(0x80 | (c >> 6 & 63)); o += char(0x80 | (c & 63)); } }
    static bool string(const std::string& s, size_t& p, std::string& o) {
        if (p >= s.size() || s[p] != '"') return false; p++; auto hex = [&](uint32_t& c) { if (p + 4 > s.size()) return false; char* e = nullptr; auto h = s.substr(p, 4); c = uint32_t(std::strtoul(h.c_str(), &e, 16)); if (*e) return false; p += 4; return true; };
        while (p < s.size() && s[p] != '"') { char c = s[p++]; if (c != '\\') { o += c; continue; } if (p >= s.size()) return false; switch (c = s[p++]) { case 'n': o += '\n'; break; case 't': o += '\t'; break; case 'r': o += '\r'; break; case 'b': o += '\b'; break; case 'f': o += '\f'; break; case 'u': { uint32_t a = 0, b = 0; if (!hex(a)) return false; if (a >= 0xD800 && a < 0xDC00) { if (!word(s, p, "\\u") || !hex(b) || b < 0xDC00 || b > 0xDFFF) return false; a = 0x10000 + ((a - 0xD800) << 10) + (b - 0xDC00); } else if (a >= 0xDC00 && a < 0xE000) return false; utf8(o, a); break; } default: o += c; } }
        if (p >= s.size()) return false; p++; return true;
    }
    static bool take(const std::string& s, size_t& p, Json& o, int depth) {
        if (depth > 40) return false; blank(s, p); if (p >= s.size()) return false; char c = s[p];
        if (c == '"') { o.is = Is::text; return string(s, p, o.words); } if (c == 't') { o = Json(true); return word(s, p, "true"); } if (c == 'f') { o = Json(false); return word(s, p, "false"); } if (c == 'n') return word(s, p, "null");
        if (c == '[') { o.is = Is::list; p++; blank(s, p); if (p < s.size() && s[p] == ']') { p++; return true; } for (;;) { o.list.emplace_back(); if (!take(s, p, o.list.back(), depth + 1)) return false; blank(s, p); if (p >= s.size()) return false; if (s[p] == ',') { p++; continue; } if (s[p] != ']') return false; p++; return true; } }
        if (c == '{') { o.is = Is::map; p++; blank(s, p); if (p < s.size() && s[p] == '}') { p++; return true; } for (;;) { blank(s, p); std::string k; if (!string(s, p, k)) return false; blank(s, p); if (p >= s.size() || s[p] != ':') return false; p++; o.map.emplace_back(k, Json()); if (!take(s, p, o.map.back().second, depth + 1)) return false; blank(s, p); if (p >= s.size()) return false; if (s[p] == ',') { p++; continue; } if (s[p] != '}') return false; p++; return true; } }
        size_t e = p; while (e < s.size() && (std::isdigit(static_cast<unsigned char>(s[e])) || s[e] == '-' || s[e] == '+' || s[e] == '.' || s[e] == 'e' || s[e] == 'E')) e++; if (e == p) return false; char* z = nullptr; auto n = s.substr(p, e - p); o = Json(std::strtod(n.c_str(), &z)); if (*z) return false; p = e; return true;
    }
};
} // namespace iv
