// WinIV: changes to the city itself. What stands in it moved or taken away, and more put in.
#pragma once
#include "json.h"
#include "mods.h"
#include "world.h"

namespace iv {
struct CityEdit {
    struct Moved { std::string object; Vec3 at; Quat turn; bool gone = false; };
    struct New { std::string id, object; Vec3 at; Quat turn; };
    /// An object of the player's own: its model is kept beside the changes.
    struct Made { std::string name; Vec3 low, high; float reach = 100; };
    /// By the file a thing is listed in and its number there.
    std::map<std::string, Moved> moved; std::vector<New> added; std::vector<Made> made;
    size_t count() const { return moved.size() + added.size(); }
    std::string write() const; static CityEdit read(const std::string& s);
    /// The same for the map: where everything that changed ends up. What stands in for something from afar goes along when it stands in for nothing else.
    std::shared_ptr<const World::Changes> changes(const World& w) const;
    /// The game's own files with the changes in them. `models` is where the player's own ones are.
    std::vector<Write> writes(const World& w, const Library& lib, const fs::path& models) const;
    /// Makes an object out of a 3D file, on the pattern of one of the game's plain ones.
    static Made make(const fs::path& from, const std::string& name, const World& w, const Library& lib, const fs::path& models, const std::function<Rgba(const fs::path&)>& load);
};
} // namespace iv
