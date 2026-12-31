// WinIV: models and pictures.
#pragma once
#include "core.h"

namespace iv {
struct Vec3 { float x = 0, y = 0, z = 0; };
struct Vertex { Vec3 at, normal{0, 0, 1}; float u = 0, v = 0; uint32_t color = 0xFFFFFFFF; /* how much it follows which bones */ uint8_t weight[4] = {}, bone[4] = {}; };
/// `bucket` is the game's own order: 0 solid, 1 see-through, 2 decal, 3 cut-out.
struct Material { std::string shader; int bucket = 0; std::map<uint32_t, std::string> textures; /* its numbers, four at a time */ std::map<uint32_t, std::array<float, 4>> values; static constexpr uint32_t diffuse = 0x2B5170FD, bump = 0x46B7C64F, spec = 0x608799C6; };
struct Mesh { std::vector<Vertex> vertices; std::vector<uint16_t> indices; Material material; bool skinned = false; int bone = 0; };

constexpr uint32_t DXT1 = 0x31545844, DXT3 = 0x33545844, DXT5 = 0x35545844;
struct Texture {
    std::string name; int width = 0, height = 0; uint32_t format = 0; int levels = 1; Data data; /* where its dots are in the file's second block */ size_t at = 0; /* the archive and name of the file it came from; nothing for the model's own */ std::pair<std::string, std::string> home;
    size_t wanted() const { size_t n = 0; for (int l = 0; l < levels; l++) n += bytes(format, l < 16 ? width >> l : 0, l < 16 ? height >> l : 0); return n; }
    static size_t bytes(uint32_t format, int w, int h);
    std::string formatName() const;
    /// The biggest level as red, green, blue, alpha.
    Data pixels() const;
};
using Textures = std::map<uint32_t, Texture>;

/// A rotation and a place, as three rows of four.
struct Matrix { float m[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}; Vec3 point(Vec3 p) const; Vec3 turn(Vec3 p) const; Matrix operator*(const Matrix& b) const; };

Textures textures(const Resource& r, size_t at = 0); std::optional<Texture> texture(const Resource& r, size_t at);
Textures embedded(const Resource& r, size_t drawable);
/// `level` 1 and up ask for a simpler shape, for things far away.
std::vector<Mesh> meshes(const Resource& r, size_t drawable, const std::vector<Material>& inherit = {}, int level = 0);
std::vector<Matrix> skeleton(const Resource& r, size_t drawable);
std::vector<Material> materials(const Resource& r, size_t drawable);

/// Everything needed to show a file.
struct Model { std::vector<Mesh> meshes; /* the models in one file, each a run of meshes; `at` is where it starts in the file */ struct Part { std::string name; size_t at = 0, first = 0, count = 0; bool own = true; }; std::vector<Part> parts; std::map<std::string, Texture> textures; Vec3 low, high; size_t triangles() const; };
Model openModel(const Library& lib, const Item& item); /* the same with other contents */ Model openModel(const Library& lib, const Item& item, const Data& d);
/// A .wtd's pictures, by name.
std::vector<Texture> openTextures(const Item& item);
/// Text files as UTF-8. The game writes them the Western Windows way.
std::string openText(const Item& item, size_t most = 400000);
} // namespace iv
