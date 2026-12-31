#include "anim.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <sstream>

namespace iv {
static const float pi = 3.14159265358979f;
/// The bones worth showing in another program: no helpers and nothing in the face.
static std::vector<size_t> shown(const Skeleton& s) { std::vector<size_t> l; for (size_t i = 0; i < s.bones.size(); i++) { auto& n = s.bones[i].name; if ((n.rfind("Char_", 0) == 0 || !i) && lower(n).find("roll") == std::string::npos) l.push_back(i); } return l; }
Motion::Motion(const Skeleton& s, const std::vector<std::vector<Matrix>>& poses, float hz) : rate(hz) {
    auto use = shown(s); std::map<int, int> at; for (size_t i : use) { at[int(i)] = int(joints.size()); int p = s.bones[i].parent; while (p >= 0 && !at.count(p)) p = s.bones[size_t(p)].parent; joints.push_back({s.bones[i].name, p < 0 ? -1 : at[p], spot(s.bind[i])}); } if (use.empty()) return;
    for (auto& g : poses) { std::vector<Quat> l; for (size_t i : use) l.push_back(unit(turnOf(g[i]) * back(turnOf(s.bind[i])))); turns.push_back(std::move(l)); root.push_back(spot(g[use[0]])); }
}
static std::vector<std::vector<Matrix>> posesOf(const Clip& c, const Skeleton& s) { std::vector<std::vector<Matrix>> o; for (int i = 0; i < c.frames; i++) o.push_back(s.pose({&c}, float(i))); return o; }
Motion::Motion(const Clip& c, const Skeleton& s) : Motion(s, posesOf(c, s), c.frames > 1 && c.duration > 0 ? float(c.frames - 1) / c.duration : 30) {}

// Files ------------------------------------------------------------------------------
/// Others have bodies look along Z with Y up, the game along Y with Z up. The same step goes both ways.
static Vec3 swap(Vec3 v) { return {-v.x, v.z, v.y}; }
static Quat swap(Quat q) { return {-q.x, q.z, q.y, q.w}; }
std::string Motion::bvh() const {
    std::string s = "HIERARCHY\n"; std::vector<std::vector<size_t>> kids(joints.size()); std::vector<size_t> order; for (size_t i = 0; i < joints.size(); i++) if (joints[i].parent >= 0) kids[size_t(joints[i].parent)].push_back(i); auto f = [](float x) { char b[40]; snprintf(b, sizeof b, "%.6f", double(x)); return std::string(b); }; auto text = [&](Vec3 v) { return f(v.x * 100) + " " + f(v.y * 100) + " " + f(v.z * 100); };
    std::function<void(size_t, std::string)> write = [&](size_t i, std::string pad) { order.push_back(i); auto& j = joints[i]; bool top = j.parent < 0; auto n = j.name; std::replace(n.begin(), n.end(), ' ', '_'); s += pad + (top ? "ROOT " : "JOINT ") + n + "\n" + pad + "{\n" + pad + "\tOFFSET " + text(swap(top ? j.rest : j.rest - joints[size_t(j.parent)].rest)) + "\n" + pad + "\tCHANNELS " + (top ? "6 Xposition Yposition Zposition" : "3") + " Zrotation Xrotation Yrotation\n"; for (size_t k : kids[i]) write(k, pad + "\t");
        if (kids[i].empty()) { Vec3 d{0, 0, 0.1f}; if (!top) { d = j.rest - joints[size_t(j.parent)].rest + Vec3{0, 0, 1e-5f}; d = d * (0.06f / length(d)); } s += pad + "\tEnd Site\n" + pad + "\t{\n" + pad + "\t\tOFFSET " + text(swap(d)) + "\n" + pad + "\t}\n"; } s += pad + "}\n"; };
    for (size_t i = 0; i < joints.size(); i++) if (joints[i].parent < 0) write(i, ""); s += "MOTION\nFrames: " + std::to_string(turns.size()) + "\nFrame Time: " + f(1 / rate) + "\n";
    for (size_t n = 0; n < turns.size(); n++) { auto& t = turns[n]; std::string l; auto put = [&](float x) { if (!l.empty()) l += ' '; l += f(x); }; for (size_t i : order) { int p = joints[i].parent; if (p < 0) { auto r = swap(root[n]) * 100.f; put(r.x); put(r.y); put(r.z); }
        auto m = place({}, swap(unit(p < 0 ? t[i] : back(t[size_t(p)]) * t[i]))); float e = m.m[2][1], x = std::asin(std::clamp(e, -1.f, 1.f)); bool flat = std::abs(e) > 0.99999f; float z = flat ? std::atan2(m.m[1][0], m.m[0][0]) : std::atan2(-m.m[0][1], m.m[1][1]), y = flat ? 0 : std::atan2(-m.m[2][0], m.m[2][2]); for (float a : {z, x, y}) put(a * 180 / pi); } s += l + "\n"; } return s;
}
Motion Motion::read(const std::string& text, const std::string& name) {
    Problem wrong(name + " isn't a BVH movement WinIV can read."); std::istringstream in(text); std::vector<std::string> w; for (std::string x; in >> x;) w.push_back(std::move(x)); auto num = [&](size_t i) { if (i >= w.size()) throw wrong; char* e; float f = std::strtof(w[i].c_str(), &e); if (*e || !std::isfinite(f)) throw wrong; return f; };
    struct Channel { size_t joint; char axis; bool place; }; std::vector<Channel> ch; std::vector<Vec3> off; std::vector<std::string> names; std::vector<int> up, open; size_t i = 0;
    while (i < w.size() && w[i] != "MOTION") {
        if (w[i] == "ROOT" || w[i] == "JOINT") { if (i + 1 >= w.size()) throw wrong; names.push_back(w[i + 1]); up.push_back(open.empty() ? -1 : open.back()); off.push_back({}); open.push_back(int(names.size()) - 1); if (up.back() == -2) throw wrong; i += 2; } else if (w[i] == "End") { open.push_back(-2); i += 2; } else if (w[i] == "}") { if (!open.empty()) open.pop_back(); i++; }
        else if (w[i] == "OFFSET") { Vec3 v{num(i + 1), num(i + 2), num(i + 3)}; if (!open.empty() && open.back() >= 0) off[size_t(open.back())] = v; i += 4; }
        else if (w[i] == "CHANNELS") { int n = int(num(i + 1)); if (n < 0 || n > 9 || i + 1 + size_t(n) >= w.size() || open.empty() || open.back() < 0) throw wrong; for (size_t k = 0; k < size_t(n); k++) { auto c = lower(w[i + 2 + k]); ch.push_back({size_t(open.back()), c[0], c.size() > 8 && c.substr(c.size() - 8) == "position"}); } i += 2 + size_t(n); } else i++;
    }
    auto f = std::find(w.begin(), w.end(), "Frames:"), t = std::find(f, w.end(), "Time:"); if (names.empty() || f == w.end() || t == w.end()) throw wrong; size_t n = size_t(std::max(0.f, num(size_t(f - w.begin()) + 1))), base = size_t(t - w.begin()) + 2; float step = num(base - 1); if (step <= 0 || !n || n > 20000 || w.size() < base + n * ch.size()) throw wrong;
    std::vector<Vec3> rest(names.size()); float lo = 1e30f, hi = -1e30f; for (size_t k = 0; k < names.size(); k++) { rest[k] = up[k] >= 0 ? off[k] + rest[size_t(up[k])] : off[k]; lo = std::min(lo, rest[k].y); hi = std::max(hi, rest[k].y); }
    // Some write metres and some centimetres; a body is between one and a half and two and a half metres tall.
    float tall = hi - lo, scale = tall > 20 ? 0.01f : tall > 3.5f ? 1.7f / tall : 1; Motion m; m.rate = 1 / step; for (size_t k = 0; k < names.size(); k++) m.joints.push_back({names[k], up[k], swap(rest[k] * scale)});
    for (size_t k = 0; k < n; k++) {
        std::vector<Quat> g(names.size()); Vec3 p; bool any = false; for (size_t c = 0; c < ch.size(); c++) { float v = num(base + k * ch.size() + c); Vec3 a = ch[c].axis == 'x' ? Vec3{1, 0, 0} : ch[c].axis == 'y' ? Vec3{0, 1, 0} : Vec3{0, 0, 1}; if (!ch[c].place) g[ch[c].joint] = g[ch[c].joint] * around(a, v * pi / 180); else if (up[ch[c].joint] < 0) { p = p + a * v; any = true; } }
        // Files that say nothing about where the body stands at rest have it stand on the floor.
        if (!k && any && length(off[0]) < 1e-6f && p.y > tall * 0.2f) for (auto& j : m.joints) j.rest.z -= lo * scale;
        for (size_t j = 0; j < names.size(); j++) if (up[j] >= 0) g[j] = g[size_t(up[j])] * g[j]; for (auto& q : g) q = unit(swap(q)); m.turns.push_back(std::move(g)); m.root.push_back(any ? swap(p * scale) : m.joints[0].rest);
    } return m;
}

// On another body --------------------------------------------------------------------
/// Names come with all sorts of beginnings, such as "mixamorig:".
static std::string bare(const std::string& n) { std::string o; auto k = n.rfind(':'); for (unsigned char c : lower(k == std::string::npos ? n : n.substr(k + 1))) if (std::isalnum(c)) o += char(c); return o; }
static const std::vector<std::pair<std::string, std::vector<std::string>>>& usual() {
    static const auto all = [] { std::vector<std::pair<std::string, std::vector<std::string>>> o{{"Char_Pelvis", {"hips", "hip", "pelvis", "root"}}, {"Char_Spine", {"spine", "lowerback", "abdomen", "spine0"}}, {"Char_Spine1", {"spine1", "chest", "spine01"}}, {"Char_Spine2", {"spine2", "upperchest", "chest2", "spine02"}}, {"Char_Spine3", {"spine3", "chest3", "spine03"}}, {"Char_Neck", {"neck", "neck1", "neck01"}}, {"Char_Head", {"head"}}};
        const std::vector<std::pair<std::string, std::vector<std::string>>> limbs{{"Clavicle", {"shoulder", "collar", "clavicle"}}, {"UpperArm", {"arm", "upperarm", "uparm"}}, {"Forearm", {"forearm", "lowerarm", "lowarm"}}, {"Hand", {"hand", "wrist"}}, {"Thigh", {"upleg", "thigh", "upperleg", "hipjoint"}}, {"Calf", {"leg", "calf", "shin", "lowerleg", "knee"}}, {"Foot", {"foot", "ankle"}}, {"Toe0", {"toebase", "toe", "toes", "ball"}}};
        for (std::string s : {"L", "R"}) for (auto& [b, names] : limbs) { std::vector<std::string> l; for (std::string x : {s == "L" ? "left" : "right", s == "L" ? "l" : "r"}) for (auto& n : names) { l.push_back(x + n); l.push_back(n + x); } o.push_back({"Char_" + s + "_" + b, l}); } return o; }(); return all;
}
std::map<int, int> Motion::matches(const Skeleton& s) const {
    std::map<int, int> out; std::map<std::string, int> exact, loose; for (size_t i = 0; i < joints.size(); i++) { exact.emplace(lower(joints[i].name), int(i)); loose.emplace(bare(joints[i].name), int(i)); }
    for (size_t i = 0; i < s.bones.size(); i++) { auto n = lower(s.bones[i].name); std::replace(n.begin(), n.end(), ' ', '_'); if (auto j = exact.find(n); j != exact.end()) out[int(i)] = j->second; } if (out.size() >= 6) return out; out.clear();
    for (auto& [n, l] : usual()) if (int i = s.find(n); i >= 0) for (auto& x : l) if (auto j = loose.find(x); j != loose.end()) { out[i] = j->second; break; } return out;
}
Motion::Local Motion::locals(const Skeleton& s) const {
    auto m = matches(s); if (m.size() < 6) throw Problem("The bones in this movement have names WinIV doesn't know. Save an animation from WinIV first to see the ones it uses."); auto below = [&](int a, int b) { for (int p = s.bones[size_t(a)].parent; p >= 0; p = s.bones[size_t(p)].parent) if (p == b) return true; return false; }; auto at = [&](int i) { return spot(s.bind[size_t(i)]); };
    // Bodies stand differently at rest, some with their arms out. Turn each bone first the way it points in the other body.
    std::map<int, Quat> fix; for (auto& [i, j] : m) for (auto& [a, b] : m) { if (joints[size_t(b)].parent != j || !below(a, i)) continue; Vec3 p = at(a) - at(i), q = joints[size_t(b)].rest - joints[size_t(j)].rest; if (length(p) > 0.02f && length(q) > 0.02f) { p = p * (1 / length(p)); q = q * (1 / length(q)); float d = dot(p, q); if (d < 0.9998f && d > -0.99f) fix[i] = between(p, q); } break; }
    for (size_t k = 0; k < s.bones.size(); k++) { int i = int(k); if (!m.count(i) || fix.count(i)) continue; int p = s.bones[k].parent; while (p >= 0 && !m.count(p)) p = s.bones[size_t(p)].parent; if (p >= 0 && fix.count(p) && std::none_of(m.begin(), m.end(), [&](auto& x) { return below(x.first, i); })) fix[i] = fix[p]; }
    std::vector<Quat> rests; float low = 1e30f, floor = 1e30f; for (auto& b : s.bind) { rests.push_back(turnOf(b)); low = std::min(low, b.m[2][3]); } for (auto& j : joints) floor = std::min(floor, j.rest.z); Local o; o.hip = m.begin()->first; auto j = size_t(m[o.hip]); Vec3 base = joints[j].rest, home = at(o.hip); float k = std::abs(base.z) > 0.2f && std::abs(home.z - low) > 0.2f ? (home.z - low) / std::max(0.2f, base.z - floor) : 1;
    for (size_t n = 0; n < turns.size(); n++) { auto& t = turns[n]; std::vector<Quat> g; std::map<int, Quat> l; for (size_t i = 0; i < s.bones.size(); i++) { auto& b = s.bones[i]; Quat up = b.parent >= 0 ? g[size_t(b.parent)] : Quat{}; if (auto q = m.find(int(i)); q != m.end()) { auto f = fix.find(int(i)); Quat w = unit(t[size_t(q->second)] * (f == fix.end() ? Quat{} : f->second) * rests[i]); g.push_back(w); l[int(i)] = unit(back(up) * w); } else g.push_back(up * b.turn); }
        o.turn.push_back(std::move(l)); o.hips.push_back(home + ((joints[j].parent < 0 ? root[n] : root[n] + turn(t[0], joints[j].rest - joints[0].rest)) - base) * k); } return o;
}

// Into the game's file ---------------------------------------------------------------
Data putMotion(const Data& file, size_t o, const Motion& m, const Skeleton& s, const std::string& name, const Data& like) {
    Growing f(file); auto r = Resource::open(file); auto blocks = f.ptr(o + 20), first = blocks ? f.ptr(*blocks) : std::nullopt; if (f.type != 1 || !first || m.turns.empty()) throw Problem("This animation couldn't be read."); Clip old(r, o); auto list = f.list(*first); auto way = m.locals(s); auto& turn = way.turn; auto& hips = way.hips; auto hip = size_t(way.hip); size_t n = size_t(std::clamp(int(std::lround(m.duration() * 30)) + 1, 2, 8000));
    // The marks the game's ways of keeping numbers carry; they come from the player's own files.
    std::map<int, uint32_t> marks; auto scan = [&](const std::shared_ptr<Resource>& q) { if (q && q->type == 1) for (auto& [h, a] : q->dictionary()) { for (size_t b : q->list(a + 20)) for (size_t c : q->list(b)) for (size_t k = 0; k < 4; k++) if (auto x = q->ptr(c + 4 + 4 * k)) marks.emplace(q->v.u8(*x + 5), q->v.u32(*x)); if (marks.count(6) && marks.count(4)) return; } }; scan(r); if (!marks.count(6) && !like.empty()) scan(Resource::open(like)); if (!marks.count(6)) throw Problem("This file has no animation WinIV can take as a pattern.");
    std::map<int, size_t> at; for (size_t i = 0; i < s.bones.size(); i++) at.emplace(s.bones[i].id, i); struct Row { Data head; std::vector<std::vector<float>> parts; }; std::vector<Row> rows;
    // What every track holds at every frame.
    for (size_t k : list) {
        Data h = f.bytes(k, 4); int t = h[0], id = h[2] | h[3] << 8, kind = h[1] & 15; auto b = at.find(id); size_t bone = b == at.end() ? SIZE_MAX : b->second; bool whole = kind == 1; Row row{{h[0], uint8_t(kind | 0x10), h[2], h[3]}, std::vector<std::vector<float>>(whole ? 4 : kind == 3 ? 1 : 3)}; Quat last{0, 0, 0, 0};
        for (size_t i = 0; i < n; i++) { float x = std::min(float(turn.size() - 1), float(i) / 30 * m.rate); size_t a = size_t(x), z = std::min(turn.size() - 1, a + 1); float u = x - float(a); Quat v{0, 0, 0, whole ? 1.f : 0.f};
            if (t == track::rotation && bone != SIZE_MAX && turn[a].count(int(bone))) v = mix(turn[a][int(bone)], turn[z][int(bone)], u); else if (t == track::rotation && bone != SIZE_MAX && bone > hip) v = s.bones[bone].turn;
            else if (t == track::position && bone == hip) { Vec3 p = hips[a] + (hips[z] - hips[a]) * u; if (int up = s.bones[hip].parent; up >= 0) p = s.inverse[size_t(up)].point(p); v = {p.x, p.y, p.z, 0}; }
            else if (auto q = old.raw(t == track::moverPosition || t == track::moverRotation ? 0 : std::min(old.frames - 1, int(i * size_t(std::max(1, old.frames - 1)) / std::max<size_t>(1, n - 1))), t, id)) v = *q;
            if (whole && dot(last, v) < 0) v = {-v.x, -v.y, -v.z, -v.w}; last = v; const float c[4] = {v.x, v.y, v.z, v.w}; for (size_t q = 0; q < row.parts.size(); q++) row.parts[q].push_back(c[q]); } rows.push_back(std::move(row));
    }
    // One block: a list, then each track with its numbers right behind it.
    Data b(16 + 4 * rows.size()); std::vector<size_t> tracks; std::vector<std::pair<size_t, size_t>> links; auto w32 = [&](uint32_t x) { for (int k = 0; k < 4; k++) b.push_back(uint8_t(x >> 8 * k)); }; auto wf = [&](float x) { uint32_t q; std::memcpy(&q, &x, 4); w32(q); }; auto put = [&](size_t p, auto x) { std::memcpy(&b[p], &x, sizeof x); };
    for (size_t i = 0; i < rows.size(); i++) { auto& row = rows[i]; size_t k = b.size(); links.push_back({16 + 4 * i, k}); tracks.push_back(k); b.insert(b.end(), row.head.begin(), row.head.end()); for (int q = 0; q < 4; q++) w32(0); w32(uint32_t(row.parts.size()));
        for (size_t c = 0; c < row.parts.size(); c++) { auto& x = row.parts[c]; links.push_back({k + 4 + 4 * c, b.size()}); auto [lo, hi] = std::minmax_element(x.begin(), x.end()); float a = *lo, d = *hi - *lo; if (d < 1e-6f && marks.count(4)) { w32(marks[4]); w32(0x400); wf(a); continue; }
            float scale = std::max(d, 1e-9f) / 65535; w32(marks[6]); w32(0x600); links.push_back({b.size(), b.size() + 20}); w32(0); w32(16); w32(uint32_t(n)); wf(scale); wf(a); for (float v : x) { auto q = uint16_t(std::clamp(std::round((v - a) / scale), 0.f, 65535.f)); b.push_back(uint8_t(q)); b.push_back(uint8_t(q >> 8)); } while (b.size() % 4) b.push_back(0); w32(0); } }
    while (b.size() % 16) b.push_back(0); put(8, uint32_t(b.size())); put(12, uint32_t(n)); put(4, uint16_t(rows.size())); put(6, uint16_t(rows.size())); size_t block = f.add(b); f.link(block, block + 16); for (auto& [a, t] : links) f.link(block + a, block + t);
    // The animation also has a record for each bone that points at the same tracks. Every animation needs its own: with one that is shared or still points at the old tracks, the game stops.
    std::vector<size_t> notes = f.list(o + 32), fresh; if (notes.size() != rows.size() || f.u16(*first + 4) != rows.size()) throw Problem("This animation is built in a way WinIV can't change."); auto span = uint32_t((n + 16) / 16 * 16 - 1); for (size_t i = 0; i < notes.size(); i++) { size_t c = f.add(f.bytes(notes[i], 16)); f.set(c + 4, span); f.link(c + 8, f.links({block + tracks[i]})); f.set(c + 12, uint16_t(1)); f.set(c + 14, uint16_t(1)); fresh.push_back(c); }
    size_t clip = name.empty() ? o : f.add(f.bytes(o, 0x30)); f.link(clip + 32, f.links(fresh)); f.set(clip + 8, uint16_t(n)); f.set(clip + 10, uint16_t(span)); f.set(clip + 12, float(n - 1) / 30); f.link(clip + 20, f.links({block})); f.set(clip + 24, uint16_t(1)); f.set(clip + 26, uint16_t(1));
    if (!name.empty()) { auto clean = plainName(lower(name)); std::replace(clean.begin(), clean.end(), ' ', '_'); auto h = joaat(clean); std::map<uint32_t, size_t> all; for (auto& [k, a] : r->dictionary()) all[k] = a; if (all.count(h)) throw Problem("There's already an animation called " + clean + " in here."); f.link(clip + 28, f.add("pack:/" + clean + ".anim")); all[h] = clip; std::vector<uint32_t> keys; std::vector<size_t> to; for (auto& [k, a] : all) { keys.push_back(k); to.push_back(a); } auto c = uint16_t(all.size()); f.link(16, f.numbers(keys)); f.set(20, c); f.set(22, c); f.link(24, f.links(to)); f.set(28, c); f.set(30, c); }
    return f.file();
}
} // namespace iv
