#pragma once

#include "memory/memory_backend.hpp"

#include <mutex>
#include <unordered_map>
#include <vector>

namespace ritmada {

class ProcessMemory : public IMemoryBackend {
public:
    ProcessMemory() = default;
    ~ProcessMemory() override;

    ProcessMemory(const ProcessMemory&) = delete;
    ProcessMemory& operator=(const ProcessMemory&) = delete;
    ProcessMemory(ProcessMemory&& other) noexcept;
    ProcessMemory& operator=(ProcessMemory&& other) noexcept;

    bool attach(std::wstring_view process_name = L"cs2.exe", bool request_write = false) override;
    bool set_write_access(bool enable);
    bool is_write_enabled() const override { return write_enabled_; }
    void detach() override;
    bool is_attached() const override;
    bool check_alive();
    std::uint32_t pid() const override;
    HWND find_main_window() const override;

    std::optional<ModuleInfo> get_module(std::wstring_view module_name) const override;
    void refresh_module_cache() const;
    PeHeaderInfo read_pe_header(std::uintptr_t module_base) const;
    static PeHeaderInfo read_pe_header_from_file(const std::filesystem::path& file_path);

    bool read_bytes(std::uintptr_t address, void* out_buf, std::size_t size) const override;
    bool write_bytes(std::uintptr_t address, const void* in_buf, std::size_t size) const override;

    template <typename T>
    std::optional<T> read(std::uintptr_t address) const {
        static_assert(std::is_trivially_copyable_v<T>, "ProcessMemory::read requires trivially copyable type");
        T value{};
        if (!read_bytes(address, &value, sizeof(T))) {
            return std::nullopt;
        }
        return value;
    }

    template <typename T>
    bool write(std::uintptr_t address, const T& value) const {
        static_assert(std::is_trivially_copyable_v<T>, "ProcessMemory::write requires trivially copyable type");
        return write_bytes(address, &value, sizeof(T));
    }

    std::string read_c_string(std::uintptr_t address, std::size_t max_len = 64) const;

    std::optional<std::vector<std::uint8_t>> read_section(
        std::uintptr_t module_base,
        std::string_view section_name,
        std::uint32_t& out_rva
    ) const;

private:
    HANDLE handle_ = nullptr;
    std::uint32_t pid_ = 0;
    bool write_enabled_ = false;
    mutable std::mutex modules_mutex_;
    mutable std::unordered_map<std::wstring, ModuleInfo> module_cache_;
};

} // namespace ritmada
