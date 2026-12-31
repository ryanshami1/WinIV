// WinIV: the game's radio: its stations with their songs, hosts, adverts and news, and a player for them.
#pragma once
#include "ears.h"

namespace iv {
/// Reads a long recording piece by piece, because some stations are one hour in a single file.
class TrackReader {
public:
    static std::shared_ptr<TrackReader> open(const Entry& e, const std::string& name); /* rate, frames and sides, from the beginning of the file */ static std::optional<std::tuple<int, size_t, size_t>> info(const Entry& e); int rate = 0; size_t frames = 0;
    /// Sound from one frame on, stopping at the end of the recording.
    void read(size_t from, size_t count, std::vector<float>& left, std::vector<float>& right) const;
private:
    struct Chunk { size_t start, src; int value, index; float left, right; bool plain; size_t size() const { return plain ? 1024 : 4096; } }; Entry file; std::vector<Chunk> chunks;
};
/// One recording. Adverts and the news are heard to the end.
struct Track { enum class Kind { show, advert, news }; std::string pack, file, name, title, artist, song; double length = 0; Kind kind = Kind::show; int story = 0; std::shared_ptr<const Entry> entry; bool fixed() const { return kind != Kind::show; } bool operator==(const Track& t) const { return pack == t.pack && file == t.file; } };
struct Station {
    std::string id, title, about, part; std::vector<Track> songs, talk, /* what plays in the breaks, on the stations for which the game lists adverts */ adverts, news; /* the same station in another part of the game */ std::vector<Station> others;
    bool holds(const std::string& i) const; std::string logo() const; /* what a clip is called on screen */ std::string called(const Track& t) const; static std::vector<Station> all(const Library& lib, const SoundNames& names);
    /// The news that the missions passed so far have released.
    static std::set<int> stories(const std::vector<std::string>& passed); /* the game's own logos, by the name of their picture, without their black background */ struct Logo { int width = 0, height = 0; Data rgba; }; static std::map<std::string, Logo> logos(const Library& lib);
};
/// Plays a station: songs in a mixed order, with a word from the station in between. `render` is called by whatever makes the sound.
class Radio {
public:
    explicit Radio(uint32_t seed); ~Radio(); Radio(const Radio&) = delete; static constexpr int rate = 48000;
    struct Now { std::optional<Track> track; double time = 0; bool on = false, paused = false, dead = false; std::vector<Track> next; std::string station; bool held() const { return track && track->fixed(); } };
    void tune(const Station& s); void stop(); void pause(bool p); void skip(); void back(); void seek(double t); void go(const Track& t); Now now() const; bool ready() const { std::lock_guard g(lock); return !on || paused || waiting() > 4800; } void render(float* left, float* right, int n); std::atomic<float> volume{0.8f}; /* missions passed in the newest save, for the news */ void passed(const std::vector<std::string>& p);
    using Dice = std::minstd_rand; static std::vector<Track> order(const Station& s, Dice& d, const std::function<std::vector<Track>()>& pause); static std::optional<Track> bulletin(const std::vector<Track>& news, const std::vector<std::string>& passed, const std::set<int>& told, Dice& d);
private:
    struct Part { Track track; double from; std::vector<float> l, r; size_t at = 0; }; void work(); void choose(bool joining); void jump(const Track& t, double at); void flush(); void remember(const Track& t); std::vector<Track> plan(); std::vector<Track> rest(); size_t waiting() const;
    mutable std::mutex lock; std::condition_variable bell; std::thread hand; bool over = false, paused = false; int turn = 0, fails = 0, breaks = 0; std::optional<Station> on; std::optional<Track> track, heard; double start = 0, time = 0; std::shared_ptr<TrackReader> reader; size_t spot = 0; std::deque<Part> parts; std::deque<Track> queue; std::vector<Track> past, sold; std::set<int> told; std::vector<std::string> missions; float level = 0; Dice dice;
};
} // namespace iv
