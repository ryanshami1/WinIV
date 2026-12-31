// WinIV: the city. What stands where, and the models of the things in it, of people and of cars, ready to be drawn.
#pragma once
#include "daylight.h"
#include "effects.h"
#include <mutex>

namespace iv {
struct Placement { uint32_t object = 0; Vec3 at; Quat turn; float farthest = 0; };
struct MapObject { std::string name, txd, dictionary; float farthest = 100; /* the hours it shows, one bit each: lit windows are separate objects that come on at night */ uint32_t hours = 0xFFFFFF; };

/// A parking space, and a particular car if the game asks for one.
struct Parking { Vec3 at, way; uint32_t model = 0; };
/// The game's map: what objects there are (.ide) and where they stand (.wpl).
class World {
public:
    World(const Library& lib, const std::string& episode);
    struct Item { const MapObject* object; Matrix at; bool indoors = false; /* its number among the placements, -1 for what is in a room */ int source = -1; };
    /// Other places for things, nothing for those taken away, and new ones, whose numbers go down from -2. `own` are objects the game doesn't have.
    struct Changes { std::unordered_map<int, std::optional<Placement>> now; std::vector<Placement> extra; std::unordered_map<uint32_t, MapObject> own; };
    using Gone = std::vector<std::pair<Vec3, uint32_t>>;
    /// What can be seen from some places: everything near them, and stand-ins for whole blocks farther off.
    std::vector<Item> around(const std::vector<Vec3>& eyes, float radius, float farthest, const Gone& gone = {}, const Changes* c = nullptr) const;
    /// Where each placement is listed: the files, and which numbers are theirs. A key is `file#number`, which stays the same as long as the game's files do.
    struct Sheet { const iv::Item* file; size_t first, count; }; std::vector<Sheet> sheets; std::pair<size_t, size_t> listed(int n) const; std::string key(int n) const; int find(const std::string& key) const;
    bool isRoom(uint32_t h) const { return rooms.count(h) > 0; } /* what stands in for this one alone from afar, or -1 */ int above(int n) const; /* the nearest thing that is listed in an archive */ int neighbour(Vec3 p) const; /* some place where an object already stands */ int example(uint32_t h) const; const std::unordered_map<std::string, const iv::Item*>& all() const { return files; }
    const iv::Item* file(const std::string& name) const { auto i = files.find(name); return i == files.end() ? nullptr : i->second; }
    const std::string* parent(const std::string& txd) const { auto i = parents.find(txd); return i == parents.end() ? nullptr : &i->second; }
    std::unordered_map<uint32_t, MapObject> objects; std::vector<Placement> placed; std::vector<Parking> parking;
private:
    std::vector<Placement> placements(const Blob& b) const; void ide(const std::string& text);
    std::unordered_map<std::string, const iv::Item*> files; std::unordered_map<std::string, std::string> parents; std::unordered_map<uint32_t, std::vector<Placement>> rooms; std::vector<std::vector<int>> details; std::unordered_map<int, int> up; std::vector<bool> standIn, lod; std::vector<Placement> ship;
};

/// A thing with all its pictures. Its corners stand where they rest, so one matrix for each bone moves everything.
struct Thing {
    std::string name; std::vector<Mesh> meshes; /* for each mesh */ std::vector<std::shared_ptr<const Texture>> pictures, /* fine shape and shine, where it has them */ normals, shines; std::vector<Lamp> lamps; std::vector<Vec3> tints; Skeleton bones; Bounds box; uint32_t hours = 0xFFFFFF;
    bool empty() const { return meshes.empty(); }
};
struct Wear { int slot, drawable, texture; }; struct Prop { int place, index; };

/// Makes things out of the game's files and remembers them. Many threads may ask at once.
class Depot {
public:
    explicit Depot(const Library& lib); const Library& lib;
    /// A person, a car or a loose thing by its name.
    std::shared_ptr<const Thing> get(const std::string& name, const std::string& episode, const std::vector<Wear>& wear = {}, const std::vector<int>& paint = {}, const std::vector<Prop>& worn = {}, int level = 0);
    std::shared_ptr<const Thing> get(const MapObject& o, const std::string& episode);
    const World& world(const std::string& episode); std::shared_ptr<const TimeCycle> cycle(const std::string& episode) const; std::shared_ptr<const std::vector<Four>> sea; std::vector<Vec3> colors;
    const Item* find(const std::string& file, const std::string& episode) const; std::string loose(const std::string& name) const;
    /// The game's smoke, fire and the like. Read when it is first asked for.
    const Effects& effects();
    /// Lets go of everything that was made, which can be a lot. What is still in use stays until it isn't.
    void forget() { std::lock_guard g(lock); things.clear(); shelves.clear(); }
    /// A model of the player's own, for an object the game doesn't have.
    void own(const std::string& name, const fs::path& file);
    /// What a game's player wears in the city.
    void wear(const std::string& episode, const std::vector<Wear>& w) { std::lock_guard g(lock); outfits[episode] = w; } std::vector<Wear> worn(const std::string& episode) { std::lock_guard g(lock); auto i = outfits.find(episode); return i == outfits.end() ? std::vector<Wear>{} : i->second; }
    /// Lets go of what nobody else holds any more.
    void tidy();
private:
    using Shelf = std::unordered_map<uint32_t, std::shared_ptr<const Texture>>; using Look = std::function<std::shared_ptr<const Texture>(const std::string&)>;
    std::shared_ptr<const Shelf> shelf(const Item* i); static Shelf shelved(Textures t); void add(Thing& t, std::vector<Mesh> m, const Look& look, const std::vector<Vec3>& paint = {}) const;
    void person(Thing& t, const std::string& n, const Item& f, const std::string& e, const std::vector<Wear>& wear, const std::vector<Prop>& worn, int level); void player(Thing& t, const std::string& e, const std::vector<Wear>& wear); void car(Thing& t, const std::string& n, const Item& f, const std::string& e, const std::vector<int>& paint, int level);
    std::shared_ptr<const Thing> kept(const std::string& key, const std::function<void(Thing&)>& make);
    std::mutex lock; std::map<std::string, std::shared_ptr<const Thing>> things; std::map<const Item*, std::shared_ptr<const Shelf>> shelves; std::map<std::string, std::unique_ptr<World>> worlds; std::map<std::string, std::unique_ptr<Item>> mine; std::map<std::string, std::vector<Wear>> outfits; std::once_flag fxOnce; std::unique_ptr<Effects> fx; std::unordered_map<std::string, const Item*> files; std::map<std::string, std::map<std::string, const Item*>> wardrobe;
};
} // namespace iv
