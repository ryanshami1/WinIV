// WinIV: reading GTA IV's files. Nothing in here needs Windows, so the same code can be checked on other systems.
#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <thread>
#include <atomic>
#include <filesystem>
#include <map>
#include <set>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace iv {
namespace fs = std::filesystem;
using Data = std::vector<uint8_t>;

/// Something went wrong that the person should read about.
struct Problem : std::runtime_error { using std::runtime_error::runtime_error; };

/// Bounds-checked little-endian reads. Reading past the end gives zero, so a damaged file can give a wrong picture but not a crash.
class Blob {
public:
    Blob() = default;
    explicit Blob(Data d) : bytes(std::move(d)) {}
    size_t size() const { return bytes.size(); }
    const uint8_t* data() const { return bytes.data(); }
    template <class T> T get(size_t at) const { T v{}; if (at <= bytes.size() && sizeof(T) <= bytes.size() - at) std::memcpy(&v, bytes.data() + at, sizeof(T)); return v; }
    uint8_t u8(size_t at) const { return get<uint8_t>(at); }
    uint16_t u16(size_t at) const { return get<uint16_t>(at); }
    uint32_t u32(size_t at) const { return get<uint32_t>(at); }
    uint64_t u64(size_t at) const { return get<uint64_t>(at); }
    float f32(size_t at) const { return get<float>(at); }
    std::string str(size_t at, size_t most = 256) const;
    Data slice(size_t at, size_t n) const;
private:
    Data bytes;
};

/// RAGE's hash of a name (Jenkins one-at-a-time, in lower case).
uint32_t joaat(const std::string& s);
std::string lower(std::string s);
/// The part after the last dot, in lower case, and the part before it.
std::string extension(const std::string& s);
std::string stem(const std::string& s);
/// Paths as UTF-8 with forward slashes, whatever the system uses.
std::string text(const fs::path& p);
fs::path path(const std::string& utf8);

/// The archive key is never stored or shipped. It is looked for in the person's own GTAIV.exe.
class Key {
public:
    /// `memo` is where the position was found last time, or 0. It is set to where it is.
    static Key find(const fs::path& exe, const fs::path& sample, uint64_t& memo);
    explicit Key(const uint8_t* k);
    void decrypt(Data& d) const;
    void encrypt(Data& d) const;
private:
    std::array<uint32_t, 60> round{}, forth{};
};

/// Reads pieces of a file. Can be used by many threads at once.
class ReadFile {
public:
    explicit ReadFile(const fs::path& p);
    ~ReadFile();
    ReadFile(const ReadFile&) = delete;
    ReadFile& operator=(const ReadFile&) = delete;
    Data read(uint64_t at, size_t n) const;
private:
    void* handle = nullptr;
    int fd = -1;
};

struct Entry {
    std::shared_ptr<ReadFile> archive;
    uint64_t offset = 0;
    size_t size = 0;
    Data load() const { return archive->read(offset, size); }
};
using Table = std::map<std::string, Entry>;
Table openImg(const fs::path& p, const Key& key);
/// Files that are only known by their hash come back as "#hash".
Table openRpf(const fs::path& p, const Key& key);

/// Unpacks deflated data. Returns how many bytes were written.
size_t inflate(const uint8_t* in, size_t n, uint8_t* out, size_t room);

/// An unpacked RSC5 file: a block of structures and a block of vertices and pictures.
class Resource {
public:
    static std::shared_ptr<Resource> open(const Data& d);
    Blob v, p;
    uint32_t type = 0;
    /// Follow the pointer stored at a place. Empty if it points nowhere.
    std::optional<size_t> ptr(size_t at) const;
    std::optional<size_t> phys(size_t at) const;
    std::vector<size_t> list(size_t at) const;
    std::string str(size_t at) const;
    std::vector<std::pair<uint32_t, size_t>> dictionary() const;
};

enum class Kind { model, texture, animation, audio, cutscene, script, collision, text, other };
constexpr int kinds = 9;
const char* title(Kind k);
/// Judged by the name, in small letters.
Kind kindOf(const std::string& name);
/// "TLAD/", "TBoGT/" or nothing.
std::string episodeOf(const std::string& path);

/// One file of the game: in an archive, or loose in its folder.
struct Item {
    std::string name, file, archive;
    size_t size = 0;
    Kind kind = Kind::other;
    std::string episode;
    std::optional<Entry> entry;
    fs::path loose;
    Data load() const;
};
struct Archive { std::string id; size_t first = 0, count = 0; };

class Library {
public:
    static constexpr const char* loose = "game folder";
    static bool looksRight(const fs::path& p);
    static std::optional<fs::path> locate(const fs::path& p);
    Library() = default;
    Library(const fs::path& root, uint64_t& memo);
    /// A file inside the .img archives. The episode's own version comes first.
    const Item* find(const std::string& name, const std::string& episode) const;
    /// Mod loaders put files into a folder called "update" that go over the game's own: update/pc/data/timecyc.dat counts instead of pc/data/timecyc.dat. This says if a loose file is the one that counts for a path,
    bool is(const Item& i, const std::string& path) const; /* and this which path really counts */ std::string live(const std::string& path) const;
    /// What "update" puts over the game's archives, by the archive's usual path in small letters: from archives there, and from folders that are named like one.
    struct Over { std::string archive; size_t item; }; std::vector<Over> over;
    std::shared_ptr<Key> key;
    fs::path root;
    std::vector<Item> items;
    std::vector<Archive> archives;
    std::vector<std::string> problems;
    std::set<std::string> updated; std::map<std::string, std::string> parents; // texture dictionaries that lean on another one
private:
    std::unordered_map<std::string, size_t> home;
};

/// Does a job for every number below n, on all of the computer's cores.
template <class F> void together(size_t n, F f) {
    std::atomic<size_t> next{0}; std::vector<std::thread> crew;
    size_t m = std::min<size_t>(n, std::max(1u, std::thread::hardware_concurrency()));
    for (size_t i = 0; i < m; i++) crew.emplace_back([&] { for (size_t k; (k = next++) < n;) f(k); });
    for (auto& t : crew) t.join();
}
} // namespace iv
