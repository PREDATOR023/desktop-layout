#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <imgui.h>

namespace ritmada {

class Dx11Renderer {
public:
    Dx11Renderer() = default;
    ~Dx11Renderer();

    Dx11Renderer(const Dx11Renderer&) = delete;
    Dx11Renderer& operator=(const Dx11Renderer&) = delete;

    bool init(HWND hwnd, int w, int h);
    void shutdown();
    bool resize(int w, int h);

    bool begin_frame();
    void end_frame();

    ID3D11Device* device() const { return device_; }
    ID3D11DeviceContext* context() const { return context_; }
    float fps() const { return fps_; }
    ImFont* mono_font() const { return mono_font_; }

private:
    bool create_render_target();
    void release_render_target();
    void load_fonts();

    ID3D11Device* device_ = nullptr;
    ID3D11DeviceContext* context_ = nullptr;
    IDXGISwapChain* swap_chain_ = nullptr;
    ID3D11RenderTargetView* rtv_ = nullptr;

    ImFont* ui_font_ = nullptr;
    ImFont* mono_font_ = nullptr;
    ImVector<ImWchar> glyph_ranges_{};

    int width_ = 0;
    int height_ = 0;
    float fps_ = 0.0f;
    bool initialized_ = false;
    bool frame_active_ = false;
};

} // namespace ritmada
