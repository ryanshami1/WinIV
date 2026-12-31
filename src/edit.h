// WinIV: making changed versions of the game's files. Nothing in here touches the game itself; mods.h does that.
#pragma once
#include "more.h"

namespace iv {
/// Packs data the way the game's own files are packed (zlib).
Data deflate(const Data& d);

/// A picture as red, green, blue, alpha.
struct Rgba { int width = 0, height = 0; Data dots; };
Rgba resized(const Rgba& p, int w, int h);
/// One level in a texture's format.
Data encodeTexture(const Rgba& p, uint32_t format);
/// The .wtd with another picture in one of its textures. Size, format and the number of smaller copies stay as they were.
Data replaceTexture(const Data& file, const std::string& name, const Rgba& p);

/// A text file as UTF-8 with plain line ends, or nothing if it isn't text.
std::optional<std::string> editable(const Data& d);
/// The other way. Lines before and after the change stay exactly as they were.
Data edited(const Data& old, const std::string& text);
} // namespace iv
