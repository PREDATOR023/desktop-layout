#include "ui/overlay_window.hpp"

#include <dwmapi.h>
#include <imgui.h>

#include <cstdint>
#include <cstdio>
#include <random>

#ifdef _MSC_VER
#pragma comment(lib, "dwmapi.lib")
#endif

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
    HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace ritmada {

OverlayWindow::~OverlayWindow() {
    destroy();
}

LRESULT CALLBACK OverlayWindow::wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (ImGui::GetCurrentContext() != nullptr) {
        if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wparam, lparam)) {
            return 1;
        }
    }

    switch (msg) {
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    case WM_NCHITTEST: {
        auto* self = reinterpret_cast<OverlayWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (self && self->click_through_) {
            return HTTRANSPARENT;
        }
        break;
    }
    default:
        break;
    }

    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

bool OverlayWindow::create() {
    if (hwnd_ != nullptr) {
        return true;
    }

    // Enable Per-Monitor DPI v2 dynamically so MinGW headers with older _WIN32_WINNT compile cleanly.
    using SetDpiCtxFn = BOOL(WINAPI*)(HANDLE);
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll")) {
        auto fn = reinterpret_cast<SetDpiCtxFn>(
            reinterpret_cast<void*>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")));
        if (fn) {
            fn(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4)));
        }
    }

    hinstance_ = GetModuleHandleW(nullptr);

    if (class_name_.empty()) {
        std::random_device rd;
        const std::uint64_t seed = (static_cast<std::uint64_t>(rd()) << 32U) ^
                                   static_cast<std::uint64_t>(rd()) ^
                                   static_cast<std::uint64_t>(GetTickCount64());
        std::mt19937_64 rng(seed);
        const std::uint32_t hex_val = static_cast<std::uint32_t>(rng() & 0xFFFFFFFFULL);
        wchar_t buf[32]{};
        std::swprintf(buf, sizeof(buf) / sizeof(buf[0]), L"WinHost_%08X", hex_val);
        class_name_ = buf;
    }

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(WNDCLASSEXW);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = &OverlayWindow::wnd_proc;
    wc.hInstance     = hinstance_;
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = class_name_.c_str();

    class_atom_ = RegisterClassExW(&wc);
    if (class_atom_ == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    DWORD ex_style = WS_EX_LAYERED | WS_EX_TOOLWINDOW |
                     WS_EX_NOACTIVATE | WS_EX_TRANSPARENT;
    if (!relative_z_order_) {
        ex_style |= WS_EX_TOPMOST;
    }
    const DWORD style    = WS_POPUP;

    hwnd_ = CreateWindowExW(
        ex_style,
        class_name_.c_str(),
        L"",
        style,
        pos_x_, pos_y_, width_, height_,
        nullptr,
        nullptr,
        hinstance_,
        nullptr
    );

    if (hwnd_ == nullptr) {
        return false;
    }

    SetWindowLongPtrW(hwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));

    // Full alpha transparency via DWM + layered colorkey fallback
    SetLayeredWindowAttributes(hwnd_, RGB(0, 0, 0), 255, LWA_ALPHA);

    const MARGINS margins{-1, -1, -1, -1};
    DwmExtendFrameIntoClientArea(hwnd_, &margins);

    click_through_ = true;
    target_visible_ = false;
    ShowWindow(hwnd_, SW_HIDE);
    return true;
}

void OverlayWindow::destroy() {
    if (hwnd_ != nullptr) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    stream_proof_ = false;
    if (class_atom_ != 0 && hinstance_ != nullptr) {
        UnregisterClassW(class_name_.c_str(), hinstance_);
        class_atom_ = 0;
    }
    class_name_.clear();
}

bool OverlayWindow::poll_events(bool& out_quit) {
    out_quit = false;
    MSG msg{};
    bool had_msg = false;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        had_msg = true;
        if (msg.message == WM_QUIT) {
            out_quit = true;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return had_msg;
}

void OverlayWindow::sync_to_target(HWND target_hwnd) {
    if (hwnd_ == nullptr) {
        return;
    }

    if (target_hwnd == nullptr || !IsWindow(target_hwnd) ||
        IsIconic(target_hwnd) || !IsWindowVisible(target_hwnd)) {
        if (target_visible_) {
            target_visible_ = false;
            ShowWindow(hwnd_, SW_HIDE);
        }
        return;
    }

    if (relative_z_order_) {
        HWND fg = GetForegroundWindow();
        const bool active = (fg == target_hwnd || fg == hwnd_ || !click_through_);
        if (!active) {
            ShowWindow(hwnd_, SW_HIDE);
            target_visible_ = false;
            return;
        }
    }

    RECT client_rc{};
    if (!GetClientRect(target_hwnd, &client_rc)) {
        if (target_visible_) {
            target_visible_ = false;
            ShowWindow(hwnd_, SW_HIDE);
        }
        return;
    }

    const int w = client_rc.right - client_rc.left;
    const int h = client_rc.bottom - client_rc.top;
    if (w <= 0 || h <= 0) {
        if (target_visible_) {
            target_visible_ = false;
            ShowWindow(hwnd_, SW_HIDE);
        }
        return;
    }

    POINT top_left{client_rc.left, client_rc.top};
    if (!ClientToScreen(target_hwnd, &top_left)) {
        return;
    }

    const bool changed = (!target_visible_) ||
                         (top_left.x != pos_x_) ||
                         (top_left.y != pos_y_) ||
                         (w != width_) ||
                         (h != height_);

    pos_x_ = top_left.x;
    pos_y_ = top_left.y;
    width_ = w;
    height_ = h;
    target_visible_ = true;

    if (relative_z_order_) {
        HWND insert_after = GetWindow(target_hwnd, GW_HWNDPREV);
        const bool z_ok = (insert_after == hwnd_);
        if (changed || !z_ok) {
            UINT flags = SWP_NOACTIVATE | SWP_SHOWWINDOW;
            HWND z_target = nullptr;
            if (z_ok) {
                flags |= SWP_NOZORDER;
            } else {
                z_target = (insert_after != nullptr) ? insert_after : HWND_TOP;
            }
            SetWindowPos(
                hwnd_,
                z_target,
                pos_x_,
                pos_y_,
                width_,
                height_,
                flags
            );
        }
    } else if (changed) {
        SetWindowPos(
            hwnd_,
            HWND_TOPMOST,
            pos_x_,
            pos_y_,
            width_,
            height_,
            SWP_NOACTIVATE | SWP_SHOWWINDOW
        );
    }
}

void OverlayWindow::set_click_through(bool click_through) {
    if (hwnd_ == nullptr || click_through_ == click_through) {
        return;
    }
    click_through_ = click_through;

    LONG_PTR ex_style = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
    if (click_through) {
        ex_style |= (WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
    } else {
        ex_style &= ~(WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
    }
    SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, ex_style);
    SetWindowPos(
        hwnd_,
        nullptr,
        0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED
    );
}

bool OverlayWindow::set_stream_proof(bool enable) {
    if (hwnd_ == nullptr) {
        return false;
    }
    if (stream_proof_ == enable) {
        return true;
    }

    using SetDisplayAffinityFn = BOOL(WINAPI*)(HWND, DWORD);
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32 == nullptr) {
        return false;
    }
    auto fn = reinterpret_cast<SetDisplayAffinityFn>(
        reinterpret_cast<void*>(GetProcAddress(user32, "SetWindowDisplayAffinity")));
    if (fn == nullptr) {
        return false;
    }

    constexpr DWORD kWdaNone = 0x00000000u;
    constexpr DWORD kWdaExcludeFromCapture = 0x00000011u;
    const DWORD affinity = enable ? kWdaExcludeFromCapture : kWdaNone;
    if (!fn(hwnd_, affinity)) {
        return false;
    }
    stream_proof_ = enable;
    return true;
}

void OverlayWindow::set_relative_z_order(bool enable) {
    if (relative_z_order_ == enable) {
        return;
    }
    relative_z_order_ = enable;
    if (hwnd_ == nullptr) {
        return;
    }

    LONG_PTR ex_style = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
    if (enable) {
        ex_style &= ~static_cast<LONG_PTR>(WS_EX_TOPMOST);
    } else {
        ex_style |= static_cast<LONG_PTR>(WS_EX_TOPMOST);
    }
    SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, ex_style);
    SetWindowPos(
        hwnd_,
        enable ? HWND_NOTOPMOST : HWND_TOPMOST,
        0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED
    );
}

} // namespace ritmada
