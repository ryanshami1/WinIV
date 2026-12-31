// WinIV: everything that talks to the graphics card. Direct3D 11 for models, Direct2D and DirectWrite for the pages.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d2d1_1.h>
#include <d3d11.h>
#include <dwrite.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <map>
#include <string>
#include "../src/anim.h"
#include "../src/paint.h"
#include "stage.h"

using Microsoft::WRL::ComPtr;
struct Box { float x = 0, y = 0, w = 0, h = 0; bool has(float a, float b) const { return a >= x && b >= y && a < x + w && b < y + h; } D2D1_RECT_F rect() const { return D2D1::RectF(x, y, x + w, y + h); } };

std::wstring wide(const std::string& s);
std::string narrow(const std::wstring& s);
/// Stops with a message when Windows says no.
void ok(HRESULT h, const char* what);

/// A model on its way to the screen: pictures are already unpacked, so that this can be made on another thread.
struct Picture { int width = 0, height = 0; iv::Data rgba; };
struct Scene { iv::Model model; std::map<std::string, Picture> pictures; /* the meshes that are shown */ size_t first = 0, count = SIZE_MAX; /* what moves its corners away from rest, bone by bone, and where it is moved as a whole */ std::vector<iv::Matrix> pose; iv::Vec3 shift; };
using iv::Camera;

class Gpu {
public:
    /// `software` draws without a graphics card, which is how the build machine takes its pictures.
    explicit Gpu(bool software);
    void window(HWND w);
    void offscreen(int w, int h);
    void resize(int w, int h);
    void begin(float scale);
    /// False when the graphics card went away and everything has to be made anew.
    bool end();
    void savePng(const std::filesystem::path& p);

    void fill(Box b, uint32_t rgb, float a = 1);
    void frame(Box b, uint32_t rgb, float a, float line);
    void line(float x0, float y0, float x1, float y1, uint32_t rgb, float a, float wide); void dot(float x, float y, float size, uint32_t rgb, float a = 1);
    void clip(Box b); void unclip();
    /// `align`: 0 left, 1 middle, 2 right.
    void text(const std::wstring& s, Box b, float size, uint32_t rgb = 0xFFFFFF, float a = 1, int weight = 400, int align = 0, bool wrap = false, bool fixed = false);
    float width(const std::wstring& s, float size, int weight = 400);
    /* one of the signs that come with Windows, by its number in Segoe MDL2 Assets */ void icon(wchar_t c, Box b, float size, uint32_t rgb = 0xFFFFFF, float a = 1);
    void logo(Box b, bool dark);
    /// With a board of grey squares behind it, to show where a file's picture is see-through, or without.
    void picture(const Picture& p, Box b, bool board = true);
    /// A small picture that stays the same, such as a logo. Several can be on a page.
    void image(const Picture& p, Box b); void forgetImages() { images.clear(); }
    void forgetPicture() { shown = nullptr; bitmap.Reset(); }
    void scene(const Scene& s, Box b, const Camera& c);
    void forgetScene() { loaded = nullptr; parts.clear(); worn.clear(); }
    /// Sends a piece of one of the model's pictures again.
    void repaint(const Scene& s, const std::string& name, iv::Easel::Area a);
    /// A moment of a cutscene, and the same as dots: blue, green, red and nothing.
    void stage(const Take& t, Box b); iv::Data shoot(const Take& t, int w, int h); void forgetStage() { stock = std::make_shared<Stock>(dev.Get()); } std::shared_ptr<Stock> stock; /* the picture on every television set */ void television(int w, int h, const std::vector<uint8_t>& rgba);
    float fade = 1;
private:
    struct Part { ComPtr<ID3D11Buffer> v, i; ComPtr<ID3D11ShaderResourceView> tex; UINT count = 0; int bucket = 0; size_t mesh = 0; bool skinned = false; int bone = 0; };
    IDWriteTextFormat* format(float size, int weight, bool fixed);
    ID2D1SolidColorBrush* ink(uint32_t rgb, float a);
    void target(); void upload(const Scene& s); void room(UINT w, UINT h);
    ComPtr<ID3D11Device> dev; ComPtr<ID3D11DeviceContext> ctx; ComPtr<ID2D1Factory1> d2d; ComPtr<ID2D1Device> dd; ComPtr<ID2D1DeviceContext> dc; ComPtr<IDWriteFactory> write;
    ComPtr<IDXGISwapChain1> chain; ComPtr<ID3D11Texture2D> off; ComPtr<ID2D1SolidColorBrush> brush; ComPtr<ID2D1Bitmap1> back;
    std::map<std::tuple<int, int, bool>, ComPtr<IDWriteTextFormat>> formats; std::map<int, ComPtr<IDWriteTextFormat>> signs;
    const Picture* shown = nullptr; ComPtr<ID2D1Bitmap1> bitmap; std::map<const Picture*, ComPtr<ID2D1Bitmap1>> images;
    const Scene* loaded = nullptr; std::vector<Part> parts; std::map<std::string, ComPtr<ID3D11ShaderResourceView>> worn; float scale = 1;
    ComPtr<ID3D11VertexShader> vs; ComPtr<ID3D11PixelShader> ps; ComPtr<ID3D11InputLayout> layout; ComPtr<ID3D11Buffer> knobs, joints; ComPtr<ID3D11SamplerState> sampler; ComPtr<ID3D11RasterizerState> both; ComPtr<ID3D11BlendState> mix; ComPtr<ID3D11DepthStencilState> look; ComPtr<ID3D11ShaderResourceView> white;
    UINT rw = 0, rh = 0; ComPtr<ID3D11Texture2D> many, one, depth; ComPtr<ID3D11RenderTargetView> rtv; ComPtr<ID3D11DepthStencilView> dsv; ComPtr<ID2D1Bitmap1> oneBitmap;
    void readyStage(); void drawStage(const Take& t); std::shared_ptr<struct Lighting> lit; ComPtr<ID3D11RenderTargetView> oneTo; ComPtr<ID3D11Texture2D> copy; int copyW = 0, copyH = 0;
};
void writePng(const std::filesystem::path& p, int w, int h, const uint8_t* rgba);
