// WinIV: television. It unpacks the game's films, knows what is on when, and plays a channel.
#pragma once
#include "phone.h"
#include <fstream>

namespace iv {
/// The number tables of the video format. They are read from the video library that comes with the player's own game.
struct FilmTables { std::array<std::array<std::pair<uint8_t, uint8_t>, 128>, 16> codes; std::array<uint8_t, 64> scan; std::array<std::array<uint8_t, 64>, 16> ways; std::array<int32_t, 1024> intra, inter; static std::shared_ptr<const FilmTables> open(const fs::path& root); };
/// A film. Pictures build on the ones before them, so they are unpacked in order from the last whole one.
class FilmFile {
public:
    static std::shared_ptr<FilmFile> open(const fs::path& p); int width = 0, height = 0, frames = 0; double rate = 0, hertz = 0; int sides = 0; double seconds() const { return frames / rate; }
    bool whole(int n) const { return at[size_t(n)] & 1; } int start(int n) const { n = std::clamp(n, 0, frames - 1); while (n > 0 && !whole(n)) n--; return n; } struct Packet { Data sound, picture; }; std::optional<Packet> packet(int n);
private:
    std::ifstream file; std::vector<uint32_t> at; int tracks = 0;
};
/// Unpacks the pictures: brightness in full size and two planes of colour in half size, in blocks of eight by eight.
class FilmPicture {
public:
    struct Plane { int w, h, stride; std::vector<uint8_t> px; }; FilmPicture(const FilmFile& f, std::shared_ptr<const FilmTables> t); void read(const Data& d); Photo image() const; std::array<Plane, 3> now;
private:
    struct Bits; struct Tree { int kind = 0; std::array<uint8_t, 16> syms{}; }; struct Bundle { int bits = 0; Tree tree; std::vector<int16_t> data; size_t put = 0, take = 0; bool done = false; };
    static Tree tree(Bits& g); int sym(Bits& g, const Tree& t) const; std::optional<size_t> count(size_t i, Bits& g); void fill(size_t i, int v, size_t n); void add(size_t i, int v) { auto& x = b[i]; if (x.put < x.data.size()) x.data[x.put++] = int16_t(v); } int next(size_t i) { auto& x = b[i]; return x.take < x.data.size() ? x.data[x.take++] : 0; }
    void types(size_t i, Bits& g); void plain(size_t i, Bits& g, bool sign); void colours(Bits& g); void steps(size_t i, Bits& g, bool sign); void plane(size_t k, Bits& g); void simple(int kind, uint8_t* p, int stride, Bits& g); void waves(Bits& g, int32_t* q, const std::array<int32_t, 1024>& quant) const; void rest(Bits& g, int32_t* q, int most) const;
    std::shared_ptr<const FilmTables> t; std::array<Plane, 3> old; int width, height; std::array<Bundle, 9> b; std::array<Tree, 16> high; int last = 0;
};
/// Unpacks the sound, block by block. Neighbouring blocks overlap a little and are faded into each other.
class FilmSound {
public:
    explicit FilmSound(const FilmFile& f); void forget() { before.clear(); } /* the samples of each side */ std::vector<std::vector<float>> read(const Data& d); const double rate; const int sides;
private:
    std::vector<float> back(const std::vector<float>& q) const; void half(std::vector<float>& x, size_t from, size_t n, std::vector<float>& tmp) const; size_t size, lap; std::vector<size_t> bands; std::vector<float> loud, cosines; std::vector<std::vector<float>> before;
};

/// What is on television in Liberty City. The films are the player's own; the times of the programmes are WinIV's.
struct Channel { struct Show { double at; std::string title, about; }; std::string file, name, episode; std::vector<Show> shows; static const std::vector<Channel>& all(); size_t show(double t) const { size_t k = 0; for (size_t i = 0; i < shows.size(); i++) if (shows[i].at <= t + 0.01) k = i; return k; } };
/// The shows on the stages of the city. They are scenes of the game like the others, but no mission leads to them.
struct Evening { std::string title, place, about; std::vector<std::string> scenes; static const std::vector<Evening>& all(); };

/// Unpacks a film a little ahead of what is shown.
class TVFeed {
public:
    struct Shot { double time; std::shared_ptr<const Photo> image; }; struct Piece { std::vector<Shot> shots; std::vector<float> left, right; bool end = false; }; static std::unique_ptr<TVFeed> open(const fs::path& p, std::shared_ptr<const FilmTables> t);
    void seek(double t); Piece piece(int n); const std::shared_ptr<FilmFile> film; double hertz() const { return sound ? sound->rate : 0; } /* how far ahead of its picture the sound is stored */ double lead = 0; double samples(int n);
private:
    TVFeed(std::shared_ptr<FilmFile> f, std::shared_ptr<const FilmTables> t); FilmPicture picture; std::unique_ptr<FilmSound> sound; int from = 0, next = 0, ear = 0; int64_t skip = 0;
};
/// A set that is switched on. The sound sets the pace: `render` is called by whatever makes the sound, and `step` moves it on where nothing does.
class Television {
public:
    explicit Television(const fs::path& root); ~Television(); Television(const Television&) = delete; static constexpr int rate = 48000; struct Now { int channel = -1; double time = 0, length = 0; bool playing = false, over = false; std::string trouble; };
    /// `file` is the film's real place.
    void watch(int channel, const fs::path& file, double at = 0); void off(); void seek(double t); void play(bool on); Now now() const; std::shared_ptr<const Photo> look(); void render(float* left, float* right, int n); void step(double dt); std::atomic<float> volume{0.8f}; bool waiting() const { std::lock_guard g(lock); return on.channel >= 0 && !ended && (shots.empty() || (hertz > 0 && sound.size() < 2)); }
private:
    void work(); std::shared_ptr<const FilmTables> tables; mutable std::mutex lock; std::condition_variable bell; std::thread hand; bool quit = false, ended = false; int turn = 0; Now on; fs::path file; double wanted = 0, hertz = 0, spot = 0; std::deque<TVFeed::Shot> shots; std::deque<std::pair<float, float>> sound; std::shared_ptr<const Photo> shown;
};
} // namespace iv
