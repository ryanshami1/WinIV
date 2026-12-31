// WinIV: painting on a model. The paint goes to every dot of its pictures that lies near the brush in space, so it runs on across seams.
#pragma once
#include "shape.h"

namespace iv {
struct Camera { float turn = 0.6f, tilt = 0.25f, zoom = 1; };
/// Where the camera stands to have a model in view, and where a place on the screen points to.
struct Sight { Vec3 eye, way, right, up, mid; float radius, reach, half, aspect; Sight(Vec3 low, Vec3 high, const Camera& c, float aspect); /* 0 to 1, from the top left */ Vec3 ray(float x, float y) const; };

class Easel {
public:
    enum class Tool { brush, sticker, eraser, dropper, turn };
    struct Canvas { int width, height; Data* dots; };
    struct Area { int x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1; bool any() const { return x1 >= x0; } void add(int x, int y) { x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y); } };
    Tool tool = Tool::brush; float size = 0.1f, strength = 1, soft = 0.3f, turned = 0; Vec3 color{0.85f, 0.08f, 0.08f}; bool mirror = false; Rgba sticker;
    /// Meshes `solid` says yes to can't be painted, but the brush doesn't go through them either.
    Easel(const Model& m, size_t first, size_t count, std::map<std::string, Canvas> canvases, const std::function<bool(const Mesh&)>& solid);
    struct Hit { Vec3 at, normal; size_t shape; float u, v; };
    std::optional<Hit> hit(Vec3 from, Vec3 way) const;
    /// The mouse goes down, moves and comes up. False when it went down beside the model, or on something that can't be painted.
    bool grab(const Sight& s, float x, float y); void carry(const Sight& s, float x, float y); void finish();
    void dab(Vec3 at, Vec3 normal); void undo(); bool canUndo() const { return !steps.empty(); }
    /// Names of pictures that aren't what they were.
    std::vector<std::string> changed() const; bool dirty() const { return !changed().empty(); }
    /// What the screen hasn't seen yet.
    std::map<std::string, Area> fresh(); bool missed = false;
private:
    struct Shape { std::vector<Vec3> at; const std::vector<Vertex>* corners; const std::vector<uint16_t>* faces; std::string picture; Bounds box; bool solid; };
    struct Sheet { Canvas on; Data first, before; std::vector<float> cover; Area area, fresh; void dot(int x, int y, const Vec3* c, float much); }; struct Patch { std::string sheet; Area area; Data dots; };
    Sheet* sheet(const std::string& n); std::vector<Shape> shapes; std::map<std::string, Canvas> canvases; std::map<std::string, Sheet> sheets; std::vector<std::vector<Patch>> steps; float whole; std::optional<Vec3> spot; float lx = 0, ly = 0;
};
} // namespace iv
