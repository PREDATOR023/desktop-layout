#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <string>

namespace ritmada {

class OverlayWindow {
public:
    OverlayWindow() = default;
    ~OverlayWindow();

    OverlayWindow(const OverlayWindow&) = delete;
    OverlayWindow& operator=(const OverlayWindow&) = delete;

    bool create();
    void destroy();

    bool poll_events(bool& out_quit);
    void sync_to_target(HWND target_hwnd);
    void set_click_through(bool click_through);
    bool set_stream_proof(bool enable);
    void set_relative_z_order(bool enable);

    HWND hwnd() const { return hwnd_; }
    int width() const { return width_; }
    int height() const { return height_; }
    bool is_target_visible() const { return target_visible_; }
    bool is_stream_proof() const { return stream_proof_; }
    bool is_relative_z_order() const { return relative_z_order_; }

private:
    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

    HWND hwnd_ = nullptr;
    HINSTANCE hinstance_ = nullptr;
    ATOM class_atom_ = 0;

    int pos_x_ = 0;
    int pos_y_ = 0;
    int width_ = 1280;
    int height_ = 720;
    bool target_visible_ = false;
    bool click_through_ = true;
    bool stream_proof_ = false;
    bool relative_z_order_ = true;
    std::wstring class_name_;
};

} // namespace ritmada
