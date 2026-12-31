// WinIV: the game's cutscenes. Reading the files, and what is where at any moment.
#pragma once
#include "more.h"
#include "world.h"
#include <atomic>
#include <future>

namespace iv {
class Ground;
struct CutModel { int id = 0; std::string model, anim, face; };
/// What plays, when, and on whose body. The place and turn are from that bone.
struct CutEffect { std::string name; int model = -1, bone = 0; double start = 0, end = 0; Vec3 at, turn; };
struct Subtitle { double start = 0, length = 0; std::string key; };
struct CutSection {
    std::vector<CutModel> models; std::vector<std::string> lights; std::vector<CutEffect> effects; Vec3 offset; double start = 0, duration = 0; std::string audio, anim, camera = "camera_0";
    std::map<int, std::vector<int>> paint, lostBones; std::vector<std::pair<Vec3, std::string>> removed; std::map<int, std::vector<Wear>> wear; std::map<int, std::vector<Prop>> worn;
};
struct CutFile { std::string block; std::vector<Subtitle> lines; std::vector<CutSection> sections; double duration() const { return sections.empty() ? 0 : sections.back().start + sections.back().duration; } static CutFile read(const Data& d); };

/// Where someone looks from: along +Y with +Z up, as the game does. `fov` is up and down, in degrees.
struct View { Vec3 eye; Quat turn; float fov = 45; };
/// One thing at one moment: `skin` moves each bone's corners from rest to where they are in the world.
struct Showing { std::shared_ptr<const Thing> thing; std::vector<Matrix> skin; Vec3 at; /* whose part it is in a cutscene */ std::string part{}; };
struct SceneLight { Vec3 at; float range = 1; Vec3 color, aim; float cone = 0; };
struct Standing { std::shared_ptr<const Thing> thing; std::vector<Matrix> at; bool indoors = false; };
/// A piece of city with its lamps.
struct Place { std::vector<Standing> things; LampGrid lamps; };
Place placeAround(Depot& depot, const std::string& episode, const std::vector<Vec3>& eyes, float radius, float farthest, const World::Gone& gone = {}, const std::atomic<bool>* stop = nullptr, const std::function<void(double)>& told = nullptr, const World::Changes* changes = nullptr);

/// All cutscenes of a game with their sound.
struct SoundSpan { const Item* file; double from, at, length; };
struct SceneInfo { const Item* file = nullptr; std::string name, episode; CutFile cut; std::vector<SoundSpan> sound; };
std::vector<SceneInfo> allScenes(const Library& lib);

/// Anything that can be played like a scene.
struct Play {
    virtual ~Play() = default; Sound sound; virtual double duration() const = 0;
    /// Nothing when the game has no animation for this scene.
    virtual std::optional<View> camera(double t) const = 0; virtual std::vector<Showing> cast(double t) const = 0; virtual std::vector<SceneLight> lights(double t) const = 0; virtual const std::vector<Standing>& city(double t) const = 0; virtual std::string line(double t) const = 0;
    virtual const LampGrid* lamps(double) const { return nullptr; } /* small lights that move, like those of cars */ virtual std::vector<Glow> beams(double) const { return {}; } /* smoke, fire and rain. `dt` is how long the last picture was up */ virtual Cloud effects(double, const View&, Weather, float /*dt*/) const { return {}; } std::shared_ptr<const TimeCycle> cycle; std::shared_ptr<const std::vector<Four>> sea; /* the lights of far streets */ std::shared_ptr<const std::vector<Four>> distant; bool roofed(double t, Vec3 eye) const;
};
/// The light on what is seen. It remembers the last picture: a cut changes the light at once, walking through a door takes a moment.
struct Mood { Daylight light; Vec3 sun; float hour = 12, night = 0, lampPower = 1, inside = 0; Weather weather = Weather::clear; bool jumped = true; std::vector<SceneLight> spots; void look(const Play& p, double t, const View& v, float hour, Weather w, float dt); private: std::optional<View> last; Vec3 roofAt{1e9f, 0, 0}; bool roof = false; };
/// How each bone of the face has to be moved and turned for an animation to fit another face than the one it was made for. Empty if it fits.
struct Fit { Vec3 by; Quat turn; }; using Fits = std::vector<Fit>; /* when it isn't known whose face that was */ Fits faceShift(const Clip& face, const Skeleton& s); /* and when it is */ Fits faceShift(const Clip& face, const Skeleton& from, const Skeleton& to);
/// Someone else who plays a part in a scene, by the usual one's model in small letters.
struct Actor { std::string model, episode; bool operator==(const Actor& o) const { return model == o.model && episode == o.episode; } }; using Parts = std::map<std::string, Actor>;
/// Who can play a part: the main characters first, whose faces move, then everyone from the street.
struct Player { std::string title, detail; Actor who; bool talks; }; std::vector<Player> players(const Depot& d); /* the people in a scene, in the order they come in */ std::vector<std::string> peopleIn(const Depot& d, const SceneInfo& s);
/// What is kept about them: for each scene its parts.
std::string writeParts(const std::map<std::string, Parts>& all); std::map<std::string, Parts> readParts(const std::string& text);
/// One loaded scene.
class Cutscene : public Play {
public:
    /// `stop` can end the loading early; `told` hears what it is at.
    Cutscene(Depot& depot, const SceneInfo& info, const std::atomic<bool>* stop = nullptr, const std::function<void(const std::string&)>& told = nullptr, Parts parts = {});
    SceneInfo info; /* who plays someone else's part; may only change where the scene is drawn */ Parts parts; std::vector<std::string> missing; double duration() const override { return info.cut.duration(); }
    std::optional<View> camera(double t) const override; std::vector<Showing> cast(double t) const override; std::vector<SceneLight> lights(double t) const override; const std::vector<Standing>& city(double t) const override; std::string line(double t) const override; const LampGrid* lamps(double t) const override; Cloud effects(double t, const View& v, Weather w, float dt) const override; bool surrounded = false;
    /// Loads the city around it. It may come after the rest, on another thread; nothing else changes.
    std::vector<Place> surround(const std::atomic<bool>* stop = nullptr, const std::function<void(double)>& told = nullptr); void show(std::vector<Place> l) { places = std::move(l); surrounded = true; }
private:
    std::pair<size_t, float> section(double t) const; float frame(float f, const Clip* cam) const; const Clip* clip(size_t s, const std::string& n) const; /* how far a face has to move to sit right on this body, bone by bone; nothing if it does */ const Fits& fitting(const Clip& face, const Thing& t, const Thing* usual) const; /* whoever plays this part */ std::shared_ptr<const Thing> body(const CutSection& s, const CutModel& m, std::shared_ptr<const Thing>* usual = nullptr) const; mutable std::map<std::tuple<const Clip*, const Thing*, const Thing*>, Fits> fits; mutable std::mutex fitLock; Depot& depot; std::vector<std::map<std::string, Clip>> clips; std::vector<Place> places; std::vector<size_t> placeOf; std::vector<std::pair<Subtitle, std::string>> words;
    std::optional<Matrix> holder(const CutEffect& e, size_t s, float f) const; mutable std::map<size_t, Playing> runs; mutable double ran = -1; mutable Rain rain; mutable std::map<size_t, std::shared_future<std::shared_ptr<const Ground>>> grounds;
};
} // namespace iv
