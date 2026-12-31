// WinIV: whole scenes on the graphics card: many people, cars and streets at once.
#pragma once
#include "../src/cutscene.h"
#include <d3d11.h>
#include <mutex>
#include <unordered_map>
#include <wrl/client.h>

/// A moment to draw.
struct Take { iv::View view; std::vector<iv::Showing> cast; const std::vector<iv::Standing>* city = nullptr; std::vector<iv::SceneLight> lights; int hour = 12; };
/// Everything of a scene that is on the graphics card. Any thread may add to it, so that nothing has to wait while a scene plays.
class Stock {
public:
    template <class T> using Ref = Microsoft::WRL::ComPtr<T>;
    struct Piece { Ref<ID3D11Buffer> v, i; Ref<ID3D11ShaderResourceView> tex; UINT count = 0; int mode = 0, bone = 0; bool skinned = false, glows = false; iv::Vec3 tint; }; using Pieces = std::vector<Piece>;
    explicit Stock(ID3D11Device* d) : dev(d) {}
    std::shared_ptr<const Pieces> get(const std::shared_ptr<const iv::Thing>& t); Ref<ID3D11Buffer> crowd(const iv::Standing& s); void prepare(const std::vector<iv::Standing>& l);
private:
    Ref<ID3D11ShaderResourceView> skin(const std::shared_ptr<const iv::Texture>& t); Ref<ID3D11Device> dev; std::mutex lock;
    std::unordered_map<const iv::Thing*, std::pair<std::shared_ptr<const iv::Thing>, std::shared_ptr<const Pieces>>> pieces; std::unordered_map<const iv::Texture*, std::pair<std::shared_ptr<const iv::Texture>, Ref<ID3D11ShaderResourceView>>> skins; std::unordered_map<const iv::Standing*, Ref<ID3D11Buffer>> crowds;
};
