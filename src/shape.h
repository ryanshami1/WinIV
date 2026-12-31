// WinIV: 3D models from outside the game, and putting them into the game's own files.
#pragma once
#include "edit.h"
#include <array>
#include <functional>

namespace iv {
inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float length(Vec3 a);
struct Bounds { Vec3 low{1e30f, 1e30f, 1e30f}, high{-1e30f, -1e30f, -1e30f}; void add(Vec3 p); };

/// A shape in the game's directions: X right, Y forward, Z up.
struct Shape {
    struct Corner { Vec3 p, n; float u = 0, v = 0; };
    struct Group { std::string name, material; std::vector<Corner> corners; std::vector<uint32_t> faces; };
    struct Look { float color[3] = {0.8f, 0.8f, 0.8f}; fs::path picture; };
    std::vector<Group> groups; std::map<std::string, Look> looks;
    size_t triangles() const; Bounds bounds() const; void change(const std::function<Vec3(Vec3)>& f);
    /// Reads .obj and .stl.
    static Shape read(const fs::path& p, bool zUp = false);
    /// Fewer triangles for far away: corners that share a small cube become one.
    Shape simpler(float share) const;
private:
    Shape clustered(float cell, Vec3 low, bool sides) const;
};

/// The model as OBJ and its materials. Up is y, as most programs have it. Pieces carry the number and the texture they had, so that they find their place when they come back. `file` gives a picture's file, or nothing.
struct ObjText { std::string obj, mtl; };
ObjText objText(const Model& m, const std::string& name, const std::function<std::string(const std::string&)>& file, std::optional<size_t> part = {});
/// A name without what doesn't belong in one.
std::string plainName(const std::string& s);

/// A game file that can grow. The game loads one in pages whose sizes stand in its header, and nothing may cross the border of a page.
class Growing {
public:
    Data v, p; uint32_t type = 0;
    explicit Growing(const Data& d); /* a new one with nothing in it yet */ Growing(uint32_t t, uint32_t u) : type(t), top(u), vs(0), ps(0) {}
    template <class T> T get(size_t o) const { T x; if (o + sizeof x > v.size()) throw Problem("This file is damaged."); std::memcpy(&x, v.data() + o, sizeof x); return x; }
    uint32_t u32(size_t o) const { return get<uint32_t>(o); } size_t u16(size_t o) const { return get<uint16_t>(o); } size_t u8(size_t o) const { return get<uint8_t>(o); }
    std::optional<size_t> ptr(size_t o) const, phys(size_t o) const; std::vector<size_t> list(size_t o) const; std::string str(size_t o) const; Data bytes(size_t o, size_t n) const;
    template <class T> void set(size_t o, T x) { if (o + sizeof x > v.size()) throw Problem("This file is damaged."); std::memcpy(v.data() + o, &x, sizeof x); }
    void link(size_t o, size_t to) { set(o, uint32_t(to) | 0x50000000u); } void data(size_t o, size_t to) { set(o, uint32_t(to) | 0x60000000u); } void place(size_t o, Vec3 a) { set(o, a.x); set(o + 4, a.y); set(o + 8, a.z); }
    /// Room for a structure.
    size_t add(const Data& b); size_t add(const std::string& s); size_t links(const std::vector<size_t>& l);
    template <class T> size_t numbers(const std::vector<T>& l) { Data b(l.size() * sizeof(T)); if (!l.empty()) std::memcpy(b.data(), l.data(), b.size()); return add(b); }
    /// Room for pictures, corners and faces; places that were dropped are used again.
    size_t addData(const Data& b); void drop(size_t o, size_t n);
    Data file() const;
private:
    uint32_t top; int vs, ps; std::vector<std::pair<size_t, size_t>> free;
};

struct NewPicture { std::string name; Rgba picture; };
/// Adds pictures as textures to a .wtd, in place of any with the same name, and takes `without` out.
Data changedTextures(const Data& file, const std::vector<NewPicture>& add, const std::set<std::string>& without = {});

/// Puts pictures on the shelf at `o`, with the marks real ones carry.
void shelve(Growing& f, size_t o, const std::vector<NewPicture>& l, uint32_t shelf, uint32_t texture);

struct NewModel { Data data; std::vector<std::string> notes; };
/// Puts a shape in place of the model that starts at `at`. The file keeps its bones, its materials and everything else about it. `like` is any texture file of the game, needed when new pictures come along; `load` opens a picture.
NewModel replaceModel(const Data& file, size_t at, const Shape& shape, const Data& like, const std::function<bool(const std::string&)>& known, const std::function<Rgba(const fs::path&)>& load);
/// Makes a shape as big as the old one and puts it in the same place. True if its size was far off.
bool fits(const Shape& s, Bounds old); void fit(Shape& s, Bounds old);
} // namespace iv
