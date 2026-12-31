// The steps in a package that change an XML file. They cut and paste in the file's own text, so spaces, comments and order survive.
#include "mods.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cmath>

namespace iv {
namespace {
bool blank(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
std::string trim(const std::string& s) { size_t a = 0, b = s.size(); while (a < b && blank(s[a])) a++; while (b > a && blank(s[b - 1])) b--; return s.substr(a, b - a); }
std::string safe(const std::string& s) { std::string o; for (char c : s) o += c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '&' ? "&amp;" : c == '"' ? "&quot;" : c == '\'' ? "&apos;" : std::string(1, c); return o; }

/// Something a path can point at: an element, one of its attributes, or its words.
struct Spot { const Xml* e; std::string attr; bool words = false; };

/// The part of XPath that packages use: /a/b, //b, *, ., .., @x, text(), and [ ] with places, comparisons, and, or, not, contains and starts-with.
struct Paths {
    const Xml& doc; std::map<const Xml*, const Xml*> up;
    explicit Paths(const Xml& d) : doc(d) { climb(d); }
    void climb(const Xml& x) { for (auto& k : x.kids) { up[&k] = &x; climb(k); } }

    static std::string whole(const Xml& x) { std::string o = x.text; for (auto& k : x.kids) o += whole(k); return o; }
    static std::string value(const Spot& s) { return !s.attr.empty() ? s.e->attr(s.attr.c_str()) : s.words ? s.e->text : whole(*s.e); }

    struct Value { enum { spots, text, number, truth } is = text; std::vector<Spot> list; std::string s; double n = 0; bool b = false;
        bool yes() const { return is == spots ? !list.empty() : is == text ? !s.empty() : is == number ? n != 0 : b; }
        std::string str() const { return is == spots ? (list.empty() ? "" : value(list[0])) : s; } };

    struct Reader { const std::string& t; size_t i = 0;
        [[noreturn]] static void lost() { throw Problem("a path WinIV can't read"); }
        void space() { while (i < t.size() && blank(t[i])) i++; }
        bool take(const char* w) { space(); size_t n = strlen(w); if (t.compare(i, n, w)) return false; i += n; return true; }
        static bool letter(char c) { return isalnum(uint8_t(c)) || c == '_' || c == '-' || c == '.' || c == ':' || uint8_t(c) > 127; }
        /// A whole word such as "and", not the start of a longer one.
        bool word(const char* w) { space(); size_t n = strlen(w); if (t.compare(i, n, w) || (i + n < t.size() && letter(t[i + n]))) return false; i += n; return true; }
        std::string name() { size_t a = i; while (i < t.size() && letter(t[i])) i++; if (i == a) lost(); return t.substr(a, i - a); }
        void end() { space(); if (i != t.size()) lost(); }
    };

    void below(const Xml* x, std::vector<const Xml*>& o) const { o.push_back(x); for (auto& k : x->kids) below(&k, o); }

    std::vector<Spot> path(Reader& r, const Spot& here, int depth) const {
        std::vector<Spot> now{here}; r.space(); bool deep = false; if (r.take("//")) { now = {{&doc, ""}}; deep = true; } else if (r.take("/")) now = {{&doc, ""}};
        while (true) {
            r.space(); std::vector<Spot> from, next;
            for (auto& s : now) { if (!s.attr.empty() || s.words) continue; if (!deep) { from.push_back(s); continue; } std::vector<const Xml*> all; below(s.e, all); for (auto x : all) if (std::none_of(from.begin(), from.end(), [&](auto& f) { return f.e == x; })) from.push_back({x, ""}); }
            enum { child, self, parent, attribute, words } how = child; std::string want;
            if (r.take("..")) how = parent; else if (r.take(".")) how = self; else if (r.take("@")) { how = attribute; want = r.take("*") ? "*" : r.name(); } else if (r.take("*")) want = "*"; else { want = r.name(); if (want == "text" && r.take("(")) { if (!r.take(")")) Reader::lost(); how = words; } else if (want.find("::") != want.npos || (r.i < r.t.size() && r.t[r.i] == '(')) Reader::lost(); }
            // What is in brackets counts for each parent by itself.
            size_t brackets = r.i, after = r.i;
            for (auto& s : from) {
                std::vector<Spot> got; if (how == self) got.push_back(s); else if (how == parent) { if (auto u = up.find(s.e); u != up.end()) got.push_back({u->second, ""}); } else if (how == words) { if (!trim(s.e->text).empty()) got.push_back({s.e, "", true}); } else if (how == attribute) { for (auto& [k, v] : s.e->with) if (want == "*" || k == want) got.push_back({s.e, k}); } else for (auto& k : s.e->kids) if (want == "*" || k.name == want) got.push_back({&k, ""});
                r.i = brackets; filter(r, got, depth); after = r.i; for (auto& g : got) next.push_back(g);
            }
            if (from.empty()) { std::vector<Spot> none; r.i = brackets; filter(r, none, depth); after = r.i; }
            r.i = after; now = next; deep = false; if (r.take("//")) deep = true; else if (!r.take("/")) return now;
        }
    }
    void filter(Reader& r, std::vector<Spot>& got, int depth) const {
        while (r.take("[")) { size_t start = r.i, stop = start; std::vector<Spot> kept; if (got.empty()) { any(r, {&doc, ""}, 1, 1, depth + 1); stop = r.i; }
            for (size_t k = 0; k < got.size(); k++) { r.i = start; auto v = any(r, got[k], k + 1, got.size(), depth + 1); stop = r.i; if (v.is == Value::number ? v.n == double(k + 1) : v.yes()) kept.push_back(got[k]); }
            r.i = stop; if (!r.take("]")) Reader::lost(); got = kept; }
    }
    static Value truth(bool b) { Value v; v.is = Value::truth; v.b = b; return v; }
    static Value number(double n) { Value v; v.is = Value::number; v.n = n; return v; }
    Value any(Reader& r, const Spot& s, size_t at, size_t of, int depth) const { if (depth > 40) Reader::lost(); auto v = all(r, s, at, of, depth); while (r.word("or")) { auto w = all(r, s, at, of, depth); v = truth(v.yes() || w.yes()); } return v; }
    Value all(Reader& r, const Spot& s, size_t at, size_t of, int depth) const { auto v = same(r, s, at, of, depth); while (r.word("and")) { auto w = same(r, s, at, of, depth); v = truth(v.yes() && w.yes()); } return v; }
    static double toNumber(const std::string& s) { auto t = trim(s); char* e; double d = std::strtod(t.c_str(), &e); return t.empty() || *e ? std::nan("") : d; }
    Value same(Reader& r, const Spot& s, size_t at, size_t of, int depth) const {
        auto a = one(r, s, at, of, depth); int how = r.take("!=") ? 1 : r.take("<=") ? 2 : r.take(">=") ? 3 : r.take("=") ? 0 : r.take("<") ? 4 : r.take(">") ? 5 : -1; if (how < 0) return a; auto b = one(r, s, at, of, depth);
        if (a.is == Value::truth || b.is == Value::truth) return truth(how == 1 ? a.yes() != b.yes() : how == 0 ? a.yes() == b.yes() : false);
        // With several things on a side, one that fits is enough.
        auto side = [](const Value& v) { std::vector<std::string> o; if (v.is == Value::spots) for (auto& x : v.list) o.push_back(value(x)); else o.push_back(v.s); return o; }; bool sums = how > 1 || a.is == Value::number || b.is == Value::number;
        for (auto& x : side(a)) for (auto& y : side(b)) { if (!sums) { if ((x == y) == (how == 0)) return truth(true); continue; } double p = a.is == Value::number ? a.n : toNumber(x), q = b.is == Value::number ? b.n : toNumber(y); if (how == 0 ? p == q : how == 1 ? p != q : how == 2 ? p <= q : how == 3 ? p >= q : how == 4 ? p < q : p > q) return truth(true); }
        return truth(false);
    }
    Value one(Reader& r, const Spot& s, size_t at, size_t of, int depth) const {
        r.space(); if (r.i >= r.t.size()) Reader::lost(); char c = r.t[r.i]; Value v;
        if (c == '"' || c == '\'') { size_t e = r.t.find(c, r.i + 1); if (e == r.t.npos) Reader::lost(); v.s = r.t.substr(r.i + 1, e - r.i - 1); r.i = e + 1; return v; }
        if (isdigit(uint8_t(c)) || (c == '-' && r.i + 1 < r.t.size() && isdigit(uint8_t(r.t[r.i + 1])))) { size_t a = r.i++; while (r.i < r.t.size() && (isdigit(uint8_t(r.t[r.i])) || r.t[r.i] == '.')) r.i++; return number(toNumber(r.t.substr(a, r.i - a))); }
        if (r.take("(")) { v = any(r, s, at, of, depth + 1); if (!r.take(")")) Reader::lost(); return v; }
        auto call = [&](const char* n) { size_t k = r.i; if (r.word(n) && r.take("(")) return true; r.i = k; return false; }; auto close = [&] { if (!r.take(")")) Reader::lost(); };
        if (call("last")) { close(); return number(double(of)); } if (call("position")) { close(); return number(double(at)); }
        if (call("not")) { v = any(r, s, at, of, depth + 1); close(); return truth(!v.yes()); }
        if (call("name")) { close(); v.s = s.attr.empty() ? s.e->name : s.attr; return v; }
        if (call("normalize-space")) { std::string w = value(s); r.space(); if (r.i < r.t.size() && r.t[r.i] != ')') w = any(r, s, at, of, depth + 1).str(); close(); bool gap = false; for (char x : trim(w)) { if (blank(x)) { gap = true; continue; } if (gap) v.s += ' '; gap = false; v.s += x; } return v; }
        for (const char* n : {"contains", "starts-with"}) if (call(n)) { auto a = any(r, s, at, of, depth + 1); if (!r.take(",")) Reader::lost(); auto b = any(r, s, at, of, depth + 1); close(); return truth(n[0] == 'c' ? a.str().find(b.str()) != std::string::npos : a.str().compare(0, b.str().size(), b.str()) == 0); }
        v.is = Value::spots; v.list = path(r, s, depth + 1); return v;
    }
    std::vector<Spot> find(const std::string& p) const { Reader r{p}; auto o = path(r, {&doc, ""}, 0); r.end(); return o; }
};
/// XML is UTF-8 unless it says otherwise.
bool isLatin(const std::string& s) { auto h = lower(s.substr(0, 200)); auto e = h.find("?>"); h = h.substr(0, e == h.npos ? 0 : e); return h.find("iso-8859-1") != h.npos || h.find("windows-1252") != h.npos; }
std::string narrow(const std::string& s) { std::string o; for (size_t i = 0; i < s.size(); i++) { uint8_t c = uint8_t(s[i]); if (c < 0x80) o += char(c); else if ((c == 0xC2 || c == 0xC3) && i + 1 < s.size()) o += char(uint8_t((c & 3) << 6 | (uint8_t(s[++i]) & 63))); else throw Problem("has a letter that file can't hold"); } return o; }
}

std::string xmlSteps(const std::string& old, const Xml& steps, const std::string& list, std::vector<std::string>& missed) {
    auto read = [](const std::string& s) { Xml doc; doc.kids.push_back(Xml::read(s)); size_t i = doc.kids[0].to; while (i < s.size()) { if (blank(s[i])) { i++; continue; } bool note = s.compare(i, 4, "<!--") == 0; if (!note && s.compare(i, 2, "<?")) throw Problem("two roots"); i = s.find(note ? "-->" : "?>", i); if (i == s.npos) throw Problem("open end"); i += note ? 3 : 2; } return doc; }; std::string now = old; Xml doc; try { doc = read(now); } catch (const Problem&) { throw Problem("can't be read as XML"); } bool latin = isLatin(old);
    for (auto& c : steps.kids) {
        auto where = c.attr("xpath"); auto miss = [&](const std::string& s) { missed.push_back(s); }; if (c.name != "add" && c.name != "replace" && c.name != "remove") { miss("a \"" + c.name + "\" step, which WinIV doesn't know"); continue; }
        Paths paths(doc); std::vector<Spot> hits; try { hits = paths.find(where); } catch (const Problem& e) { miss(where + " (" + e.what() + ")"); continue; } if (hits.empty() || hits[0].e == &doc) { miss("nothing at " + where); continue; }
        const Spot& at = hits[0]; const Xml& e = *at.e; bool element = at.attr.empty() && !at.words, root = paths.up[&e] == &doc; auto fresh = trim(list.substr(c.in, c.out - c.in)), words = safe(c.text); if (latin) { fresh = narrow(fresh); words = narrow(words); }
        // The line break and spaces that stand before an element, so that a new one lines up with it.
        auto lead = [&](const Xml& x) { size_t a = x.from; while (a && blank(now[a - 1])) a--; return now.substr(a, x.from - a); }; std::string next = now; auto cut = [&](size_t a, size_t b, const std::string& s) { next.replace(a, b - a, s); };
        if (c.name == "add") {
            auto how = lower(c.attr("append")); if (!element) { miss("nothing can go into " + where); continue; }
            if (how == "before" || how == "after") { if (root) { miss("nothing can go beside " + where); continue; } if (how == "before") cut(e.from, e.from, fresh + lead(e)); else cut(e.to, e.to, lead(e) + fresh); }
            else if (e.in == e.out && now[e.in] == '/') cut(e.in, e.to, ">" + fresh + "</" + e.name + ">");
            else if (e.kids.empty()) cut(how == "first" ? e.in : e.out, how == "first" ? e.in : e.out, fresh);
            else if (how == "first") cut(e.kids[0].from, e.kids[0].from, fresh + lead(e.kids[0])); else cut(e.kids.back().to, e.kids.back().to, lead(e.kids.back()) + fresh);
        } else if (!at.attr.empty()) { auto [a, b] = e.spots.at(at.attr); if (c.name == "replace") cut(a, b, words); else { a = now.rfind(at.attr, a - 2); while (a && blank(now[a - 1])) a--; cut(a, b + 1, ""); } }
        else if (at.words) { if (!e.kids.empty()) { miss(where + " (words between elements)"); continue; } cut(e.in, e.out, c.name == "replace" ? fresh : ""); }
        else if (c.name == "replace") cut(e.from, e.to, fresh);
        else { if (root) { miss(where + " can't be removed"); continue; } cut(e.from - lead(e).size(), e.to, ""); }
        // It still has to be a proper file afterwards.
        try { auto d = read(next); now = next; doc = std::move(d); } catch (const Problem&) { miss(c.name + " at " + where + " (the file would be damaged)"); }
    }
    return now;
}
} // namespace iv
