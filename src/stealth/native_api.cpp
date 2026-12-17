#include "stealth/native_api.hpp"

#include "stealth/obf_string.hpp"

#include <atomic>
#include <mutex>

namespace ritmada::stealth {

namespace {

using NtReadVirtualMemoryFn = LONG(NTAPI*)(HANDLE, PVOID, PVOID, SIZE_T, PSIZE_T);
using NtWriteVirtualMemoryFn = LONG(NTAPI*)(HANDLE, PVOID, const void*, SIZE_T, PSIZE_T);

std::once_flag g_init_once;
std::atomic<bool> g_ready{false};
NtReadVirtualMemoryFn g_nt_read = nullptr;
NtWriteVirtualMemoryFn g_nt_write = nullptr;

} // namespace

bool NativeApi::init() {
    std::call_once(g_init_once, []() {
        const auto ntdll_name = OBF_WS(L"ntdll.dll");
        HMODULE ntdll = GetModuleHandleW(ntdll_name.c_str());
        if (!ntdll) {
            ntdll = LoadLibraryW(ntdll_name.c_str());
        }
        if (!ntdll) {
            return;
        }

        const auto read_name = OBF_S("NtReadVirtualMemory");
        g_nt_read = reinterpret_cast<NtReadVirtualMemoryFn>(
            reinterpret_cast<void*>(GetProcAddress(ntdll, read_name.c_str())));

#ifdef RITMADA_READ_ONLY_ONLY
        g_nt_write = nullptr;
        g_ready.store(g_nt_read != nullptr, std::memory_order_release);
#else
        const auto write_name = OBF_S("NtWriteVirtualMemory");
        g_nt_write = reinterpret_cast<NtWriteVirtualMemoryFn>(
            reinterpret_cast<void*>(GetProcAddress(ntdll, write_name.c_str())));

        g_ready.store(g_nt_read != nullptr && g_nt_write != nullptr, std::memory_order_release);
#endif
    });
    return g_ready.load(std::memory_order_acquire);
}

bool NativeApi::is_ready() {
    return g_ready.load(std::memory_order_acquire);
}

bool NativeApi::read_virtual_memory(
    HANDLE process,
    std::uintptr_t address,
    void* out_buf,
    std::size_t size,
    std::size_t* out_read
) {
    if (!init() || !g_nt_read || !process || !out_buf || size == 0) {
        if (out_read) *out_read = 0;
        return false;
    }

    SIZE_T bytes_read = 0;
    const LONG status = g_nt_read(
        process,
        reinterpret_cast<PVOID>(address),
        out_buf,
        static_cast<SIZE_T>(size),
        &bytes_read
    );
    if (out_read) {
        *out_read = static_cast<std::size_t>(bytes_read);
    }
    return status >= 0 && bytes_read == static_cast<SIZE_T>(size);
}

bool NativeApi::write_virtual_memory(
    HANDLE process,
    std::uintptr_t address,
    const void* in_buf,
    std::size_t size,
    std::size_t* out_written
) {
#ifdef RITMADA_READ_ONLY_ONLY
    (void)process;
    (void)address;
    (void)in_buf;
    (void)size;
    if (out_written) *out_written = 0;
    return false;
#else
    if (!init() || !g_nt_write || !process || !in_buf || size == 0) {
        if (out_written) *out_written = 0;
        return false;
    }

    SIZE_T bytes_written = 0;
    const LONG status = g_nt_write(
        process,
        reinterpret_cast<PVOID>(address),
        in_buf,
        static_cast<SIZE_T>(size),
        &bytes_written
    );
    if (out_written) {
        *out_written = static_cast<std::size_t>(bytes_written);
    }
    return status >= 0 && bytes_written == static_cast<SIZE_T>(size);
#endif
}

} // namespace ritmada::stealth
