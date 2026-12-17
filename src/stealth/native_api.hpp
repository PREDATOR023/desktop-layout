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

namespace ritmada::stealth {

class NativeApi {
public:
    static bool init();
    static bool is_ready();

    static bool read_virtual_memory(
        HANDLE process,
        std::uintptr_t address,
        void* out_buf,
        std::size_t size,
        std::size_t* out_read = nullptr
    );

    static bool write_virtual_memory(
        HANDLE process,
        std::uintptr_t address,
        const void* in_buf,
        std::size_t size,
        std::size_t* out_written = nullptr
    );
};

} // namespace ritmada::stealth
