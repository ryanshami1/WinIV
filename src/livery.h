// WinIV: most cars borrow their body's picture, a few dots of plain colour, from a file that all cars share. To paint on one, it gets pictures of its own.
#pragma once
#include "shape.h"

namespace iv {
class Livery {
public:
    /// Nothing if the model isn't a car or already has everything itself. `m` still has to hold its pictures' dots.
    static std::optional<Livery> make(const Item& item, const Model& m);
    /// Pictures the car gets, by their new name, and the body's shine. That is plain too: the borrowed one is a fine pattern that would show as blotches.
    std::map<std::string, Rgba> own; std::optional<NewPicture> shine;
    /// The car's file, using its own pictures for the names given, or for all of them.
    Data model(const std::set<std::string>* use = nullptr) const; /* the same car wearing its new pictures */ Model worn(const Library& lib, const Item& item) const;
private:
    Data file; std::map<size_t, std::string> names; Vec3 low, high; std::pair<float, float> spot(Vec3 p, int side) const; void unfold(Growing& f, size_t g) const;
};
} // namespace iv
