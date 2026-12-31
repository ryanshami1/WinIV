// Checks that need no game: packing, pictures, text, and the steps packages do inside XML files.
#include "edit.h"
#include "mods.h"
#include <iostream>
using namespace iv;
static int bad = 0;
static void one(const std::string& what, const std::string& old, const std::string& steps, const std::string& want, size_t left = 0) {
    std::vector<std::string> missed; std::string got; auto list = "<xml path=\"x\">" + steps + "</xml>";
    try { got = xmlSteps(old, Xml::read(list), list, missed); } catch (const std::exception& e) { got = std::string("! ") + e.what(); }
    bool ok = got == want && missed.size() == left; std::cout << (ok ? "ok   " : "BAD  ") << what << "\n"; if (!ok) { bad++; std::cout << "  wanted " << want << "\n  got    " << got << "\n"; for (auto& m : missed) std::cout << "  left out: " << m << "\n"; }
}
int main() {
    const std::string h = "<?xml version=\"1.0\"?>\r\n<!-- keep  me -->\r\n", a = h + "<cars>\r\n  <car id=\"1\"  fast='yes'><name>Infernus</name><speed>160</speed></car>\r\n  <!-- two -->\r\n  <car id=\"2\"><name>Admiral &amp; co</name><speed>120</speed></car>\r\n  <empty/>\r\n</cars>\r\n";
    auto with = [&](const std::string& from, const std::string& to) { auto s = a; s.replace(s.find(from), from.size(), to); return s; };
    one("nothing to do", a, "", a);
    one("add at the end, lined up", a, "<add xpath=\"/cars\"><car id=\"3\"/></add>", with("<empty/>", "<empty/>\r\n  <car id=\"3\"/>"));
    one("add at the start", a, "<add xpath=\"/cars\" append=\"First\">\n <x/>\n</add>", with("<car id=\"1\"", "<x/>\r\n  <car id=\"1\""));
    one("add before", a, "<add xpath=\"/cars/car[@id='2']\" append=\"Before\"><x/></add>", with("<car id=\"2\"", "<x/>\r\n  <car id=\"2\""));
    one("add after", a, "<add xpath=\"/cars/car[1]\" append=\"After\"><x/></add>", with("</car>", "</car>\r\n  <x/>"));
    one("add into an empty one", a, "<add xpath=\"//empty\"><x>1</x></add>", with("<empty/>", "<empty><x>1</x></empty>"));
    one("replace an element", a, "<replace xpath=\"/cars/car[name='Infernus']/speed\"><speed>200</speed></replace>", with("<speed>160</speed>", "<speed>200</speed>"));
    one("replace words", a, "<replace xpath=\"//car[@id=2]/speed/text()\">99</replace>", with("120", "99"));
    one("replace an attribute", a, "<replace xpath=\"/cars/car[@fast]/@fast\">a &lt; 'b'</replace>", with("'yes'", "'a &lt; &apos;b&apos;'"));
    one("remove an element", a, "<remove xpath=\"//car[last()]\"/>", with("\r\n  <car id=\"2\"><name>Admiral &amp; co</name><speed>120</speed></car>", ""));
    one("remove an attribute", a, "<remove xpath=\"//car[1]/@fast\"/>", with("  fast='yes'", ""));
    one("an attribute whose value starts with its name", "<a id=\"id7\" b=\"1\"/>", "<remove xpath=\"/a/@id\"/>", "<a b=\"1\"/>");
    one("one step after another", a, "<add xpath=\"/cars\"><car id=\"3\"/></add><add xpath=\"//car[@id='3']\"><name>New</name></add>", with("<empty/>", "<empty/>\r\n  <car id=\"3\"><name>New</name></car>"));
    struct { const char *p, *id; } finds[] = {{"//car[contains(name,'Adm')]", "2"}, {"//car[starts-with(name, \"Inf\")]", "1"}, {"//car[speed>130]", "1"}, {"//car[speed &lt; 130]", "2"}, {"//car[not(@fast)]", "2"}, {"/cars/car[@id='9' or @id='2']", "2"}, {"/cars/car[@id='1' and @fast='yes']", "1"}, {"//name[.='Admiral &amp; co']/..", "2"}, {"/*/car[position()=2]", "2"}, {"//speed[text()='160']/../.", "1"}, {"cars/car[2]", "2"}, {"/cars/car[2][speed=120]", "2"}, {"//car[@id!='1']", "2"}, {"//car[(speed=1 or speed=120) and name]", "2"}, {"//*[@id][2]", "2"}};
    for (auto& f : finds) { auto p = std::string(f.p); size_t q = 0; while ((q = p.find('"', q)) != p.npos) { p.replace(q, 1, "&quot;"); q += 6; } std::string tag = "<car id=\"" + std::string(f.id) + "\""; one(std::string("finds ") + f.p, a, "<replace xpath=\"" + p + "/@id\">X</replace>", with(tag, "<car id=\"X\"")); }
    for (auto p : {"//nothing", "/cars/car[9]", "/", "", "//car[", "//car[@]", "count(//car)", "child::cars", "/cars/@none", "//car[1]]"}) one(std::string("leaves out ") + p, a, std::string("<remove xpath=\"") + p + "\"/>", a, 1);
    one("doesn't damage the file", a, "<replace xpath=\"/cars\"><a/><b/></replace><remove xpath=\"/cars\"/><add xpath=\"/cars\" append=\"After\"><b/></add><odd xpath=\"/cars\"/>", a, 4);
    one("not XML", "a = 1", "<remove xpath=\"/a\"/>", "! can't be read as XML");
    std::string l = "<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?><a>caf\xE9</a>"; one("a file in Latin 1", l, "<add xpath=\"/a\"><b>\xC3\xBC</b></add>", "<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?><a>caf\xE9<b>\xFC</b></a>");
    std::string deep(200000, '('); one("a path with no end", a, "<remove xpath=\"//car[" + deep + "\"/>", a, 1);
    auto say = [](bool ok, const std::string& s) { std::cout << (ok ? "ok   " : "BAD  ") << s << "\n"; bad += !ok; };
    for (size_t n : {0, 1, 2, 3, 300, 32768, 32769, 200000}) for (int kind = 0; kind < 4; kind++) { Data d(n); uint32_t r = 7; for (size_t i = 0; i < n; i++) { r = r * 1664525 + 1013904223; d[i] = kind == 0 ? 0 : kind == 1 ? uint8_t(r >> 24) : kind == 2 ? uint8_t(i / 300 % 251) : uint8_t("the same words again "[(i + (r >> 31 & (i % 97 == 0))) % 21]); } auto z = deflate(d); Data o(n); if (z.size() < 6 || (n && !inflate(z.data() + 2, z.size() - 2, o.data(), n)) || o != d) say(false, "packing " + std::to_string(n) + " of kind " + std::to_string(kind)); } say(true, "packing and unpacking");
    { Rgba p{16, 8, Data(16 * 8 * 4)}; for (int y = 0; y < 8; y++) for (int x = 0; x < 16; x++) { auto q = &p.dots[size_t(y * 16 + x) * 4]; q[0] = uint8_t(x < 8 ? 255 : 0); q[1] = 0; q[2] = uint8_t(x < 8 ? 0 : 255); q[3] = uint8_t(y < 4 ? 255 : 0); }
        for (uint32_t f : {DXT1, DXT3, DXT5, 21u}) { Texture t; t.width = 16; t.height = 8; t.format = f; t.data = encodeTexture(p, f); auto g = t.pixels(); bool ok = g.size() == p.dots.size(); for (size_t i = 0; ok && i < g.size(); i += 4) ok = g[i + 3] == p.dots[i + 3] && (!g[i + 3] || (g[i] == p.dots[i] && g[i + 1] == 0 && g[i + 2] == p.dots[i + 2])); say(ok, "a picture as " + t.formatName()); }
        auto s = resized(p, 8, 4), b = resized(p, 64, 32); say(s.dots[0] == 255 && s.dots[2] == 0 && s.dots[3] == 255 && b.dots.size() == 64 * 32 * 4 && b.dots[0] == 255 && b.dots[(31 * 64 + 63) * 4 + 3] == 0, "other sizes"); }
    { auto d = [](const std::string& s) { return Data(s.begin(), s.end()); }; say(edited(d("a\r\nb\nc\r\n"), "a\nb\nX\nc\n") == d("a\r\nb\nX\r\nc\r\n"), "lines keep their ends"); say(edited(d("caf\xE9\r\n"), "caf\xC3\xA9\r\n\xC3\xBC") == d("caf\xE9\r\n\xFC"), "Western letters"); say(edited(d("a\na\na"), "a\na") == d("a\na") && edited(d("a\n"), "") == d("") && edited(d(""), "x\ny") == d("x\r\ny"), "taking lines away"); bool no = false; try { edited(d("a"), "\xE2\x82\xAC"); } catch (const Problem&) { no = true; } say(no && !editable(Data{1, 0, 2}), "what doesn't fit is refused"); }
    std::cout << (bad ? "something is wrong\n" : "all good\n"); return bad ? 1 : 0;
}
