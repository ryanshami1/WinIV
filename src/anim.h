// WinIV: animations. Skeletons, the game's clips, movements from other programs, and putting those into the game's files.
#pragma once
#include "shape.h"

namespace iv {
struct Quat { float x = 0, y = 0, z = 0, w = 1; };
Quat operator*(Quat a, Quat b); Quat back(Quat q); Quat unit(Quat q); Quat mix(Quat a, Quat b, float t); Quat around(Vec3 axis, float angle); Quat between(Vec3 from, Vec3 to); Vec3 turn(Quat q, Vec3 v);
inline float dot(Quat a, Quat b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
Matrix place(Vec3 p, Quat q); Quat turnOf(const Matrix& m); inline Vec3 spot(const Matrix& m) { return {m.m[0][3], m.m[1][3], m.m[2][3]}; }
/// Only for a rotation and a place.
Matrix undo(const Matrix& m);

namespace track { constexpr int position = 0, rotation = 1, moverPosition = 5, moverRotation = 6, camPosition = 7, camRotation = 8, fov = 136, focus = 137, lightColor = 139, lightIntensity = 140, lightFalloff = 141, lightCone = 142, lightDirection = 143; }

/// One animation. Values stay packed in the file and are read when they are wanted.
class Clip {
public:
    Clip(std::shared_ptr<Resource> r, size_t at);
    std::string name; size_t at; int frames; float duration;
    std::vector<std::pair<int, int>> keys() const; bool body() const;
    std::optional<Quat> raw(int frame, int track, int id = 0) const;
    std::optional<Vec3> vector(float t, int track, int id = 0) const;
    std::optional<Quat> rotation(float t, int track, int id = 0) const;
    /// All animations of a .wad by name.
    static std::vector<Clip> open(const Data& d);
private:
    struct Channel { uint8_t kind = 0; size_t data = 0, width = 0, n = 0; float scale = 0, offset = 0; Quat fixed{0, 0, 0, 0}; };
    float value(const Channel& c, int i) const; std::shared_ptr<Resource> r; int per; std::vector<std::unordered_map<uint32_t, std::vector<Channel>>> blocks;
};

class Skeleton {
public:
    struct Bone { std::string name; int id = 0, parent = -1; Vec3 at; Quat turn; };
    std::vector<Bone> bones; std::vector<Matrix> bind, inverse;
    Skeleton() = default; explicit Skeleton(std::vector<Bone> b); static Skeleton read(const Resource& r, size_t drawable);
    int find(const std::string& name) const;
    /// Where each bone is in the model, for one or more clips (the body first, then the face).
    std::vector<Matrix> pose(const std::vector<const Clip*>& clips, float t) const { return pose(clips, t, nullptr, 0); }
    /// The same, with the body from the ribs up doing something else.
    std::vector<Matrix> pose(const std::vector<const Clip*>& clips, float t, const Clip* above, float when) const;
    /// What a body does: one or more clips at a frame, and maybe something else from the ribs up.
    struct Doing { std::vector<const Clip*> clips; float t = 0; const Clip* above = nullptr; float when = 0; }; struct Shaping { const Clip* clip; float t, weight; };
    /// The same, on the way from what it did before (`left` is how much of that there still is), with limbs turned by hand and how much that counts, and clips that shape the face, mixed by weight.
    std::vector<Matrix> pose(const Doing& now, const Doing* before, float left, const std::map<std::string, std::pair<Quat, float>>& limbs = {}, const std::vector<Shaping>& face = {}) const;
    /// Main characters have a finer face than people in the street.
    bool fineFace() const;
    /// What moves the model's corners from rest into a pose.
    std::vector<Matrix> skin(const std::vector<Matrix>& pose) const;
private:
    struct Helper { size_t bone, limb; int end; float swing, twist; Matrix rel; }; std::vector<Helper> helpers; void help(std::vector<Matrix>& g, const std::vector<Quat>& way) const; std::vector<std::pair<Vec3, Quat>> locals(const Doing& d) const;
};
/// The player's body of a story, dressed in the first of everything.
struct Body { Model model; Skeleton bones; }; Body openPlayer(const Library& lib, const std::string& episode);
/// Clips can start anywhere and travel: this keeps the hips where the camera looks.
struct Follow { size_t hip = 0; Vec3 home, middle; bool x = false, y = false, z = false; Follow() = default; Follow(const Skeleton& s, const Clip& c); Vec3 shift(const std::vector<Matrix>& pose) const; };

/// A movement of a whole body, apart from any file: how far each joint has turned since the body stood at rest. Saved as BVH, which Blender and most others read.
struct Motion {
    struct Joint { std::string name; int parent = -1; Vec3 rest; }; std::vector<Joint> joints; float rate = 30;
    /// For every frame: the turn of each joint as seen from outside, and where the first one is.
    std::vector<std::vector<Quat>> turns; std::vector<Vec3> root; float duration() const { return turns.empty() ? 0 : float(turns.size() - 1) / rate; }
    Motion() = default; Motion(const Skeleton& s, const std::vector<std::vector<Matrix>>& poses, float rate); Motion(const Clip& c, const Skeleton& s);
    std::string bvh() const; static Motion read(const std::string& text, const std::string& name = "This file");
    std::map<int, int> matches(const Skeleton& s) const;
    /// The same movement as turns of the game's own bones, and where its hips are.
    struct Local { std::vector<std::map<int, Quat>> turn; std::vector<Vec3> hips; int hip = 0; }; Local locals(const Skeleton& s) const;
};
/// Puts a movement in place of the clip that starts at `clip`. It keeps its name and moves the same bones as before, which is how the game recognises it. With `name` the old one stays and a new one is added. `like` is another .wad to learn from when this one is too plain.
Data putMotion(const Data& file, size_t clip, const Motion& m, const Skeleton& s, const std::string& name = "", const Data& like = {});
} // namespace iv
