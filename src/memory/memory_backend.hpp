#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace ritmada {

struct ModuleInfo {
    std::uintptr_t base = 0;
    std::uint32_t size = 0;
    std::wstring name;
    std::filesystem::path path;
};

struct PeHeaderInfo {
    bool valid = false;
    std::uint32_t time_date_stamp = 0;
    std::uint32_t size_of_image = 0;
    std::uint16_t machine = 0;
};

class IMemoryBackend {
public:
    virtual ~IMemoryBackend() = default;

    virtual bool attach(std::wstring_view process_name, bool request_write = false) = 0;
    virtual void detach() = 0;
    virtual bool is_attached() const = 0;
    virtual bool is_write_enabled() const = 0;
    virtual std::uint32_t pid() const = 0;
    virtual HWND find_main_window() const = 0;
    virtual std::optional<ModuleInfo> get_module(std::wstring_view module_name) const = 0;
    virtual bool read_bytes(std::uintptr_t address, void* out_buf, std::size_t size) const = 0;
    virtual bool write_bytes(std::uintptr_t address, const void* in_buf, std::size_t size) const = 0;
};

} // namespace ritmada
