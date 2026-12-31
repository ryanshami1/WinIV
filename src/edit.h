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
/// The .wtd or model with another picture in one of its textures. Size, format and the number of smaller copies stay as they were.
Data replaceTexture(const Data& file, const std::string& name, const Rgba& p);

/// The same sound at another speed.
Sound resampled(const Sound& s, int rate);
/// Another sound in place of one in a bank. Everything around it stays. `s` has to have the old one's speed already.
Data replaceSound(const Data& file, size_t id, const Sound& s);
/// Another sound in place of a long one: a song, a scene's sound. `name` is the file's, without its ending.
Data replaceTrack(const Data& file, const std::string& name, const Sound& s);
/// The game sets aside a fixed room in memory for every bank, and stops when one doesn't fit. This makes the room as big as a changed one needs, in the text of `waveslots.xml`. Nothing when it fits already.
constexpr const char* soundRooms = "pc/audio/config/waveslots.xml";
std::optional<std::string> soundRoom(const std::string& text, const std::string& name, const Data& was, const Data& now);

/// A PCM .wav file, or nothing.
std::optional<Sound> openWav(const Data& d);

/// A text file as UTF-8 with plain line ends, or nothing if it isn't text.
std::optional<std::string> editable(const Data& d);
/// The other way. Lines before and after the change stay exactly as they were.
Data edited(const Data& old, const std::string& text);
} // namespace iv
