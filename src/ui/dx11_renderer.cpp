#include "ui/dx11_renderer.hpp"

#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#ifdef _MSC_VER
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#endif

namespace ritmada {

namespace {
bool file_exists(const char* path) {
    const DWORD attrs = GetFileAttributesA(path);
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
}
} // namespace

Dx11Renderer::~Dx11Renderer() {
    shutdown();
}

bool Dx11Renderer::init(HWND hwnd, int w, int h) {
    if (initialized_) {
        return true;
    }
    if (hwnd == nullptr || w <= 0 || h <= 0) {
        return false;
    }

    width_ = w;
    height_ = h;

    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount                        = 2;
    sd.BufferDesc.Width                   = static_cast<UINT>(w);
    sd.BufferDesc.Height                  = static_cast<UINT>(h);
    sd.BufferDesc.Format                  = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator   = 0;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags                              = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage                        = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow                       = hwnd;
    sd.SampleDesc.Count                   = 1;
    sd.SampleDesc.Quality                 = 0;
    sd.Windowed                           = TRUE;
    sd.SwapEffect                         = DXGI_SWAP_EFFECT_DISCARD;

    UINT create_flags = 0;
    const D3D_FEATURE_LEVEL feature_levels[] = {
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0
    };
    D3D_FEATURE_LEVEL achieved_level = D3D_FEATURE_LEVEL_11_0;

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        create_flags,
        feature_levels,
        static_cast<UINT>(sizeof(feature_levels) / sizeof(feature_levels[0])),
        D3D11_SDK_VERSION,
        &sd,
        &swap_chain_,
        &device_,
        &achieved_level,
        &context_
    );

    if (FAILED(hr)) {
        hr = D3D11CreateDeviceAndSwapChain(
            nullptr,
            D3D_DRIVER_TYPE_WARP,
            nullptr,
            create_flags,
            feature_levels,
            static_cast<UINT>(sizeof(feature_levels) / sizeof(feature_levels[0])),
            D3D11_SDK_VERSION,
            &sd,
            &swap_chain_,
            &device_,
            &achieved_level,
            &context_
        );
    }

    if (FAILED(hr) || !device_ || !context_ || !swap_chain_) {
        shutdown();
        return false;
    }

    if (!create_render_target()) {
        shutdown();
        return false;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    load_fonts();

    if (!ImGui_ImplWin32_Init(hwnd)) {
        shutdown();
        return false;
    }
    if (!ImGui_ImplDX11_Init(device_, context_)) {
        ImGui_ImplWin32_Shutdown();
        shutdown();
        return false;
    }

    initialized_ = true;
    return true;
}

void Dx11Renderer::load_fonts() {
    ImGuiIO& io = ImGui::GetIO();

    ImFontGlyphRangesBuilder builder;
    static constexpr ImWchar kTurkishAndLatinExtARanges[] = {
        0x0020, 0x00FF, // Basic Latin + Latin-1 Supplement
        0x0100, 0x017F, // Latin Extended-A (Turkish Ş, ş, Ğ, ğ, İ, ı, etc.)
        0
    };
    builder.AddRanges(kTurkishAndLatinExtARanges);
    builder.BuildRanges(&glyph_ranges_);

    const char* segoe_path = "C:\\Windows\\Fonts\\segoeui.ttf";
    if (file_exists(segoe_path)) {
        ui_font_ = io.Fonts->AddFontFromFileTTF(segoe_path, 15.0f, nullptr, glyph_ranges_.Data);
    }
    if (ui_font_ == nullptr) {
        ui_font_ = io.Fonts->AddFontDefault();
    }
    io.FontDefault = ui_font_;

    const char* consola_path = "C:\\Windows\\Fonts\\consola.ttf";
    if (file_exists(consola_path)) {
        mono_font_ = io.Fonts->AddFontFromFileTTF(consola_path, 13.5f, nullptr, glyph_ranges_.Data);
    }
    if (mono_font_ == nullptr) {
        mono_font_ = ui_font_;
    }
}

void Dx11Renderer::shutdown() {
    if (initialized_) {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        initialized_ = false;
    }

    release_render_target();

    if (swap_chain_) {
        swap_chain_->Release();
        swap_chain_ = nullptr;
    }
    if (context_) {
        context_->Release();
        context_ = nullptr;
    }
    if (device_) {
        device_->Release();
        device_ = nullptr;
    }

    ui_font_ = nullptr;
    mono_font_ = nullptr;
    glyph_ranges_.clear();
}

bool Dx11Renderer::create_render_target() {
    ID3D11Texture2D* back_buffer = nullptr;
    const HRESULT hr = swap_chain_->GetBuffer(0, IID_PPV_ARGS(&back_buffer));
    if (FAILED(hr) || back_buffer == nullptr) {
        return false;
    }

    const HRESULT rtv_hr = device_->CreateRenderTargetView(back_buffer, nullptr, &rtv_);
    back_buffer->Release();
    return SUCCEEDED(rtv_hr) && rtv_ != nullptr;
}

void Dx11Renderer::release_render_target() {
    if (rtv_) {
        rtv_->Release();
        rtv_ = nullptr;
    }
}

bool Dx11Renderer::resize(int w, int h) {
    if (!initialized_ || !swap_chain_ || !device_ || w <= 0 || h <= 0) {
        return false;
    }
    if (w == width_ && h == height_) {
        return true;
    }

    width_ = w;
    height_ = h;

    release_render_target();
    const HRESULT hr = swap_chain_->ResizeBuffers(
        0,
        static_cast<UINT>(w),
        static_cast<UINT>(h),
        DXGI_FORMAT_UNKNOWN,
        0
    );
    if (FAILED(hr)) {
        return false;
    }
    return create_render_target();
}

bool Dx11Renderer::begin_frame() {
    if (!initialized_ || !device_ || !context_ || !rtv_) {
        return false;
    }

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    fps_ = ImGui::GetIO().Framerate;
    frame_active_ = true;
    return true;
}

void Dx11Renderer::end_frame() {
    if (!frame_active_) {
        return;
    }
    frame_active_ = false;

    ImGui::Render();

    static constexpr float kClearColor[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    context_->OMSetRenderTargets(1, &rtv_, nullptr);
    context_->ClearRenderTargetView(rtv_, kClearColor);

    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    swap_chain_->Present(1, 0);
}

} // namespace ritmada
