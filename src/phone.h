// WinIV: Niko's phone: what is on it in the game's files or in a save, how its keys work, how it looks and how it sounds.
#pragma once
#include "ears.h"

namespace iv {
/// A picture in red, green, blue, alpha, and what is needed to draw on one.
struct Photo { int width = 0, height = 0; Data rgba; Photo() = default; Photo(int w, int h) : width(w), height(h), rgba(size_t(w) * size_t(h) * 4) {} explicit Photo(const Texture& t) : width(t.width), height(t.height), rgba(t.pixels()) {} bool empty() const { return rgba.empty(); } };
struct Shade { float r = 0, g = 0, b = 0, a = 1; }; struct Frame { double x = 0, y = 0, w = 0, h = 0; bool has(double a, double b) const { return a >= x && b >= y && a < x + w && b < y + h; } };

/// Draws a filled rectangle, or a picture or a part of one, no further than `clip`.
void paint(Photo& p, const Frame& r, Shade c, const Frame& clip); void paint(Photo& p, const Photo& s, const Frame& from, const Frame& r, const Frame& clip);

/// The letters the game writes with. They are one big picture, and a list says how wide each of them is.
class Letters {
public:
    Letters() = default; explicit Letters(const Library& lib); bool ready() const { return cells.size() > 60; } /* how far the letters stand above the bottom of their line, in parts of their size */ double rise = 0.787; /* how wide a line is, with letters of this size */ double wide(const std::string& s, double em) const; std::vector<std::string> wrap(const std::string& s, double room, double em) const;
    /// `tall` is the height of a letter's box, which starts at `y`.
    void write(Photo& p, const std::string& s, double x, double y, double em, double tall, Shade c, const Frame& clip) const;
private:
    struct Cell { int at; double wide; }; std::unordered_map<uint32_t, Cell> cells; Photo sheet;
};

/// The sounds the game plays by name: keys, ringtones, clicks. Its sound list says what each is made of.
class NamedSounds {
public:
    explicit NamedSounds(const Library& lib); bool has(const std::string& name) const; static std::string ring(int n);
    /// Where the game picks one of several at random, so does this. Keys of the phone all have the same name but a tone each: `key` counts from the top left, three in a row. `goesOn` says whether it plays until it is stopped.
    struct Heard { Sound sound; bool goesOn = false; }; std::optional<Heard> make(const std::string& name, std::optional<int> key = {}) const;
private:
    struct Mono { double rate = 0; std::vector<float> x; }; struct Piece { Mono sound; std::optional<size_t> loop; bool forever = false; }; std::optional<Mono> tone(uint32_t h, int key, int deep) const; std::optional<Piece> build(uint32_t h, int deep, double least) const; std::optional<Piece> bare(uint32_t h, const Data& d, int deep, double least) const; static std::vector<float> at(double rate, const Mono& s);
    SoundNames names; struct Found { SoundBank::Entry sound; Entry file; }; std::unordered_map<uint32_t, Found> found;
};

/// What is in the phone: people and what they write, ringtones, themes and pictures. All of it is read from the player's own game.
struct PhoneBook {
    struct Person { int id; std::string name; std::vector<std::string> texts; std::vector<int> numbers; }; struct Ring { int id; std::string title; }; struct Theme { std::string id, title; Photo back, logo; }; struct Shot { std::string id; Photo image; };
    std::vector<Person> people; std::vector<Ring> rings; std::vector<Theme> themes; std::vector<Shot> photos; std::map<std::string, Photo> art; std::unordered_map<uint32_t, std::string> words; Letters letters; NamedSounds sounds;
    /// The phone the game holds up, seen from the front, and where on that picture its face is, in parts of it. The upper part of the face is the screen, the rest the keys.
    Photo body; Frame face; static constexpr double screen = 0.65, shape = 1.8252;
    explicit PhoneBook(const Library& lib); std::string word(const std::string& name) const; /* the names the phonebook has room for, as the script spells them */ std::vector<std::string> names() const; /* without the game's marks for colours and new lines */ static std::string clean(const std::string& s);
    /// ZiT! only sends the names of songs, which would bury everyone else's texts.
    static bool advert(const std::string& name) { return !lower(name).compare(0, 3, "zit"); } static const char* const keyNames[12];
};

/// What a save says about the phone. The game's main script keeps all of it among its numbers.
struct PhoneSave {
    struct Message { int from; std::vector<int> pieces; int photo = -1; bool read = true; }; std::vector<Message> messages; std::vector<std::string> contacts; int ring = 7, type = 4, theme = 0; bool tiny = true, tones = true, asleep = false; std::vector<int> rings, themes; std::array<std::array<int, 4>, 7> days{};
    static PhoneSave everything(const PhoneBook& b); /* nothing if this isn't a save of the complete edition */ static std::optional<PhoneSave> read(const Data& d);
};

/// The phone at work: which page it shows and what its keys do. The pages, their words and their order are those of the game's own script for it.
class Handy {
public:
    enum class Page { home, menu, book, texts, text, days, day, pictures, picture, options, types, rings, themes, note, call, dial }; enum class Key { up, down, select, back, digit, erase }; struct Press { Key key; std::string digit; bool operator==(const Press& p) const { return key == p.key && digit == p.digit; } };
    struct Place { Page page = Page::home; int n = 0; std::string words; int pick = 0, top = 0; }; struct Row { std::string title, detail; bool two = false, unread = false; std::optional<Place> go; };
    /// What is heard after a key.
    struct Noise { enum class Kind { none, key, ring, hush, engaged, hangUp, shutter } kind = Kind::none; int n = 0; };
    Handy(std::shared_ptr<const PhoneBook> b, PhoneSave s, int weekday); std::shared_ptr<const PhoneBook> book; PhoneSave save; std::string number; int today = 0; const Place& here() const { return stack.back(); } size_t depth() const { return stack.size(); }
    /// Lists whose rows have a second line show half as many.
    bool twice() const { auto p = here().page; return p == Page::texts || p == Page::day || p == Page::options; } int room() const { return twice() ? (save.tiny ? 3 : 2) : save.tiny ? 6 : 4; } std::vector<Row> rows() const; /* a page with nothing but words on it */ std::optional<std::string> page() const; const Photo* photo() const; std::string left() const, right() const; std::string body(const PhoneSave::Message& m) const;
    void pick(int i); Noise press(const Press& k);
    /// The whole phone as the game shows it. `tick` counts fifths of a second, for rows that are too long; `runs` says whether there is one.
    Photo draw(int height, int hour, int minute, int tick, const std::optional<Press>& down, bool* runs = nullptr) const;
    /// The key at a place on the phone's face, and what a click on its screen does. Both in parts of the face.
    static std::optional<Press> keyAt(double x, double y); Noise tap(double x, double y);
private:
    std::vector<Place> stack; void open(Place p, int at = 0); int lines() const; struct Spread { double high, first, up, second; }; Spread spread() const;
};
} // namespace iv
