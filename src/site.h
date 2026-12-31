// WinIV: websites the player makes for the game's internet cafés, and www.websitebuilder.com, which makes them from inside a café. MacIV keeps the same files.
#pragma once
#include "json.h"
#include "shape.h"
#include "web.h"

namespace iv {
/// A few pages, each a column of blocks.
struct MySite {
    enum class Kind { heading, text, picture, beside, link, line, gap }; static constexpr int kinds = 7; static const char* word(Kind k); static const char* key(Kind k);
    struct Block { Kind kind = Kind::text; std::string text, link, picture; /* 0 left, 1 right, 2 middle */ int align = 0, size = 14; std::optional<uint32_t> ink, back; Block() = default; explicit Block(Kind k, std::string t = "") : kind(k), text(std::move(t)), align(k == Kind::picture || k == Kind::link ? 2 : 0), size(k == Kind::heading ? 26 : 14) {} bool operator==(const Block&) const = default; };
    struct Page { std::string name, title; uint32_t back = 0xFFFFFF, ink = 0, links = 0x0033FF; std::vector<Block> blocks; bool operator==(const Page&) const = default; };
    /// `id` is the folder it is kept in.
    std::string id, address, author; std::vector<Page> pages; bool operator==(const MySite&) const = default;
    /// Sizes the game's own pages use.
    static constexpr int sizes[] = {12, 13, 14, 16, 18, 26, 30}; static MySite fresh(int n); static std::string newId();
    /// What is wrong with an address, or nothing. The game's own websites look like www.name.com or name.blogsnobs.org. `own`: it is already in the game because the player put it there.
    static std::string wrong(const std::string& a, const Library* lib, bool own = false);
    /// Where a link goes: `page:news` is another page of this site, anything else an address in the game.
    std::string target(const std::string& l) const { return l.compare(0, 5, "page:") ? l : address + "/" + l.substr(5) + ".html"; }
    /// Makes sure that a site from someone else has nothing in it that a site made here couldn't have.
    MySite checked() const; std::set<std::string> pictures() const; std::string json() const; static std::optional<MySite> read(const std::string& s);
};

/// Writes pages the way the game keeps its own. The marks for each kind of box come from a page in the player's own game.
class SitePattern {
public:
    /// The game's page is 640 wide, but its scroll bar covers the right edge.
    static constexpr float width = 624; explicit SitePattern(const Library& lib); using Find = std::function<std::optional<Rgba>(const std::string&)>; Data page(const MySite::Page& p, const MySite& s, const Find& picture) const;
private:
    std::array<uint32_t, 4> marks{}; uint32_t shelf = 0, texture = 0, top = 0;
};

/// Where the websites someone makes are kept until they put them somewhere. `load` opens a picture file of any kind.
class SiteShelf {
public:
    using Load = std::function<Rgba(const fs::path&)>; SiteShelf(fs::path d, Load l) : dir(std::move(d)), load(std::move(l)) {} const fs::path dir;
    std::vector<MySite> list() const; void save(const MySite& s) const; void remove(const MySite& s) const; fs::path folder(const MySite& s) const { return dir / path(s.id); } std::optional<Rgba> image(const MySite& s, const std::string& n) const;
    /// Copies a picture in, no larger than a page can show. The answer is its name.
    std::string add(const fs::path& p, const MySite& s) const; /* the files the game reads, one for each page */ std::vector<Write> writes(const MySite& s, const SitePattern& like) const;
    /// The file to send in: the words as plain data and the pictures, no program code. And opening someone else's.
    Data pack(const MySite& s) const; MySite open(const fs::path& zip) const;
private:
    Load load; std::string keep(Rgba p, const MySite& s) const;
};
/// A picture as a .png file.
Data png(const Rgba& p);
/// Files in a zip, kept as they are; and reading one, with a limit on how much comes out of it.
Data zipped(const std::vector<std::pair<std::string, Data>>& files); std::map<std::string, Data> unzipped(const Data& d, size_t most = 100000000, size_t files = 200);

/// www.websitebuilder.com. It isn't one of the game's own websites. What is built on it goes on the same shelf as the websites from the maker.
class WebBuilder : public CafeSite {
public:
    static constexpr const char *address = "www.websitebuilder.com", *under = ".websitebuilder.com"; enum class Step { front, name, look, words, done } step = Step::front;
    struct Look { const char *name, *about; uint32_t back, ink, links, bar, barInk; }; static const Look looks[6];
    /// `built` is called when a site was put online, so that the world can show it.
    WebBuilder(std::shared_ptr<const Library> l, std::shared_ptr<const SiteShelf> s, std::function<void()> built) : lib(std::move(l)), shelf(std::move(s)), told(std::move(built)) {}
    static bool is(const std::string& a); bool owns(const std::string& a) const override { return is(a); } std::string html() override; const Rules& rules() const override { return styles; } std::optional<std::string> click(const std::string& link, bool& up) override; bool typing() const override { return !field.empty(); } void leave() override { field.clear(); } void type(const std::string& c) override; void erase() override; void enter() override;
    MySite made(const std::string& at) const; std::string site() const { return name + under; }
private:
    struct Piece { enum class Kind { headline, text, friend_, counter, line } kind; std::string words; int n = 0; /* what stands there before anything is typed; the first key takes it away */ bool starter = false; }; std::shared_ptr<const Library> lib; std::shared_ptr<const SiteShelf> shelf; std::function<void()> told; std::string name, title, field, trouble, last; int look = 0; std::vector<Piece> pieces; Rules styles;
    std::string wrong() const; std::string* target(size_t& most, Piece** p = nullptr); std::string put(const std::string& w, uint32_t ink, int size, bool line = false); std::string link(const std::string& to, const std::string& w, uint32_t ink, int size, bool line = false); std::string box(const std::string& n, const std::string& v, int wide); std::string press(int n, const std::string& t, uint32_t c, int wide = 220); std::string middle(); std::string trail();
};
} // namespace iv
