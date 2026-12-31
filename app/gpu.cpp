#include "gpu.h"
#include <DirectXMath.h>
#include <d3dcompiler.h>
#include <wincodec.h>
#include <algorithm>
#include <cmath>
using namespace DirectX;

std::wstring wide(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0); std::wstring o(size_t(n), 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), o.data(), n); return o; }
std::string narrow(const std::wstring& s) { int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr); std::string o(size_t(n), 0); WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), o.data(), n, nullptr, nullptr); return o; }
void ok(HRESULT h, const char* what) { if (FAILED(h)) { char b[200]; snprintf(b, sizeof b, "%s didn't work (Windows says %08lX).", what, static_cast<unsigned long>(h)); throw iv::Problem(b); } }

static const char* shader = R"(
cbuffer Knobs : register(b0) { row_major float4x4 all; float4 eye; float4 kind; };
Texture2D tex : register(t0); SamplerState smp : register(s0);
struct V { float4 at : SV_Position; float3 n : NORMAL; float2 uv : TEXCOORD0; float3 to : TEXCOORD1; };
cbuffer Joints : register(b1) { float4 bone[768]; };
V vs(float3 p : POSITION, float3 n : NORMAL, float2 uv : TEXCOORD, float4 w : BLENDWEIGHT, uint4 b : BLENDINDICES) {
    V o; if (kind.y > 0) {
        if (kind.y > 1) { w = float4(1, 0, 0, 0); b = uint4(uint(kind.z), 0, 0, 0); } else { float s = dot(w, 1); w = s > 0 ? w / s : float4(1, 0, 0, 0); }
        float4 r0 = 0, r1 = 0, r2 = 0; for (int k = 0; k < 4; k++) { uint i = b[k] * 3; r0 += bone[i] * w[k]; r1 += bone[i + 1] * w[k]; r2 += bone[i + 2] * w[k]; }
        float4 q = float4(p, 1); p = float3(dot(r0, q), dot(r1, q), dot(r2, q)); n = float3(dot(r0.xyz, n), dot(r1.xyz, n), dot(r2.xyz, n));
    }
    o.at = mul(float4(p, 1), all); o.n = n; o.uv = uv; o.to = eye.xyz - p; return o; }
float4 ps(V i) : SV_Target {
    float4 c = tex.Sample(smp, i.uv); if (kind.x == 3) clip(c.a - 0.4);
    float3 n = i.n * rsqrt(max(dot(i.n, i.n), 1e-8)), to = normalize(i.to); if (dot(n, to) < 0) n = -n;
    float sun = saturate(dot(n, normalize(float3(-0.4, -0.5, 0.75)))), sky = 0.5 + 0.5 * n.z, front = saturate(dot(n, to));
    float a = kind.x == 1 || kind.x == 2 ? c.a : 1;
    return float4(c.rgb * (0.32 + 0.24 * sky + 0.5 * sun + 0.18 * front) * a, a);
})";

Gpu::Gpu(bool software) {
    UINT f = D3D11_CREATE_DEVICE_BGRA_SUPPORT; D3D_FEATURE_LEVEL want[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    HRESULT h = software ? E_FAIL : D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, f, want, 3, D3D11_SDK_VERSION, &dev, nullptr, &ctx);
    if (FAILED(h)) ok(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, f, want, 3, D3D11_SDK_VERSION, &dev, nullptr, &ctx), "Starting Direct3D");
    forgetStage(); ok(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d.GetAddressOf()), "Starting Direct2D"); ComPtr<IDXGIDevice> g; ok(dev.As(&g), "Finding the graphics card");
    ok(d2d->CreateDevice(g.Get(), &dd), "Starting Direct2D"); ok(dd->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc), "Starting Direct2D");
    ok(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(write.GetAddressOf())), "Starting DirectWrite"); ok(dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1), &brush), "Making a brush");
    auto build = [](const char* entry, const char* model) { ComPtr<ID3DBlob> b, e; if (FAILED(D3DCompile(shader, strlen(shader), nullptr, nullptr, nullptr, entry, model, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &b, &e))) throw iv::Problem(e ? static_cast<const char*>(e->GetBufferPointer()) : "The shader couldn't be built."); return b; };
    auto v = build("vs", "vs_4_0"), p = build("ps", "ps_4_0"); ok(dev->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &vs), "Making a shader"); ok(dev->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &ps), "Making a shader");
    static_assert(sizeof(iv::Vertex) == 44); D3D11_INPUT_ELEMENT_DESC e[] = {{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0}, {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0}, {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0}, {"BLENDWEIGHT", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 36, D3D11_INPUT_PER_VERTEX_DATA, 0}, {"BLENDINDICES", 0, DXGI_FORMAT_R8G8B8A8_UINT, 0, 40, D3D11_INPUT_PER_VERTEX_DATA, 0}};
    ok(dev->CreateInputLayout(e, 5, v->GetBufferPointer(), v->GetBufferSize(), &layout), "Describing the corners");
    CD3D11_BUFFER_DESC k(96, D3D11_BIND_CONSTANT_BUFFER); ok(dev->CreateBuffer(&k, nullptr, &knobs), "Making a buffer"); CD3D11_BUFFER_DESC j(768 * 16, D3D11_BIND_CONSTANT_BUFFER); ok(dev->CreateBuffer(&j, nullptr, &joints), "Making a buffer");
    CD3D11_SAMPLER_DESC s(D3D11_DEFAULT); s.Filter = D3D11_FILTER_ANISOTROPIC; s.MaxAnisotropy = 8; s.AddressU = s.AddressV = D3D11_TEXTURE_ADDRESS_WRAP; ok(dev->CreateSamplerState(&s, &sampler), "Making a sampler");
    CD3D11_RASTERIZER_DESC r(D3D11_DEFAULT); r.CullMode = D3D11_CULL_NONE; r.MultisampleEnable = TRUE; ok(dev->CreateRasterizerState(&r, &both), "Setting up drawing");
    CD3D11_BLEND_DESC b(D3D11_DEFAULT); auto& t = b.RenderTarget[0]; t.BlendEnable = TRUE; t.SrcBlend = t.SrcBlendAlpha = D3D11_BLEND_ONE; t.DestBlend = t.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA; ok(dev->CreateBlendState(&b, &mix), "Setting up drawing");
    CD3D11_DEPTH_STENCIL_DESC d(D3D11_DEFAULT); d.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO; d.DepthFunc = D3D11_COMPARISON_LESS_EQUAL; ok(dev->CreateDepthStencilState(&d, &look), "Setting up drawing");
    uint32_t w = 0xFFC8C8C8; CD3D11_TEXTURE2D_DESC wd(DXGI_FORMAT_R8G8B8A8_UNORM, 1, 1, 1, 1); D3D11_SUBRESOURCE_DATA wi{&w, 4, 0}; ComPtr<ID3D11Texture2D> wt; ok(dev->CreateTexture2D(&wd, &wi, &wt), "Making a texture"); ok(dev->CreateShaderResourceView(wt.Get(), nullptr, &white), "Making a texture");
}
void Gpu::window(HWND w) {
    ComPtr<IDXGIDevice> g; ComPtr<IDXGIAdapter> a; ComPtr<IDXGIFactory2> f; ok(dev.As(&g), "Finding the graphics card"); ok(g->GetAdapter(&a), "Finding the graphics card"); ok(a->GetParent(IID_PPV_ARGS(&f)), "Finding the graphics card");
    DXGI_SWAP_CHAIN_DESC1 d{}; d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount = 2; d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL; d.Scaling = DXGI_SCALING_NONE;
    ok(f->CreateSwapChainForHwnd(dev.Get(), w, &d, nullptr, nullptr, &chain), "Connecting the window"); f->MakeWindowAssociation(w, DXGI_MWA_NO_ALT_ENTER); target();
}
void Gpu::offscreen(int w, int h) { back.Reset(); dc->SetTarget(nullptr); CD3D11_TEXTURE2D_DESC d(DXGI_FORMAT_B8G8R8A8_UNORM, UINT(w), UINT(h), 1, 1, D3D11_BIND_RENDER_TARGET); off.Reset(); ok(dev->CreateTexture2D(&d, nullptr, &off), "Making a picture"); target(); }
void Gpu::target() {
    ComPtr<IDXGISurface> s; if (chain) ok(chain->GetBuffer(0, IID_PPV_ARGS(&s)), "Drawing in the window"); else ok(off.As(&s), "Drawing a picture");
    auto p = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE)); ok(dc->CreateBitmapFromDxgiSurface(s.Get(), &p, &back), "Drawing in the window"); dc->SetTarget(back.Get());
}
void Gpu::resize(int w, int h) { if (!chain || w < 1 || h < 1) return; dc->SetTarget(nullptr); back.Reset(); ctx->ClearState(); ctx->Flush(); ok(chain->ResizeBuffers(0, UINT(w), UINT(h), DXGI_FORMAT_UNKNOWN, 0), "Changing the window's size"); target(); }
void Gpu::begin(float s) { scale = s; dc->SetDpi(96 * s, 96 * s); dc->BeginDraw(); dc->SetTransform(D2D1::Matrix3x2F::Identity()); dc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); dc->Clear(D2D1::ColorF(0x121214)); }
bool Gpu::end() { HRESULT h = dc->EndDraw(); if (h == D2DERR_RECREATE_TARGET) return false; ok(h, "Drawing"); if (chain) { h = chain->Present(1, 0); if (h == DXGI_ERROR_DEVICE_REMOVED || h == DXGI_ERROR_DEVICE_RESET) return false; ok(h, "Showing the picture"); } return true; }
void Gpu::savePng(const std::filesystem::path& p) {
    D3D11_TEXTURE2D_DESC d; off->GetDesc(&d); d.BindFlags = 0; d.Usage = D3D11_USAGE_STAGING; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; ComPtr<ID3D11Texture2D> t; ok(dev->CreateTexture2D(&d, nullptr, &t), "Reading the picture"); ctx->CopyResource(t.Get(), off.Get());
    D3D11_MAPPED_SUBRESOURCE m; ok(ctx->Map(t.Get(), 0, D3D11_MAP_READ, 0, &m), "Reading the picture"); iv::Data o(size_t(d.Width) * d.Height * 4);
    for (UINT y = 0; y < d.Height; y++) { auto s = static_cast<const uint8_t*>(m.pData) + size_t(m.RowPitch) * y; for (UINT x = 0; x < d.Width; x++) { auto q = &o[(size_t(y) * d.Width + x) * 4]; q[0] = s[4 * x + 2]; q[1] = s[4 * x + 1]; q[2] = s[4 * x]; q[3] = 255; } }
    ctx->Unmap(t.Get(), 0); writePng(p, int(d.Width), int(d.Height), o.data());
}

ID2D1SolidColorBrush* Gpu::ink(uint32_t c, float a) { brush->SetColor(D2D1::ColorF(c, a * fade)); return brush.Get(); }
void Gpu::fill(Box b, uint32_t c, float a) { dc->FillRectangle(b.rect(), ink(c, a)); }
void Gpu::frame(Box b, uint32_t c, float a, float l) { Box i{b.x + l / 2, b.y + l / 2, b.w - l, b.h - l}; dc->DrawRectangle(i.rect(), ink(c, a), l); }
void Gpu::line(float x0, float y0, float x1, float y1, uint32_t c, float a, float wide) { dc->DrawLine(D2D1::Point2F(x0, y0), D2D1::Point2F(x1, y1), ink(c, a), wide); }
void Gpu::dot(float x, float y, float s, uint32_t c, float a) { dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), s / 2, s / 2), ink(c, a)); }
void Gpu::clip(Box b) { dc->PushAxisAlignedClip(b.rect(), D2D1_ANTIALIAS_MODE_ALIASED); }
void Gpu::unclip() { dc->PopAxisAlignedClip(); }
IDWriteTextFormat* Gpu::format(float size, int weight, bool fixed) {
    auto& f = formats[{int(size * 4), weight, fixed}]; if (f) return f.Get();
    ok(write->CreateTextFormat(fixed ? L"Consolas" : L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT(weight), DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &f), "Choosing a font");
    ComPtr<IDWriteInlineObject> dots; write->CreateEllipsisTrimmingSign(f.Get(), &dots); DWRITE_TRIMMING t{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0}; f->SetTrimming(&t, dots.Get()); return f.Get();
}
void Gpu::text(const std::wstring& s, Box b, float size, uint32_t c, float a, int weight, int align, bool wrap, bool fixed) {
    if (s.empty() || b.w <= 0 || b.h <= 0) return; auto f = format(size, weight, fixed); f->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    f->SetTextAlignment(align == 1 ? DWRITE_TEXT_ALIGNMENT_CENTER : align == 2 ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING); f->SetParagraphAlignment(wrap ? DWRITE_PARAGRAPH_ALIGNMENT_NEAR : DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    dc->DrawText(s.data(), UINT32(s.size()), f, b.rect(), ink(c, a), wrap ? D2D1_DRAW_TEXT_OPTIONS_CLIP : D2D1_DRAW_TEXT_OPTIONS_NONE);
}
float Gpu::width(const std::wstring& s, float size, int weight) { auto f = format(size, weight, false); f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP); f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING); ComPtr<IDWriteTextLayout> l; ok(write->CreateTextLayout(s.data(), UINT32(s.size()), f, 10000, 200, &l), "Measuring text"); DWRITE_TEXT_METRICS m; l->GetMetrics(&m); return m.widthIncludingTrailingWhitespace; }
void Gpu::icon(wchar_t c, Box b, float size, uint32_t rgb, float a) { auto& f = signs[int(size * 10)]; if (!f) { ok(write->CreateTextFormat(L"Segoe MDL2 Assets", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"", &f), "Making a font"); f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING); f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR); f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP); } dc->DrawText(&c, 1, f.Get(), b.rect(), ink(rgb, a)); }
void Gpu::logo(Box b, bool dark) {
    float k = b.w / 840; auto at = [&](float x, float y) { return D2D1::Point2F(b.x + (x - 92) * k, b.y + (y - 92) * k); };
    auto sq = [&](float x, float y, uint32_t c) { auto p = at(x, y); fill({p.x, p.y, 408 * k, 408 * k}, c); }; sq(92, 92, 0xF65022); sq(524, 92, 0x80BA01); sq(92, 524, 0x02A4EF); sq(524, 524, 0xFFB902);
    auto shape = [&](std::initializer_list<D2D1_POINT_2F> p) { ComPtr<ID2D1PathGeometry1> g; ComPtr<ID2D1GeometrySink> s; if (FAILED(d2d->CreatePathGeometry(&g)) || FAILED(g->Open(&s))) return; s->BeginFigure(*p.begin(), D2D1_FIGURE_BEGIN_FILLED); for (auto q : p) s->AddLine(q); s->EndFigure(D2D1_FIGURE_END_CLOSED); s->Close(); dc->FillGeometry(g.Get(), ink(dark ? 0 : 0xFFFFFF, 1)); };
    shape({at(192, 304), at(317, 304), at(317, 720), at(192, 720)}); shape({at(380, 304), at(512, 304), at(606, 577), at(699, 304), at(832, 304), at(681, 720), at(530, 720)});
}
void Gpu::image(const Picture& p, Box b) { if (p.width < 1 || p.height < 1) return; auto& i = images[&p]; std::swap(bitmap, i); auto was = shown; shown = bitmap ? &p : nullptr; try { picture(p, b, false); } catch (...) { std::swap(bitmap, i); shown = was; throw; } std::swap(bitmap, i); shown = was; }
void Gpu::picture(const Picture& p, Box b, bool board) {
    if (p.width < 1 || p.height < 1) return;
    if (shown != &p) {
        iv::Data q(p.rgba.size()); for (size_t i = 0; i + 3 < q.size(); i += 4) { unsigned a = p.rgba[i + 3]; q[i] = uint8_t(p.rgba[i + 2] * a / 255); q[i + 1] = uint8_t(p.rgba[i + 1] * a / 255); q[i + 2] = uint8_t(p.rgba[i] * a / 255); q[i + 3] = uint8_t(a); }
        bitmap.Reset(); auto d = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)); ok(dc->CreateBitmap(D2D1::SizeU(UINT(p.width), UINT(p.height)), q.data(), UINT(p.width) * 4, &d, &bitmap), "Showing a picture"); shown = &p;
    }
    float k = std::min({b.w / p.width, b.h / p.height, 4.0f}); Box o{b.x + (b.w - p.width * k) / 2, b.y + (b.h - p.height * k) / 2, p.width * k, p.height * k};
    if (board) { clip(o); fill(o, 0x3A3A3E); for (float y = 0; y < o.h; y += 12) for (float x = int(y / 12) % 2 ? 12.f : 0.f; x < o.w; x += 24) fill({o.x + x, o.y + y, 12, 12}, 0x4A4A4F); unclip(); }
    dc->DrawBitmap(bitmap.Get(), o.rect(), fade, board && k > 1.5f ? D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR : D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC);
}

void Gpu::upload(const Scene& s) {
    parts.clear(); worn.clear(); auto& made = worn;
    for (auto& [n, p] : s.pictures) {
        if (p.width < 1 || p.height < 1) continue; CD3D11_TEXTURE2D_DESC d(DXGI_FORMAT_R8G8B8A8_UNORM, UINT(p.width), UINT(p.height), 1, 0, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET); d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
        ComPtr<ID3D11Texture2D> t; ok(dev->CreateTexture2D(&d, nullptr, &t), "Making a texture"); ctx->UpdateSubresource(t.Get(), 0, nullptr, p.rgba.data(), UINT(p.width) * 4, 0); ok(dev->CreateShaderResourceView(t.Get(), nullptr, &made[n]), "Making a texture"); ctx->GenerateMips(made[n].Get());
    }
    for (size_t k = 0; k < s.model.meshes.size(); k++) {
        auto& m = s.model.meshes[k]; if (m.vertices.empty() || m.indices.empty()) continue; Part p; p.mesh = k; p.count = UINT(m.indices.size()); p.bucket = m.material.bucket; p.skinned = m.skinned; p.bone = m.bone; CD3D11_BUFFER_DESC a(UINT(m.vertices.size() * sizeof(iv::Vertex)), D3D11_BIND_VERTEX_BUFFER, D3D11_USAGE_IMMUTABLE), b(UINT(m.indices.size() * 2), D3D11_BIND_INDEX_BUFFER, D3D11_USAGE_IMMUTABLE);
        D3D11_SUBRESOURCE_DATA x{m.vertices.data(), 0, 0}, y{m.indices.data(), 0, 0}; ok(dev->CreateBuffer(&a, &x, &p.v), "Loading the model"); ok(dev->CreateBuffer(&b, &y, &p.i), "Loading the model");
        if (auto t = m.material.textures.find(iv::Material::diffuse); t != m.material.textures.end()) if (auto g = made.find(t->second); g != made.end()) p.tex = g->second; parts.push_back(std::move(p));
    }
    auto order = [](int b) { return b == 1 ? 3 : b == 2 ? 2 : b == 3 ? 1 : 0; }; std::stable_sort(parts.begin(), parts.end(), [&](const Part& a, const Part& b) { return order(a.bucket) < order(b.bucket); }); loaded = &s;
}
void Gpu::repaint(const Scene& s, const std::string& name, iv::Easel::Area a) {
    auto t = worn.find(name); auto p = s.pictures.find(name); if (loaded != &s || t == worn.end() || p == s.pictures.end() || !a.any()) return; ComPtr<ID3D11Resource> r; t->second->GetResource(&r); D3D11_BOX b{UINT(a.x0), UINT(a.y0), 0, UINT(a.x1 + 1), UINT(a.y1 + 1), 1}; UINT row = UINT(p->second.width) * 4; ctx->UpdateSubresource(r.Get(), 0, &b, p->second.rgba.data() + size_t(a.y0) * row + size_t(a.x0) * 4, row, 0); ctx->GenerateMips(t->second.Get());
}
void Gpu::room(UINT w, UINT h) {
    if (w == rw && h == rh) return; many.Reset(); one.Reset(); depth.Reset(); rtv.Reset(); dsv.Reset(); oneBitmap.Reset(); rw = w; rh = h; UINT n = 4, q = 0; dev->CheckMultisampleQualityLevels(DXGI_FORMAT_B8G8R8A8_UNORM, 4, &q); if (!q) n = 1;
    CD3D11_TEXTURE2D_DESC a(DXGI_FORMAT_B8G8R8A8_UNORM, w, h, 1, 1, D3D11_BIND_RENDER_TARGET, D3D11_USAGE_DEFAULT, 0, n), d(DXGI_FORMAT_D32_FLOAT, w, h, 1, 1, D3D11_BIND_DEPTH_STENCIL, D3D11_USAGE_DEFAULT, 0, n), o(DXGI_FORMAT_B8G8R8A8_UNORM, w, h, 1, 1, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET);
    ok(dev->CreateTexture2D(&a, nullptr, &many), "Making room for the model"); ok(dev->CreateTexture2D(&d, nullptr, &depth), "Making room for the model"); ok(dev->CreateTexture2D(&o, nullptr, &one), "Making room for the model"); oneTo.Reset(); ok(dev->CreateRenderTargetView(one.Get(), nullptr, &oneTo), "Making room for the model"); ok(dev->CreateRenderTargetView(many.Get(), nullptr, &rtv), "Making room for the model"); ok(dev->CreateDepthStencilView(depth.Get(), nullptr, &dsv), "Making room for the model");
    ComPtr<IDXGISurface> s; ok(one.As(&s), "Showing the model"); auto p = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE)); ok(dc->CreateBitmapFromDxgiSurface(s.Get(), &p, &oneBitmap), "Showing the model");
}
void Gpu::scene(const Scene& s, Box b, const Camera& c) {
    if (b.w < 8 || b.h < 8) return; room(UINT(b.w * scale), UINT(b.h * scale)); if (loaded != &s) upload(s);
    float aspect = b.w / b.h; iv::Sight v(s.model.low, s.model.high, c, aspect); XMVECTOR mid = XMVectorSet(v.mid.x, v.mid.y, v.mid.z, 1), eye = XMVectorSet(v.eye.x, v.eye.y, v.eye.z, 1); float r = v.radius, reach = v.reach, fov = 2 * std::atan(v.half);
    struct { XMFLOAT4X4 all; XMFLOAT4 eye, kind; } k{}; XMStoreFloat4x4(&k.all, XMMatrixMultiply(XMMatrixLookAtRH(eye, mid, XMVectorSet(0, 0, 1, 0)), XMMatrixPerspectiveFovRH(fov, aspect, std::max(r * 0.005f, reach - r * 1.5f), reach + r * 1.5f))); XMStoreFloat4(&k.eye, eye);
    float back4[4] = {0.115f, 0.115f, 0.13f, 1}; ctx->ClearRenderTargetView(rtv.Get(), back4); ctx->ClearDepthStencilView(dsv.Get(), D3D11_CLEAR_DEPTH, 1, 0); ctx->OMSetRenderTargets(1, rtv.GetAddressOf(), dsv.Get()); D3D11_VIEWPORT vp{0, 0, float(rw), float(rh), 0, 1}; ctx->RSSetViewports(1, &vp); ctx->RSSetState(both.Get());
    ctx->IASetInputLayout(layout.Get()); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->VSSetShader(vs.Get(), nullptr, 0); ctx->PSSetShader(ps.Get(), nullptr, 0); ctx->VSSetConstantBuffers(0, 1, knobs.GetAddressOf()); ctx->VSSetConstantBuffers(1, 1, joints.GetAddressOf()); ctx->PSSetConstantBuffers(0, 1, knobs.GetAddressOf());
    if (!s.pose.empty()) { std::vector<iv::Matrix> l(256); for (size_t i = 0; i < std::min(l.size(), s.pose.size()); i++) { l[i] = s.pose[i]; l[i].m[0][3] += s.shift.x; l[i].m[1][3] += s.shift.y; l[i].m[2][3] += s.shift.z; } static_assert(sizeof(iv::Matrix) == 48); ctx->UpdateSubresource(joints.Get(), 0, nullptr, l.data(), 0, 0); } ctx->PSSetSamplers(0, 1, sampler.GetAddressOf());
    for (auto& p : parts) { if (p.mesh < s.first || p.mesh - s.first >= s.count) continue; bool glass = p.bucket == 1 || p.bucket == 2; k.kind.x = float(p.bucket); k.kind.y = s.pose.empty() ? 0.f : p.skinned ? 1.f : 2.f; k.kind.z = float(std::clamp(p.bone, 0, 255)); ctx->UpdateSubresource(knobs.Get(), 0, nullptr, &k, 0, 0); ctx->OMSetBlendState(glass ? mix.Get() : nullptr, nullptr, 0xFFFFFFFF); ctx->OMSetDepthStencilState(glass ? look.Get() : nullptr, 0);
        UINT stride = sizeof(iv::Vertex), zero = 0; ctx->IASetVertexBuffers(0, 1, p.v.GetAddressOf(), &stride, &zero); ctx->IASetIndexBuffer(p.i.Get(), DXGI_FORMAT_R16_UINT, 0); ctx->PSSetShaderResources(0, 1, p.tex ? p.tex.GetAddressOf() : white.GetAddressOf()); ctx->DrawIndexed(p.count, 0, 0); }
    ctx->OMSetRenderTargets(0, nullptr, nullptr); D3D11_TEXTURE2D_DESC md; many->GetDesc(&md); if (md.SampleDesc.Count > 1) ctx->ResolveSubresource(one.Get(), 0, many.Get(), 0, DXGI_FORMAT_B8G8R8A8_UNORM); else ctx->CopyResource(one.Get(), many.Get());
    dc->DrawBitmap(oneBitmap.Get(), b.rect(), fade, D2D1_INTERPOLATION_MODE_LINEAR);
}
void writePng(const std::filesystem::path& p, int w, int h, const uint8_t* rgba) {
    ComPtr<IWICImagingFactory> f; ok(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f)), "Writing a picture"); ComPtr<IWICStream> s; ok(f->CreateStream(&s), "Writing a picture"); ok(s->InitializeFromFilename(p.c_str(), GENERIC_WRITE), "Writing a picture");
    ComPtr<IWICBitmapEncoder> e; ok(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &e), "Writing a picture"); ok(e->Initialize(s.Get(), WICBitmapEncoderNoCache), "Writing a picture"); ComPtr<IWICBitmapFrameEncode> o; ok(e->CreateNewFrame(&o, nullptr), "Writing a picture"); ok(o->Initialize(nullptr), "Writing a picture"); ok(o->SetSize(UINT(w), UINT(h)), "Writing a picture");
    WICPixelFormatGUID g = GUID_WICPixelFormat32bppBGRA; ok(o->SetPixelFormat(&g), "Writing a picture"); std::vector<uint8_t> b(rgba, rgba + size_t(w) * h * 4); for (size_t i = 0; i < b.size(); i += 4) std::swap(b[i], b[i + 2]);
    ok(o->WritePixels(UINT(h), UINT(w) * 4, UINT(b.size()), b.data()), "Writing a picture"); ok(o->Commit(), "Writing a picture"); ok(e->Commit(), "Writing a picture");
}
