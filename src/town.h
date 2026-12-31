// WinIV: the living city, to walk and fly around in. Its traffic, people, boats, trains and what flies over it. Nothing in here touches the game's files.
#pragma once
#include "roads.h"
#include <condition_variable>
#include <deque>
#include <set>

namespace iv {
/// The trains' lines: points along the rails, and where the stations are. The subway goes round and round, the cable cars go there and back.
struct Rails {
    struct Car { Vec3 at; float yaw, pitch; };
    struct Track { std::vector<Vec3> points; std::vector<float> along, stops; bool loop = true; float length() const { return along.empty() ? 0 : along.back(); } float wrap(float s) const; Vec3 at(float s) const; Car car(float s, float half = 7.4f) const; std::pair<float, float> nearest(Vec3 p) const; float ahead(float s) const; static std::optional<Track> read(const std::string& text, bool loop); };
    struct Train { int track = 0, cars = 1; float s = 0, speed = 14, wait = 0; bool back = false; float clear = 0; };
    static constexpr float size = 17.9f; std::vector<Track> tracks; std::vector<Train> timetable() const; void step(std::vector<Train>& all, float dt) const; static void ride(Train& r, const Track& t, float dt, float room);
};

/// How something looks: a car, a person or an object.
struct Look { char kind = 'c'; std::string model, episode; std::vector<int> paint; int style = 0; std::string key() const; };
/// Its model, and what is worth knowing about it. `foot` is how far its lowest point is below its middle.
struct Figure { std::shared_ptr<const Thing> thing; float foot = 0; std::vector<int> wheels, forks; int seat = -1, saddle = -1; bool boat = false, bladed = false; Vec3 size; };

/// What people can do, with the game's own animations.
struct Act { const char *id, *file, *clip, *herFile, *herClip; static const std::vector<Act>& all(); static bool her(const std::string& model); };

class Town : public Play {
public:
    /// What a renderer needs to know. All but `gone` may come from another thread.
    struct Hooks { std::function<void(const Place&)> place; std::function<void(const std::shared_ptr<const Thing>&)> thing; std::function<void(const Place&)> gone; std::function<void()> tidy; };
    Town(Depot& depot, const std::string& episode, Hooks hooks = {}, uint32_t seed = 1); ~Town(); Town(const Town&) = delete;

    // The camera, and what is held down.
    struct Keys { bool ahead = false, back = false, left = false, right = false, up = false, down = false, fast = false; } keys; Vec3 eye{30, 480, 18}; float yaw = 0, pitch = -0.06f, fov = 55, pace = 22; bool walking = false, alive = true; float hour = 17.4f;
    View view() const; void turn(float dx, float dy); void walk(bool on); void jump(); void go(float x, float y);
    /// Moves everything on.
    void step(float dt); /* true once all around the camera is loaded */ bool settled(); std::string why() const { return trouble; }
    std::string where() const { return nearest(zones_, eye.x, eye.y); } const std::vector<Zone>& zones() const { return zones_; }
    std::optional<float> water(Vec3 p) const; const Ground* ground() const { return floor.get(); } const Roads& roads() const { return streets; }

    // Everything as it is now.
    double duration() const override { return 0; } std::optional<View> camera(double) const override { return view(); } std::vector<Showing> cast(double) const override; std::vector<SceneLight> lights(double) const override; const std::vector<Standing>& city(double) const override; std::string line(double) const override { return ""; } const LampGrid* lamps(double) const override; std::vector<Glow> beams(double) const override; Cloud effects(double, const View& v, Weather w, float dt) const override;

    enum class Sort { car, bike, boat, train, heli, plane }; Sort sort(const std::string& model) const;
    struct Car { Look look; Vec3 at; float yaw = 0, pitch = 0, roll = 0, speed = 0; std::vector<Roads::Way> ways; int i = 1, link = -1, lane = 0; float spin = 0, steer = 0, waited = 0, push = 0; bool loop = false, done = false; float top = 12, braking = 0, stood = 0; std::optional<Look> driver; Sort sort = Sort::car; std::optional<Vec3> home, goal; Vec3 vel; float floor = 0; int id = 0; /* it has run into someone going the same way: drop back, or take no notice of who does */ bool yields = false; int over = 0; float turned() const { return sort == Sort::plane ? yaw - 3.14159265f : yaw; } };
    struct Walker { Look look; Vec3 at; float yaw = 0; int link = -1, from = 0, to = 0; float side = 1, off = 0, want = 0; std::string act, above; double next = 0; int stuck = 0; double age = 0; };
    struct Parked { Vec3 at, way; Look look; };
    std::vector<Car> cars, boats, air; std::vector<Walker> walkers; std::vector<Parked> parked; std::vector<Rails::Train> trains; Rails rails;
private:
    struct Other { int id; Vec3 at; float wide; Vec3 going; };
    const Figure* figure(const Look& l, bool simple = false) const; const Clip* clip(const Look& who, const std::string& act) const; const Clip* clip(const std::string& file, const std::string& name) const; void work(std::function<void()> f) const; void hands(); void stream(); void empty();
    Look newCar(bool still); std::optional<Look> newPerson(); void letGo(const Look& l); void grow(Car& c); std::optional<Car> start(const Look& l, int link, int lane, float s); Vec3 ahead(const Car& c, float d) const; void drive(Car& c, float dt, const std::vector<Other>& others); void settle(Car& c, float dt); std::optional<float> under(Vec3 p) const;
    std::optional<float> pavement(Vec3 from, Vec3 out) ; void onward(Walker& w); void stroll(Walker& w, float dt); bool turning(const Walker& w) const; bool inView(Vec3 p) const; void fill(); void sail(); void sky(float dt); void chopper(Car& c, float dt); void jet(Car& c, float dt); std::optional<float> roof(Vec3 p, float wide) const; void onFoot(float dt); void drop();
    Matrix placed(const Car& c, float foot) const; void show(std::vector<Showing>& o, const Figure& f, const Matrix& at, const std::vector<Matrix>* pose = nullptr) const; std::optional<std::vector<Matrix>> wheels(const Figure& f, float spin, float steer) const; void seat(std::vector<Showing>& o, const Look& who, const Figure& car, const Matrix& at, const Car& c) const;
    Depot& depot; std::string episode; Hooks hooks; mutable Dice dice; Roads streets, sea_; Population people; std::vector<Zone> zones_; struct Kind { Sort sort; std::string clips; }; std::map<std::string, Kind> kinds; std::map<uint32_t, std::string> models; std::vector<Look> carPool, pedPool, boatPool; Population::Mix mix;
    std::shared_ptr<const Place> place; std::shared_ptr<const Ground> floor; std::optional<Vec3> loadedAt, floorAt, parkedAt; bool filled = false, loading = false, dropWanted = false; double clock = 0, checked = 0, lastBoat = 0; float fall = 0, nextAir = 4; std::string trouble; int ids = 0;
    // What the other threads do.
    struct Fresh { std::shared_ptr<const Place> place; std::shared_ptr<const Ground> floor; Vec3 at; bool ready = false; std::string wrong; }; Fresh fresh; mutable std::mutex lock; mutable std::condition_variable bell; mutable std::deque<std::function<void()>> jobs; std::vector<std::thread> crew; std::atomic<bool> stop{false}; mutable int busy = 0;
    mutable std::map<std::string, std::shared_ptr<const Figure>> figures; mutable std::set<std::string> asked; mutable std::map<std::string, std::shared_ptr<const Clip>> clips; mutable std::map<std::string, std::vector<Matrix>> sat; mutable Rain rain; mutable double fell = 0;
};
} // namespace iv
