// The game's compiler moved pieces of one part all over the file, so a part is what can be reached from its start, not what stands there.
#include "more.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#endif

namespace iv {
/// Parts go deep into each other, so this needs more room than a usual thread has.
static void deep(const std::function<void()>& f) {
    std::exception_ptr bad; struct Box { const std::function<void()>& f; std::exception_ptr& bad; } b{f, bad};
#ifdef _WIN32
    HANDLE t = CreateThread(nullptr, 256u << 20, [](void* p) -> DWORD { auto& b = *static_cast<Box*>(p); try { b.f(); } catch (...) { b.bad = std::current_exception(); } return 0; }, &b, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr); if (!t) throw Problem("There's no room to read this script."); WaitForSingleObject(t, INFINITE); CloseHandle(t);
#else
    pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 256u << 20); pthread_t t; int e = pthread_create(&t, &a, [](void* p) -> void* { auto& b = *static_cast<Box*>(p); try { b.f(); } catch (...) { b.bad = std::current_exception(); } return nullptr; }, &b); pthread_attr_destroy(&a); if (e) throw Problem("There's no room to read this script."); pthread_join(t, nullptr);
#endif
    if (bad) std::rethrow_exception(bad);
}
namespace {
using S = std::string; using Lines = std::vector<S>; using Maybe = std::optional<int>;
bool starts(const S& s, const S& p) { return s.compare(0, p.size(), p) == 0; }
bool ends(const S& s, const S& p) { return s.size() >= p.size() && s.compare(s.size() - p.size(), p.size(), p) == 0; }
bool has(const S& s, const char* p) { return s.find(p) != S::npos; }
Maybe whole(const S& s) { int v = 0; auto b = s.data(), e = b + s.size(); if (b != e && *b == '+') b++; auto r = std::from_chars(b, e, v); if (b == e || r.ec != std::errc() || r.ptr != e) return {}; return v; }
S join(const Lines& l, const char* by) { S o; for (size_t i = 0; i < l.size(); i++) { if (i) o += by; o += l[i]; } return o; }
S trim(const S& s) { auto a = s.find_first_not_of(' '); return a == S::npos ? "" : s.substr(a, s.find_last_not_of(' ') - a + 1); }

class Reader {
    struct Step { int at, op; int64_t a; int b, size; S text; std::vector<std::pair<int, int>> cases; };
    struct End { enum K { leave, go, test, pick } k = leave; S what; int a = 0, b = 0; std::vector<std::pair<int, int>> cases; };
    struct Block { Lines lines; End end; std::vector<int> next; };
    struct Head { int takes = 0, gives = 0; };
    struct Loop { std::set<int> body; Maybe exit; };
    std::vector<Step> steps; std::unordered_map<int, int> byAt; std::map<int, Head> heads; std::vector<int> order; const Lookup& model; const WordLookup& words; int takes = 0;
    std::unordered_map<int, Block> blocks; std::unordered_map<int, int> after, rank; std::map<int, Loop> loops; std::set<int> done, wanted;
public:
    Lines out; int lost = 0; size_t parts() const { return order.size(); }
    Reader(const Data& c, const Lookup& m, const WordLookup& w) : model(m), words(w) {
        auto u = [&](size_t i) { return i < c.size() ? int(c[i]) : 0; }; auto four = [&](size_t i) { return uint32_t(u(i)) | uint32_t(u(i + 1)) << 8 | uint32_t(u(i + 2)) << 16 | uint32_t(u(i + 3)) << 24; };
        for (size_t i = 0; i < c.size();) { int o = u(i), at = int(i); Step s{at, o, 0, 0, 1, {}, {}};
            if (o == 34 || o == 35 || o == 36 || o == 46 || o == 42) { s.a = four(i + 1); s.size = 5; } else if (o == 40) { s.op = 41; s.a = int16_t(four(i + 1) & 0xFFFF); s.size = 3; } else if (o == 41) { s.a = int32_t(four(i + 1)); s.size = 5; } else if (o == 45) { s.a = four(i + 3); s.b = u(i + 1) << 8 | u(i + 2); s.size = 7; }
            else if (o == 47) { s.a = u(i + 1); s.b = u(i + 2) | u(i + 3) << 8; s.size = 4; } else if (o == 48) { s.a = u(i + 1); s.b = u(i + 2); s.size = 3; } else if (o == 66) { int n = u(i + 1); s.a = n; s.size = 2 + 8 * n; for (int k = 0; k < n; k++) s.cases.push_back({int32_t(four(i + 2 + 8 * size_t(k))), int(four(i + 6 + 8 * size_t(k)))}); }
            else if (o == 67) { size_t n = size_t(u(i + 1)), e = std::min(c.size(), i + 2 + n); s.size = int(2 + n); for (size_t k = i + 2; k < e && c[k]; k++) s.text += char(c[k]); } else if (o >= 80) { s.op = 41; s.a = o - 96; } else { s.a = u(i + 1); s.size = o >= 69 && o <= 72 ? 2 : 1; }
            byAt[at] = int(steps.size()); i += size_t(s.size); steps.push_back(std::move(s)); }
        for (auto& s : steps) if (s.op == 47) { order.push_back(s.at); heads[s.at] = {int(s.a), 0}; }
        for (int a : order) heads[a].gives = gives(byAt[a]);
        for (size_t k = 0; k < order.size(); k++) { int a = order[k]; Head h = heads[a]; if (k) out.push_back(""); S t = name(a) + "("; for (int i = 0; i < h.takes; i++) t += (i ? ", arg" : "arg") + std::to_string(i); out.push_back(t + ")" + (h.gives > 0 ? "  // gives back " + (h.gives == 1 ? S("a value") : std::to_string(h.gives) + " values") : "") + " {"); part(byAt[a], h.takes); out.push_back("}"); }
    }
private:
    Maybe find(int64_t at) const { auto i = byAt.find(int(at)); if (at > INT32_MAX || i == byAt.end()) return {}; return i->second; }
    std::vector<int> follow(int i) const { auto& s = steps[size_t(i)]; std::vector<int> n; if (size_t(i) + 1 < steps.size()) n.push_back(i + 1); if (s.op == 48 || s.op == 79) return {}; if (s.op == 34) { auto t = find(s.a); return t ? std::vector<int>{*t} : std::vector<int>{}; } if (s.op == 35 || s.op == 36) { if (auto t = find(s.a)) n.push_back(*t); } if (s.op == 66) for (auto& c : s.cases) if (auto t = find(c.second)) n.push_back(*t); return n; }
    int gives(int i) const { std::set<int> seen{i}; std::vector<int> todo{i}; while (!todo.empty()) { int k = todo.back(); todo.pop_back(); if (steps[size_t(k)].op == 48) return steps[size_t(k)].b; for (int n : follow(k)) if (seen.insert(n).second) todo.push_back(n); } return 0; }
    S name(int64_t a) const { return a == order.front() ? "main" : "part_" + std::to_string(a); }
    S local(int n) const { return n < takes ? "arg" + std::to_string(n) : "v" + std::to_string(n - takes - 2 < 0 ? n : n - takes - 2); }
    static S at(const S& a) { return starts(a, "&") ? a.substr(1) : has(a, " ") ? "*(" + a + ")" : "*" + a; }
    static bool balanced(const S& s) { int d = 0; for (char c : s) { if (c == '(' || c == '[') d++; else if (c == ')' || c == ']') d--; else if (c == ' ' && !d) return false; } return true; }
    static S plain(const S& s) { return has(s, " ") && !(ends(s, ")") && !starts(s, "(") && balanced(s)) && !starts(s, "\"") ? "(" + s + ")" : s; }
    static const char* sign(int o) { static const std::map<int, const char*> m{{1, "+"}, {2, "-"}, {3, "*"}, {4, "/"}, {5, "%"}, {8, "=="}, {9, "!="}, {10, ">"}, {11, ">="}, {12, "<"}, {13, "<="}, {14, "+"}, {15, "-"}, {16, "*"}, {17, "/"}, {18, "%"}, {20, "=="}, {21, "!="}, {22, ">"}, {23, ">="}, {24, "<"}, {25, "<="}, {31, "&&"}, {32, "||"}, {33, "^"}}; return m.at(o); }
    static S number(float f) { char b[64]; if (f == std::round(f) && std::fabs(f) < 1e7f) { snprintf(b, sizeof b, "%.1f", double(f)); return b; } auto r = std::to_chars(b, b + sizeof b, f); return S(b, r.ptr); }
    static S flip(const S& s) {
        if (!has(s, "&&") && !has(s, "||")) for (auto [a, b] : {std::pair{" == ", " != "}, {" != ", " == "}}) { size_t p = s.find(a); if (p != S::npos && s.find(a, p + 4) == S::npos) { S t = s; return t.replace(p, 4, b); } }
        return starts(s, "!") && !has(s, " ") ? s.substr(1) : has(s, " ") ? "!(" + s + ")" : "!" + s;
    }
    S value(int64_t v) const { if (std::llabs(v) > 65535 && model) if (auto n = model(uint32_t(v))) return "`" + *n + "`"; return std::to_string(v); }

    std::pair<Block, Lines> run(int from, const std::set<int>& stops, Lines st) {
        size_t i = size_t(from); Block b; auto say = [&](S s) { b.lines.push_back(std::move(s)); }; auto pop = [&]() -> S { if (st.empty()) { lost++; return "?"; } S l = st.back(); st.pop_back(); return l; };
        auto many = [&](int n) { size_t w = size_t(std::max(0, n)), g = w > st.size() ? w - st.size() : 0; lost += int(g); Lines r(g, "?"); r.insert(r.end(), st.end() - std::ptrdiff_t(w - g), st.end()); st.resize(st.size() - (w - g)); return r; };
        auto field = [](const S& a, int n) { return n ? a + "." + std::to_string(n) : a; }; auto called = [&](const S& c, int g, const S& note = "") { if (!g) say(c + note); else if (g == 1) st.push_back(c); else { say("r = " + c); for (int k = 0; k < g; k++) st.push_back(field("r", k)); } };
        auto index = [&](const char* p) { S n = pop(); st.push_back(S("&") + p + (whole(n) ? n : "[" + n + "]")); };
        while (i < steps.size()) { auto& s = steps[i]; int o = s.op;
            if (o == 0) {}
            else if ((o >= 1 && o <= 5) || (o >= 8 && o <= 18) || (o >= 20 && o <= 25) || (o >= 31 && o <= 33)) { S y = pop(), a = pop(); auto n = whole(y); if (o == 1 && (starts(a, "&") || starts(a, "arg")) && !has(a, " ") && n && *n >= 0 && *n % 4 == 0) st.push_back(field(a, *n / 4)); else st.push_back(plain(a) + " " + sign(o) + " " + plain(y)); }
            else if (o == 6) st.push_back(flip(pop())); else if (o == 7 || o == 19) { S a = pop(); st.push_back(has(a, " ") ? "-(" + a + ")" : "-" + a); }
            else if (o >= 26 && o <= 29) { auto y = many(3), a = many(3); const char* g[] = {" + ", " - ", " * ", " / "}; for (size_t k = 0; k < 3; k++) st.push_back(plain(a[k]) + g[o - 26] + plain(y[k])); }
            else if (o == 30) { for (auto& a : many(3)) st.push_back("-" + plain(a)); }
            else if (o == 37) st.push_back("float(" + pop() + ")"); else if (o == 38) st.push_back("int(" + pop() + ")"); else if (o == 39) { S a = pop(); st.insert(st.end(), 3, a); } else if (o == 41) st.push_back(value(s.a));
            else if (o == 42) { uint32_t v = uint32_t(s.a); float f; std::memcpy(&f, &v, 4); st.push_back(number(f)); } else if (o == 43) { S a = pop(); st.insert(st.end(), 2, a); } else if (o == 44) { S a = pop(); if (ends(a, ")")) say(a); }
            else if (o == 45) { uint32_t h = uint32_t(s.a); auto t = commandName(h); char q[24]; snprintf(q, sizeof q, "command_%08X", h); auto args = many(s.b >> 8); S note; if (words) for (auto& a : args) if (starts(a, "\"") && a.size() > 3) if (auto w = words(a.substr(1, a.size() - 2))) { S x = *w; std::replace(x.begin(), x.end(), '\n', ' '); if (x.size() > 120) { size_t e = 120; while (e && (x[e] & 0xC0) == 0x80) e--; x.resize(e); } note = "  // " + x; break; } called(S(t ? t : q) + "(" + join(args, ", ") + ")", s.b & 255, note); }
            else if (o == 46) { auto p = heads.find(int(s.a)); if (p == heads.end()) lost++; Head h = p == heads.end() ? Head{} : p->second; auto a = many(h.takes); called(name(s.a) + "(" + join(a, ", ") + ")", h.gives); }
            else if (o == 48) { auto r = many(s.b); lost += int(st.size()); say(r.empty() ? "return" : "return " + join(r, ", ")); return {b, {}}; }
            else if (o == 49 || o == 76) st.push_back(at(pop())); else if (o == 50 || o == 77) { S a = pop(), v = pop(); say(at(a) + " = " + v); } else if (o == 51) { S v = pop(), a = pop(); say(at(a) + " = " + v); st.push_back(a); }
            else if (o == 52) { S a = pop(); int n = whole(pop()).value_or(0); if (n <= 0 || n > 512) lost++; else for (int k = 0; k < n; k++) st.push_back(field(at(a), k)); }
            else if (o == 53) { S a = pop(); int n = whole(pop()).value_or(0); if (n <= 0 || n > 512) lost++; else { auto v = many(n); say(at(a) + " = " + (n == 1 ? v[0] : "{" + join(v, ", ") + "}")); } }
            else if (o >= 54 && o <= 61) st.push_back("&" + local(o - 54)); else if (o == 62) { S n = pop(); auto w = whole(n); st.push_back("&" + (w ? local(*w) : "v[" + n + "]")); } else if (o == 63) index("s"); else if (o == 64) index("g");
            else if (o == 65) { S a = pop(); pop(); S n = pop(); st.push_back(a + "[" + n + "]"); } else if (o == 67) st.push_back("\"" + s.text + "\""); else if (o == 68) st.push_back("&NOTHING");
            else if (o >= 69 && o <= 72) { S a = pop(), v = pop(); say(at(a) + (o == 69 ? " = " + v : o == 70 ? " = text(" + v + ")" : o == 71 ? " += " + v : " += text(" + v + ")")); }
            else if (o == 75) { S a = pop(); pop(); int n = whole(pop()).value_or(0); if (n <= 0 || n > 512) lost++; else { auto v = many(n); say(at(a) + " = {" + join(v, ", ") + "}"); } } else if (o == 78) { pop(); pop(); st.push_back(pop()); }
            else if (o == 73) st.push_back("-1"); else if (o == 74) say("throw " + pop()); else if (o == 79) { say("abort"); return {b, {}}; }
            else if (o == 34) { if (auto t = find(s.a)) { b.end.k = End::go; b.end.a = *t; b.next = {*t}; } else lost++; return {b, st}; }
            else if (o == 35 || o == 36) { S c = pop(); auto t = find(s.a); if (!t || i + 1 >= steps.size()) { lost++; return {b, st}; } int n = int(i) + 1; b.end = {End::test, c, o == 35 ? n : *t, o == 35 ? *t : n, {}}; if (*t == n) { b.next = {*t}; b.end = {End::go, "", *t, 0, {}}; } else b.next = {n, *t}; return {b, st}; }
            else if (o == 66) { S v = pop(); b.end = {End::pick, v, int(i) + 1, 0, {}}; auto add = [&](int t) { if (std::find(b.next.begin(), b.next.end(), t) == b.next.end()) b.next.push_back(t); }; for (auto& c : s.cases) if (auto t = find(c.second)) { b.end.cases.push_back({c.first, *t}); add(*t); } if (i + 1 < steps.size()) add(int(i) + 1); return {b, st}; }
            else { say("step_" + std::to_string(o)); lost++; }
            i++; if (stops.count(int(i))) { b.end = {End::go, "", int(i), 0, {}}; b.next = {int(i)}; return {b, st}; } }
        return {b, st};
    }
    bool rules(const std::unordered_map<int, int>& above, int a, int b) const { for (int k = b; k != -1;) { if (k == a) return true; auto i = above.find(k); k = i == above.end() ? -1 : i->second; } return false; }
    template <class F> std::unordered_map<int, int> tree(const std::vector<int>& list, F up, const std::set<int>& roots) { // -1 stands above everything
        std::unordered_map<int, int> d, r; for (size_t i = 0; i < list.size(); i++) r[list[i]] = int(i); for (int k : roots) d[k] = -1;
        auto meet = [&](int a, int b) { while (a != b) { if (a == -1 || b == -1) return -1; if (r[a] > r[b]) a = d[a]; else b = d[b]; } return a; };
        for (bool more = true; more;) { more = false; for (int k : list) { if (roots.count(k)) continue; Maybe n; for (int p : up(k)) if (d.count(p)) n = n ? meet(*n, p) : p; if (n) { auto i = d.find(k); if (i == d.end() || i->second != *n) { d[k] = *n; more = true; } } } } return d;
    }
    void part(int head, int n) {
        takes = n; int first = head + 1; if (size_t(first) >= steps.size()) return;
        std::set<int> seen{first}, begin{first}; std::vector<int> todo{first}; std::unordered_map<int, int> from; while (!todo.empty()) { int k = todo.back(), s = steps[size_t(k)].op; todo.pop_back(); for (int t : follow(k)) { if (s == 34 || s == 35 || s == 36 || s == 66) begin.insert(t); from[t]++; if (seen.insert(t).second) todo.push_back(t); } }
        // Values that wait while the ways part and meet again get a name, unless every way brings the same.
        blocks.clear(); std::unordered_map<int, Lines> given; given[first] = {}; std::vector<int> queue{first}; std::map<int, std::vector<std::pair<int, Lines>>> meets;
        for (size_t q = 0; q < queue.size(); q++) { int k = queue[q]; auto [b, st] = run(k, begin, given[k]); blocks[k] = b; for (int t : b.next) { if (!st.empty()) meets[t].push_back({k, st}); auto g = given.find(t); if (g == given.end()) { Lines l = st; if (from[t] > 1) for (size_t i = 0; i < l.size(); i++) l[i] = "t" + std::to_string(i); given[t] = l; queue.push_back(t); } else if (g->second.size() != st.size()) lost++; } }
        for (auto& [t, l] : meets) if (from[t] > 1) for (auto& [k, st] : l) for (size_t i = 0; i < st.size(); i++) { S w = "t" + std::to_string(i); if (st[i] != w) blocks[k].lines.push_back(w + " = " + st[i]); }
        std::vector<int> list, path{first}; std::unordered_map<int, size_t> state{{first, 0}}; while (!path.empty()) { int k = path.back(); auto& nx = blocks[k].next; size_t i = state[k]; if (i < nx.size()) { state[k] = i + 1; int t = nx[i]; if (!state.count(t)) { state[t] = 0; path.push_back(t); } } else { path.pop_back(); list.push_back(k); } }
        auto post = list; std::reverse(list.begin(), list.end()); rank.clear(); for (size_t i = 0; i < list.size(); i++) rank[list[i]] = int(i); std::unordered_map<int, std::vector<int>> before; for (int k : list) for (int t : blocks[k].next) before[t].push_back(k);
        auto above = tree(list, [&](int k) -> const std::vector<int>& { return before[k]; }, {first}); loops.clear(); std::set<int> stops; for (int k : list) if (blocks[k].next.empty()) stops.insert(k);
        for (int k : list) for (int h : blocks[k].next) if (rules(above, h, k)) { auto& b = loops[h].body; b.insert(h); std::vector<int> w{k}; while (!w.empty()) { int x = w.back(); w.pop_back(); if (b.insert(x).second) w.insert(w.end(), before[x].begin(), before[x].end()); } }
        // Loops that never end count as an end themselves.
        auto out0 = stops; std::vector<int> w(stops.begin(), stops.end()); while (!w.empty()) { int x = w.back(); w.pop_back(); for (int p : before[x]) if (out0.insert(p).second) w.push_back(p); }
        for (int k : list) { if (out0.count(k)) continue; bool back = false; for (int t : blocks[k].next) back = back || (loops.count(t) && rules(above, t, k)); if (!back) continue; stops.insert(k); w = {k}; while (!w.empty()) { int x = w.back(); w.pop_back(); if (out0.insert(x).second || x == k) for (int p : before[x]) if (!out0.count(p)) w.push_back(p); } }
        after = tree(post, [&](int k) -> const std::vector<int>& { return blocks[k].next; }, stops);
        for (auto& [h, l] : loops) { auto& e = blocks[h].end; l.exit.reset(); if (e.k == End::test && !l.body.count(e.a)) l.exit = e.a; else if (e.k == End::test && !l.body.count(e.b)) l.exit = e.b; else for (int x : l.body) for (int t : blocks[x].next) if (!l.body.count(t) && (!l.exit || rank[t] < rank[*l.exit])) l.exit = t; }
        wanted.clear(); size_t keep = out.size(); for (int i = 0; i < 2; i++) { out.resize(keep); done.clear(); write(first, {}, {}, {}, 1); for (int k : list) if (!done.count(k) && wanted.count(k)) write(k, {}, {}, {}, 1); } if (!out.empty() && out.back() == "    return") out.pop_back();
    }
    /// Writes from one stretch on until `end`. `pending` are the places that others will still write.
    void write(int k, const Maybe end, const std::set<int>& pending, const Maybe loop, int depth) {
        bool first = true; const S pad(size_t(std::min(depth, 30)) * 4, ' '); auto say = [&](const S& s) { out.push_back(pad + s); }; auto later = [&] { auto m = pending; if (end) m.insert(*end); return m; };
        while (true) {
            if (k == end) return; if (loop && (!first || k != *loop)) { if (k == *loop) { say("continue"); return; } if (loops[*loop].exit == k) { say("break"); return; } }
            auto& b = blocks[k]; bool taken = done.count(k) || pending.count(k); if (taken && b.next.empty() && b.lines.size() == 1) { say(b.lines[0]); return; } if (taken) { wanted.insert(k); say("goto at_" + std::to_string(steps[size_t(k)].at)); return; }
            if (wanted.count(k)) out.push_back(pad.substr(0, pad.size() - 2) + "at_" + std::to_string(steps[size_t(k)].at) + ":");
            if (auto li = loops.find(k); li != loops.end() && (loop != k || !first)) { auto& l = li->second; auto next = l.exit; auto more = later();
                if (b.lines.empty() && b.end.k == End::test && l.body.count(b.end.a) != l.body.count(b.end.b)) { done.insert(k); bool stay = l.body.count(b.end.a) > 0; say("while (" + (stay ? b.end.what : flip(b.end.what)) + ") {"); write(stay ? b.end.a : b.end.b, k, more, k, depth + 1); } else { say("while (true) {"); write(k, {}, more, k, depth + 1); if (!out.empty() && trim(out.back()) == "continue") out.pop_back(); }
                say("}"); if (!next) return; k = *next; first = false; continue; }
            first = false; done.insert(k); for (auto& l : b.lines) say(l); auto join2 = [&]() -> Maybe { auto i = after.find(k); if (i == after.end() || i->second == -1) return {}; return i->second; };
            if (b.end.k == End::leave) return; if (b.end.k == End::go) { k = b.end.a; continue; }
            if (b.end.k == End::test) {
                Maybe f = join2(); if (loop && f && *f != *loop && f != loops[*loop].exit && !loops[*loop].body.count(*f)) f.reset(); if (f && (done.count(*f) || pending.count(*f) || f == end) && f != end && f != loop) f.reset();
                auto more = later(); auto side = [&](int a) { size_t s = out.size(); if (a != f) write(a, f, more, loop, depth + 1); Lines r(out.begin() + std::ptrdiff_t(s), out.end()); out.resize(s); return r; }; const S c = b.end.what; int y = b.end.a, n = b.end.b; Lines yes = side(y), no = f ? side(n) : Lines{};
                if (yes.empty() && !no.empty()) { say("if (" + flip(c) + ") {"); out.insert(out.end(), no.begin(), no.end()); say("}"); }
                else { say("if (" + c + ") {"); out.insert(out.end(), yes.begin(), yes.end()); if (no.empty()) say("}"); else { bool one = no.size() > 1 && starts(no[0], pad + "    if (") && no.back() == pad + "    }"; for (size_t i = 1; one && i + 1 < no.size(); i++) if (starts(no[i], pad + "    ") && !starts(no[i], pad + "     ") && !starts(no[i], pad + "    } else")) one = false; if (one) { say("} else " + trim(no[0])); for (size_t i = 1; i < no.size(); i++) out.push_back(no[i].substr(std::min<size_t>(4, no[i].size()))); } else { say("} else {"); out.insert(out.end(), no.begin(), no.end()); say("}"); } } }
                if (!f) { k = n; continue; } if (f == end) return; k = *f; continue; }
            Maybe f = join2(); if (f && f != end && (done.count(*f) || pending.count(*f) || (loop && !loops[*loop].body.count(*f)))) f.reset(); auto more = later(); const End e = b.end; say("switch (" + e.what + ") {"); std::set<int> told;
            for (auto& [x, t] : e.cases) if (told.insert(t).second) { S l; for (auto& [v, u] : e.cases) if (u == t) l += (l.empty() ? "" : ", ") + value(v); say("case " + l + ":"); if (t != f) write(t, f, more, loop, depth + 1); }
            if (e.a != f && !told.count(e.a)) { say("default:"); write(e.a, f, more, loop, depth + 1); } say("}"); if (!f) return; k = *f;
        }
    }
};
}
ScriptText readScript(const Data& file, const Key& key, const Lookup& model, const WordLookup& words) {
    Blob b(file); size_t n = b.u32(4); uint32_t m = b.u32(0); if (file.size() <= 24 || !n || n > file.size() - 24 || (m != 0x0E726373 && m != 0x0D524353)) throw Problem("This script couldn't be read.");
    Data c = b.slice(24, n); if (m == 0x0E726373) key.decrypt(c); ScriptText t; deep([&] { Reader r(c, model, words); t.lost = r.lost; t.parts = r.parts(); t.text = join(r.out, "\n"); }); return t;
}
} // namespace iv
