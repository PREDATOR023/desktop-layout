#include "ui/dx11_renderer.hpp"

#include <imgui_impl_win32.h>

#include <algorithm>
#include <array>
#include <string_view>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace {

constexpr wchar_t kWindowClass[] = L"Cs2UiPreview";
constexpr wchar_t kWindowTitle[] = L"CS2 Arayüz Önizleme";
constexpr ImVec4 kAccent{0.46f, 0.81f, 0.95f, 1.0f};

struct FrameHistory {
    static constexpr int capacity = 120;

    void record(float elapsed_ms) {
        samples[next] = elapsed_ms;
        next = (next + 1) % capacity;
        count = std::min(count + 1, capacity);
    }

    std::array<float, capacity> samples{};
    int next = 0;
    int count = 0;
    bool paused = false;
};

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (ImGui_ImplWin32_WndProcHandler(window, message, wparam, lparam)) {
        return 1;
    }

    switch (message) {
    case WM_GETMINMAXINFO: {
        auto* sizes = reinterpret_cast<MINMAXINFO*>(lparam);
        sizes->ptMinTrackSize = {510, 380};
        return 0;
    }
    case WM_CLOSE:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(window, message, wparam, lparam);
    }
}

void draw_preview(FrameHistory& history, int width, int height, float fps) {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    constexpr auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                           ImGuiWindowFlags_NoSavedSettings;

    if (ImGui::Begin("Önizleme", nullptr, flags)) {
        ImGui::TextColored(kAccent, "DirectX 11");
        ImGui::TextUnformatted("Arayüz performansı");
        ImGui::Separator();
        ImGui::Text("%.1f FPS", fps);
        ImGui::SameLine(170.0f);
        ImGui::Text("%d × %d piksel", width, height);
        ImGui::Spacing();

        if (ImGui::Button(history.paused ? "Grafiği sürdür" : "Grafiği duraklat")) {
            history.paused = !history.paused;
        }
        ImGui::SameLine();
        if (ImGui::Button("Temizle")) {
            history.count = 0;
            history.next = 0;
        }

        if (!history.paused) {
            history.record(ImGui::GetIO().DeltaTime * 1000.0f);
        }

        ImGui::Spacing();
        ImGui::TextUnformatted("Kare süresi (ms)");
        const ImVec2 available = ImGui::GetContentRegionAvail();
        const ImVec2 graph_size{available.x, std::max(70.0f, available.y - 32.0f)};
        if (history.count > 1) {
            const int offset = history.count == FrameHistory::capacity ? history.next : 0;
            const float peak = *std::max_element(history.samples.begin(), history.samples.begin() + history.count);
            ImGui::PlotLines("##frame_times", history.samples.data(), history.count, offset, nullptr,
                             0.0f, std::max(33.3f, peak), graph_size);
        } else {
            ImGui::TextDisabled("Grafik için kare örnekleri bekleniyor.");
        }
    }
    ImGui::End();
}

int run_preview(HWND window, bool smoke_test, int show_command) {
    RECT client{};
    GetClientRect(window, &client);
    int width = client.right;
    int height = client.bottom;

    ritmada::Dx11Renderer renderer;
    if (!renderer.init(window, width, height)) {
        if (ImGui::GetCurrentContext()) {
            ImGui::DestroyContext();
        }
        return 1;
    }

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2{24.0f, 22.0f};
    style.FramePadding = ImVec2{10.0f, 6.0f};
    style.ItemSpacing = ImVec2{12.0f, 12.0f};
    style.FrameRounding = 5.0f;
    style.Colors[ImGuiCol_PlotLines] = kAccent;
    style.Colors[ImGuiCol_WindowBg] = ImVec4{0.07f, 0.09f, 0.12f, 1.0f};

    if (!smoke_test) {
        ShowWindow(window, show_command);
    }

    FrameHistory history;
    int frames = 0;
    bool resized = false;

    for (;;) {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                return static_cast<int>(message.wParam);
            }
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }

        GetClientRect(window, &client);
        if (IsIconic(window) || client.right == 0 || client.bottom == 0) {
            WaitMessage();
            continue;
        }
        if (client.right != width || client.bottom != height) {
            // Drop the device context's reference to the old back buffer before resizing.
            renderer.context()->OMSetRenderTargets(0, nullptr, nullptr);
            if (!renderer.resize(client.right, client.bottom)) {
                return 2;
            }
            width = client.right;
            height = client.bottom;
            resized = true;
        }

        if (!renderer.begin_frame()) {
            return 3;
        }
        draw_preview(history, width, height, renderer.fps());
        renderer.end_frame();

        if (smoke_test) {
            if (ImGui::GetDrawData()->TotalVtxCount <= 0) {
                return 4;
            }
            ++frames;
            if (frames == 1 && !SetWindowPos(window, nullptr, 0, 0, 640, 440, SWP_NOMOVE | SWP_NOZORDER)) {
                return 5;
            }
            if (frames == 3) {
                return resized ? 0 : 6;
            }
        }
    }
}

} // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR arguments, int show_command) {
    const bool smoke_test = std::string_view(arguments) == "--smoke-test";
    WNDCLASSW window_class{};
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_class.lpszClassName = kWindowClass;

    if (!RegisterClassW(&window_class)) {
        if (!smoke_test) {
            MessageBoxW(nullptr, L"Pencere sınıfı kaydedilemedi.", kWindowTitle, MB_OK | MB_ICONERROR);
        }
        return 1;
    }

    const HWND window = CreateWindowExW(0, kWindowClass, kWindowTitle, WS_OVERLAPPEDWINDOW,
                                        CW_USEDEFAULT, CW_USEDEFAULT, 760, 510,
                                        nullptr, nullptr, instance, nullptr);
    const int result = window ? run_preview(window, smoke_test, show_command) : 1;
    if (window) {
        DestroyWindow(window);
    }
    UnregisterClassW(kWindowClass, instance);

    if (result != 0 && !smoke_test) {
        const wchar_t* error = L"Pencere veya DirectX 11 başlatılamadı.";
        if (result == 2) {
            error = L"DirectX 11 görüntü alanı yeniden boyutlandırılamadı.";
        } else if (result == 3) {
            error = L"Önizleme karesi oluşturulamadı.";
        }
        MessageBoxW(nullptr, error, kWindowTitle, MB_OK | MB_ICONERROR);
    }
    return result;
}
