// WinIV: whole scenes on the graphics card: many people, cars and streets at once.
#pragma once
#include "../src/cutscene.h"
#include <d3d11.h>
#include <atomic>
#include <mutex>
#include <unordered_map>
#include <wrl/client.h>

/// A moment to draw. `still` takes the exposure straight to where it would end up; `dt` is how long the last picture was up.
struct Take { iv::View view; std::vector<iv::Showing> cast; const std::vector<iv::Standing>* city = nullptr; const iv::LampGrid* lamps = nullptr; std::shared_ptr<const std::vector<iv::Four>> sea, distant; iv::Mood mood; std::vector<iv::Glow> beams; iv::Cloud smoke; float drift = 0, dt = 1 / 30.f; bool still = false; /* nobody on the streets */ bool empty = false; };
/// Everything of a scene that is on the graphics card. Any thread may add to it, so that nothing has to wait while a scene plays.
class Stock {
public:
    template <class T> using Ref = Microsoft::WRL::ComPtr<T>; using See = Ref<ID3D11ShaderResourceView>;
    struct Piece { Ref<ID3D11Buffer> v, i; See tex, fine, shine; UINT count = 0; /* 0 solid, 1 cut-out, 2 see-through, 3 glowing, 4 dirt */ int mode = 0; int bone = 0, special = 0; bool skinned = false, blended = false; iv::Vec3 tint; iv::Four spec{}; }; using Pieces = std::vector<Piece>;
    struct Lights { See lamps, cells, haze; UINT count = 0; };
    explicit Stock(ID3D11Device* d) : dev(d) {}
    std::shared_ptr<const Pieces> get(const std::shared_ptr<const iv::Thing>& t); Ref<ID3D11Buffer> crowd(const iv::Standing& s); Lights lights(const iv::LampGrid* g); Ref<ID3D11Buffer> sea(const std::shared_ptr<const std::vector<iv::Four>>& s); void prepare(const iv::Place& p);
    /// A place that is no longer shown, and then everything only it needed.
    /* how many screens have television on them */ std::atomic<int> sets{0}; static constexpr UINT screenW = 640, screenH = 480; Ref<ID3D11Texture2D> screen;
    void drop(const iv::Place& p); void tidy(iv::Depot& d);
    See skin(const std::shared_ptr<const iv::Texture>& t);
private:
    See screenSee, darkSee; See onScreen(const iv::Thing& t, size_t mesh); See row(const void* d, size_t bytes, UINT n, DXGI_FORMAT f); Ref<ID3D11Device> dev; std::mutex lock;
    std::unordered_map<const iv::Thing*, std::pair<std::shared_ptr<const iv::Thing>, std::shared_ptr<const Pieces>>> pieces; std::unordered_map<const iv::Texture*, std::pair<std::shared_ptr<const iv::Texture>, See>> skins; std::unordered_map<const iv::Standing*, Ref<ID3D11Buffer>> crowds; std::unordered_map<const iv::LampGrid*, Lights> grids; std::pair<std::shared_ptr<const std::vector<iv::Four>>, Ref<ID3D11Buffer>> wet;
};
