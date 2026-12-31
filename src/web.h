// WinIV: the game's internet: its pages, the little scripts that fill them, how they are laid out and drawn, and the café's computer that shows them.
#pragma once
#include "phone.h"
#include "mods.h"

namespace iv {
/// The game writes its pages the Western Windows way.
std::string western(const Data& d);

/// What the website scripts share while the computer is on: the news so far, the inbox, which adverts are up. It starts out as a save has it, and nothing is ever written back.
class WebMemory {
public:
    static constexpr int inbox = 968, slots = 39; std::vector<int32_t> globals = std::vector<int32_t>(4096); /* the few numbers far behind those */ std::map<int, int32_t> far_; /* whether the inbox and the news come from a save */ bool saved = false;
    /// 0 for GTA IV, then the two episodes. Their scripts keep the same numbers a few places further on.
    int episode = 0; int shift() const { return episode == 1 ? 3 : episode == 2 ? 7 : 0; } explicit WebMemory(const Data* save = nullptr, int episode = 0, std::vector<int32_t> adverts = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14}, uint32_t luck = 1);
    int32_t& at(int g, int byte) { return globals[size_t(g + byte / 4)]; } int emails() const;
    /// Where a script wants the player to go next, with three numbers for the page there. Asking takes it away.
    struct Way { std::string address; std::array<int32_t, 3> numbers; }; std::optional<Way> next();
};
/// Runs one of those scripts. It can only fill in the page and ask for sounds; everything else it asks the game for is answered with nothing.
class WebScript {
public:
    struct Sound { enum class Kind { named, ring, quiet } kind; std::string name; int n = 0; }; using Table = std::unordered_map<uint32_t, std::string>; using Words = std::function<std::optional<std::string>(const std::string&, const Table&)>; using Lines = std::function<Table(const std::string&)>;
    std::map<std::string, std::string> filled; bool changed = false, done = false; std::string trouble; std::vector<Sound> sounds; std::set<uint32_t> unknown;
    WebScript(const Data& file, const Key& key, std::shared_ptr<WebMemory> m, const std::string& address, const std::vector<int32_t>& numbers, Words w, Lines l); /* goes on until it waits for the player, or ends */ void run(std::optional<int32_t> click = {}); void leave(); static std::unordered_map<uint32_t, std::string> names(const Data& file, const Key& key);
private:
    static constexpr int own = 0x40000, shared = 0x80000, words0 = 0x100000; Data code; std::shared_ptr<WebMemory> memory; Words words; Lines lines; std::vector<int32_t> stack = std::vector<int32_t>(0x10000), statics; Data letters = Data(0x20000); size_t used = 16; std::map<int, int> constants; int pc = 0, sp = 0, frame = 0; Table table; std::vector<std::string> handles; bool paused = false; uint32_t luck = 1;
    void push(int32_t v); int32_t pop(); float popF(); void pushF(float f); void fail(const std::string& s); int32_t read(int a) const; void write(int a, int32_t v); uint8_t byte(int a) const; std::string string(int32_t a) const; void put(const std::string& s, int32_t a, int room); int keep(const std::string& s); int word(int o) const; void step(); void call(int given, int back, uint32_t what); void add(int32_t h, const std::string& s);
};

/// One piece of a page. Everything the game worked out about it is here, so that only the places are left to find.
struct WebStyle { uint32_t ink = 0xFF000000; int size = 12; float width = -1, height = -1; bool wide100 = false; float part = 0; /* 0 nothing */ uint32_t back = 0, over = 0; std::string wall; int again = 0; /* 0 left, 1 right, 2 middle, -1 as around it */ int align = -1, up = 0; bool line = false; float pad = 0, gap = 0; struct Edge { float wide = 0; uint32_t ink = 0; }; std::array<Edge, 4> edge; std::array<float, 4> margin{}, inner{}; };
struct WebBox { enum class Kind { words, br, image, link, table, row, cell, block, inside, object } kind = Kind::inside; std::string own; WebStyle style; int across = 1, down = 1; std::vector<WebBox> kids; /* a script fills it */ bool open = false; };
/// A page as the game keeps it.
class WebPage {
public:
    WebPage(const Data& d, const std::string& folder, const std::function<std::string(const std::string&)>& words); std::string title; WebBox body; uint32_t back = 0xFFFFFFFF; std::map<std::string, Photo> pictures; std::vector<std::string> links, objects, wanted;
    /// The styles that belong to names, by a class or a kind of box inside one: colour, back, size, align, line.
    struct Rule { std::optional<uint32_t> ink, back; std::optional<int> size, align; std::optional<bool> line; }; std::map<std::pair<uint32_t, int>, Rule> rules; static std::string plain(const std::string& s); static const char* const tags[40];
};

/// A page laid out: what to draw, from the back to the front, on a sheet that is 640 wide.
struct WebSheet {
    struct Item { enum class Kind { fill, wall, words, image } kind; Frame at; uint32_t ink = 0, over = 0; std::string own, link; int size = 0; double base = 0; /* 0 both ways, 1 across, 2 down, 3 once */ int again = 0; bool line = false; }; std::vector<Item> items; double height = 0; /* for checks: where every table, cell and picture is, in the page's order */ struct Mark { char kind; Frame at; }; std::vector<Mark> marks;
    using Size = std::function<std::pair<int, int>(const std::string&)>; /* how big a picture is */ WebSheet() = default; WebSheet(const WebBox& body, const Letters& l, const Size& s);
    std::string link(double x, double y) const; using Find = std::function<const Photo*(const std::string&)>; /* `kx` and `ky` dots for each of the page's own, from `top` on */ void draw(Photo& p, const Letters& l, const Find& f, double kx, double ky, double top, const Frame& clip, const std::string& over) const;
};
/// The game's internet as a whole: its pages, their scripts, and every picture they use.
class WebWorld {
public:
    static constexpr const char *home = "www.eyefind.info", *mail = "mail.eyefind.info", *wrong = "www.eyefind.info/error.html", *desktop = "hidden/OScafe.html";
    /// `from` is the folder of the game it is about: nothing for GTA IV, `TLAD/` or `TBoGT/` for the episodes. They have websites of their own, and share the others.
    explicit WebWorld(std::shared_ptr<const Library> l, const std::string& from = ""); const std::shared_ptr<const Library> lib; const std::string from; Letters letters; std::vector<int32_t> adverts; int episode() const { return from.empty() ? 0 : from[1] == 'L' ? 1 : 2; } static bool has(const Library& l, const std::string& from, const std::string& address = "");
    std::shared_ptr<const WebPage> page(const std::string& address); bool exists(const std::string& address) const; /* the whole address of a link: a few only name another page of the same site */ std::string full(const std::string& link, const std::string& at) const; std::shared_ptr<WebMemory> memory(const Data* save, uint32_t luck) const;
    /// Starts the script that belongs to an address. Pages without one stay as they are.
    std::unique_ptr<WebScript> script(const std::string& address, std::shared_ptr<WebMemory> m, const std::vector<int32_t>& numbers, const std::string& asked) const;
    /// A page with what its script wrote, laid out. The places every page can have are filled as well: its adverts, and on the desktop the two things to click.
    WebSheet sheet(const WebPage& p, const std::string& address, const WebMemory& m, const std::map<std::string, std::string>& filled); /* by its path: `p/<page>/<name>` is one of a page's own, `t/<file>/<name>` is from the game's texture files */ const Photo* picture(const std::string& path);
    /// Websites that were made with WinIV, by the path of each page's file.
    std::map<std::string, Data> made; void put(const std::vector<Write>& w); std::vector<std::string> all() const; static std::string folder(const std::string& address);
private:
    std::string word(const std::string& label) const; const Item* file(const std::string& path) const; std::unordered_map<std::string, const Item*> files; WebScript::Table texts; std::map<std::string, WebScript::Table> tables; std::unordered_map<uint32_t, std::string> names; std::map<std::string, std::shared_ptr<const WebPage>> pages; std::map<std::string, std::map<std::string, Photo>> sheets;
};
/// A website that isn't one of the game's files but answers for itself, with places to type into.
class CafeSite {
public:
    using Rules = std::map<std::pair<uint32_t, int>, WebPage::Rule>; virtual ~CafeSite() = default; virtual bool owns(const std::string& address) const = 0; virtual std::string html() = 0; virtual const Rules& rules() const = 0; /* the answer is an address to go to; `up`: the page is another one now */ virtual std::optional<std::string> click(const std::string& link, bool& up) = 0; virtual bool typing() const = 0; virtual void leave() = 0; virtual void type(const std::string& c) = 0; virtual void erase() = 0; virtual void enter() = 0;
};
/// The computer in an internet café, with its screen, browser and mouse. What the game would do because of a click is only shown; the saved game stays as it is. Places on the screen go from 0 to 1.
class Cafe {
public:
    explicit Cafe(std::shared_ptr<WebWorld> w, const Data* save = nullptr, uint32_t luck = 1); std::shared_ptr<WebWorld> world; std::shared_ptr<WebMemory> memory; std::string address, url; bool desk = true, waiting = false, changed = true; std::optional<std::string> typing; std::vector<WebScript::Sound> sounds; std::string trouble;
    void visit(const std::string& a, const std::vector<int32_t>& numbers = {}); void go(int by); bool can(int by) const { return spot + by > 0 && spot + by < int(past.size()); } /* an address that was typed and isn't here may be somewhere else; true if so */ std::function<bool(const std::string&)> elsewhere; std::shared_ptr<CafeSite> own; /* `t` is any clock in seconds; lets the page's script go on */ void step(double t);
    void mouse(double x, double y); void press(double x, double y); void drag(double y); void release() { held.reset(); } void wheel(double lines); void type(char32_t c); enum class Key { enter, erase, escape, up, down, pageUp, pageDown, home, end }; void key(Key k); /* for checks: clicks a link by its address */ bool follow(const std::string& link);
    /// The screen without the mouse pointer. It has to be 16 by 9.
    void draw(Photo& p); const Photo* pointer(); WebSheet sheet; double high() const { return desk ? 640 : 537.6; } double top() const { return at; } std::string over;
private:
    struct Visit { std::string address; std::vector<int32_t> numbers; }; std::vector<Visit> past; int spot = 0; std::shared_ptr<const WebPage> shown; std::unique_ptr<WebScript> script; bool built = false; double at = 0, clock = 0, ready = 0, next = 0; bool opening = false; std::optional<double> held; void open(); void show(); void lay(); void link(const std::string& h); void hear(); bool moved(); void scroll(double d); double whole() const { return std::max(high(), sheet.height); } std::string button(double x, double y) const;
};
/// Turns what a script wrote into boxes. `around` is the style of the place it goes into; `folder` is where the page's own pictures are.
std::vector<WebBox> webParts(const std::string& html, const WebStyle& around, WebBox::Kind in, const std::map<std::pair<uint32_t, int>, WebPage::Rule>& rules, const std::string& folder, const std::function<std::string(const std::string&)>& words);
} // namespace iv
