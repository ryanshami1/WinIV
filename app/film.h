// WinIV: saving what plays as an .mp4.
#pragma once
#include "gpu.h"
#include "../src/edit.h"

/// Writes words into a finished picture, the way subtitles look.
void caption(iv::Data& picture, int w, int h, const std::wstring& s);
class Film {
public:
    /// Sound goes in as 48000 samples a second.
    Film(const std::filesystem::path& to, int w, int h, int rate, iv::Sound sound); ~Film();
    /// Pictures come as blue, green, red and nothing, from the top.
    void add(const iv::Data& picture); void finish(); int frames = 0; /* sound that comes along with the pictures */ void sing(const std::vector<int16_t>& s) { sound.samples.insert(sound.samples.end(), s.begin(), s.end()); }
private:
    void hear(double until); struct Inside; std::unique_ptr<Inside> in; int w, h, rate; iv::Sound sound; size_t heard = 0; bool done = false; std::filesystem::path to;
};
