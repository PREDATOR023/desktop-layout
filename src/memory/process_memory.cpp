#include "memory/process_memory.hpp"
#include "stealth/native_api.hpp"
#include "stealth/obf_string.hpp"

#include <tlhelp32.h>

#include <algorithm>
#include <cstring>
#include <cwchar>
#include <fstream>
#include <limits>
#include <utility>

namespace ritmada {

namespace {

constexpr std::uintptr_t kMinUserAddress = 0x10000ULL;
constexpr std::uintptr_t kMaxUserAddress = 0x7FFFFFFFFFFFULL;

bool equals_ignore_case(std::wstring_view a, std::wstring_view b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::towlower(a[i]) != std::towlower(b[i])) {
            return false;
        }
    }
    return true;
}

std::wstring to_lower_wstring(std::wstring_view s) {
    std::wstring out;
    out.reserve(s.size());
    for (wchar_t ch : s) {
        out.push_back(static_cast<wchar_t>(std::towlower(ch)));
    }
    return out;
}

struct EnumWindowContext {
    std::uint32_t target_pid = 0;
    HWND best_hwnd = nullptr;
    long best_area = -1;
};

BOOL CALLBACK enum_windows_proc(HWND hwnd, LPARAM lparam) {
    auto* ctx = reinterpret_cast<EnumWindowContext*>(lparam);
    if (!ctx) {
        return FALSE;
    }

    DWORD win_pid = 0;
    GetWindowThreadProcessId(hwnd, &win_pid);
    if (win_pid != ctx->target_pid) {
        return TRUE;
    }

    if (!IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER) != nullptr) {
        return TRUE;
    }

    RECT rect{};
    if (!GetClientRect(hwnd, &rect)) {
        return TRUE;
    }

    const long w = rect.right - rect.left;
    const long h = rect.bottom - rect.top;
    if (w <= 0 || h <= 0) {
        return TRUE;
    }

    const long area = w * h;
    if (area > ctx->best_area) {
        ctx->best_area = area;
        ctx->best_hwnd = hwnd;
    }
    return TRUE;
}

} // namespace

ProcessMemory::~ProcessMemory() {
    detach();
}

ProcessMemory::ProcessMemory(ProcessMemory&& other) noexcept {
    std::lock_guard<std::mutex> lock(other.modules_mutex_);
    handle_ = std::exchange(other.handle_, nullptr);
    pid_ = std::exchange(other.pid_, 0);
    write_enabled_ = std::exchange(other.write_enabled_, false);
    module_cache_ = std::move(other.module_cache_);
}

ProcessMemory& ProcessMemory::operator=(ProcessMemory&& other) noexcept {
    if (this != &other) {
        detach();
        std::scoped_lock lock(modules_mutex_, other.modules_mutex_);
        handle_ = std::exchange(other.handle_, nullptr);
        pid_ = std::exchange(other.pid_, 0);
        write_enabled_ = std::exchange(other.write_enabled_, false);
        module_cache_ = std::move(other.module_cache_);
    }
    return *this;
}

bool ProcessMemory::attach(std::wstring_view process_name, bool request_write) {
    detach();
    if (process_name.empty()) {
        return false;
    }

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return false;
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);

    std::uint32_t found_pid = 0;
    if (Process32FirstW(snap, &entry)) {
        do {
            if (equals_ignore_case(entry.szExeFile, process_name)) {
                found_pid = static_cast<std::uint32_t>(entry.th32ProcessID);
                break;
            }
        } while (Process32NextW(snap, &entry));
    }
    CloseHandle(snap);

    if (found_pid == 0) {
        return false;
    }

#ifdef RITMADA_READ_ONLY_ONLY
    (void)request_write;
    const DWORD access = PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION;
    HANDLE proc = OpenProcess(access, FALSE, found_pid);
    if (!proc) {
        return false;
    }

    stealth::NativeApi::init();
    handle_ = proc;
    pid_ = found_pid;
    write_enabled_ = false;
#else
    const DWORD access = request_write
        ? (PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_LIMITED_INFORMATION)
        : (PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION);
    HANDLE proc = OpenProcess(access, FALSE, found_pid);
    if (!proc) {
        return false;
    }

    stealth::NativeApi::init();
    handle_ = proc;
    pid_ = found_pid;
    write_enabled_ = request_write;
#endif
    refresh_module_cache();
    return true;
}

bool ProcessMemory::set_write_access(bool enable) {
#ifdef RITMADA_READ_ONLY_ONLY
    (void)enable;
    return false;
#else
    if (!is_attached()) {
        return false;
    }
    if (write_enabled_ == enable) {
        return true;
    }

    const DWORD access = enable
        ? (PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_LIMITED_INFORMATION)
        : (PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION);
    HANDLE new_handle = OpenProcess(access, FALSE, pid_);
    if (!new_handle) {
        return false;
    }

    CloseHandle(handle_);
    handle_ = new_handle;
    write_enabled_ = enable;
    return true;
#endif
}

void ProcessMemory::detach() {
    if (handle_) {
        CloseHandle(handle_);
        handle_ = nullptr;
    }
    pid_ = 0;
    write_enabled_ = false;
    std::lock_guard<std::mutex> lock(modules_mutex_);
    module_cache_.clear();
}

bool ProcessMemory::is_attached() const {
    return handle_ != nullptr && pid_ != 0;
}

bool ProcessMemory::check_alive() {
    if (!is_attached()) {
        return false;
    }

    DWORD exit_code = 0;
    if (!GetExitCodeProcess(handle_, &exit_code) || exit_code != STILL_ACTIVE) {
        detach();
        return false;
    }
    return true;
}

std::uint32_t ProcessMemory::pid() const {
    return pid_;
}

HWND ProcessMemory::find_main_window() const {
    if (!is_attached()) {
        return nullptr;
    }

    EnumWindowContext ctx{};
    ctx.target_pid = pid_;
    EnumWindows(enum_windows_proc, reinterpret_cast<LPARAM>(&ctx));
    return ctx.best_hwnd;
}

void ProcessMemory::refresh_module_cache() const {
    if (!is_attached()) {
        return;
    }

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid_);
    if (snap == INVALID_HANDLE_VALUE) {
        return;
    }

    std::unordered_map<std::wstring, ModuleInfo> fresh;
    MODULEENTRY32W me{};
    me.dwSize = sizeof(me);

    if (Module32FirstW(snap, &me)) {
        do {
            ModuleInfo info{};
            info.base = reinterpret_cast<std::uintptr_t>(me.modBaseAddr);
            info.size = static_cast<std::uint32_t>(me.modBaseSize);
            info.name = me.szModule;
            info.path = me.szExePath;
            fresh.emplace(to_lower_wstring(me.szModule), std::move(info));
        } while (Module32NextW(snap, &me));
    }

    CloseHandle(snap);

    std::lock_guard<std::mutex> lock(modules_mutex_);
    module_cache_ = std::move(fresh);
}

std::optional<ModuleInfo> ProcessMemory::get_module(std::wstring_view module_name) const {
    if (!is_attached() || module_name.empty()) {
        return std::nullopt;
    }

    const std::wstring key = to_lower_wstring(module_name);
    {
        std::lock_guard<std::mutex> lock(modules_mutex_);
        if (!module_cache_.empty()) {
            const auto it = module_cache_.find(key);
            if (it != module_cache_.end()) {
                return it->second;
            }
            return std::nullopt;
        }
    }

    refresh_module_cache();
    std::lock_guard<std::mutex> lock(modules_mutex_);
    const auto it = module_cache_.find(key);
    if (it != module_cache_.end()) {
        return it->second;
    }
    return std::nullopt;
}

PeHeaderInfo ProcessMemory::read_pe_header(std::uintptr_t module_base) const {
    PeHeaderInfo info{};
    if (!is_attached() || module_base < kMinUserAddress) {
        return info;
    }

    const auto dos = read<IMAGE_DOS_HEADER>(module_base);
    if (!dos || dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x1000) {
        return info;
    }

    const std::uintptr_t nt_addr = module_base + static_cast<std::uintptr_t>(dos->e_lfanew);
    const auto sig = read<std::uint32_t>(nt_addr);
    if (!sig || *sig != IMAGE_NT_SIGNATURE) {
        return info;
    }

    const auto file_hdr = read<IMAGE_FILE_HEADER>(nt_addr + sizeof(std::uint32_t));
    if (!file_hdr) {
        return info;
    }

    const std::uintptr_t opt_addr = nt_addr + sizeof(std::uint32_t) + sizeof(IMAGE_FILE_HEADER);
    const auto opt_magic = read<std::uint16_t>(opt_addr);
    if (!opt_magic) {
        return info;
    }

    std::uint32_t size_of_image = 0;
    if (*opt_magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
        const auto opt64 = read<IMAGE_OPTIONAL_HEADER64>(opt_addr);
        if (!opt64) {
            return info;
        }
        size_of_image = opt64->SizeOfImage;
    } else if (*opt_magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC) {
        const auto opt32 = read<IMAGE_OPTIONAL_HEADER32>(opt_addr);
        if (!opt32) {
            return info;
        }
        size_of_image = opt32->SizeOfImage;
    } else {
        return info;
    }

    info.valid = true;
    info.time_date_stamp = file_hdr->TimeDateStamp;
    info.size_of_image = size_of_image;
    info.machine = file_hdr->Machine;
    return info;
}

PeHeaderInfo ProcessMemory::read_pe_header_from_file(const std::filesystem::path& file_path) {
    PeHeaderInfo info{};
    std::ifstream file(file_path, std::ios::binary);
    if (!file.is_open()) {
        return info;
    }

    IMAGE_DOS_HEADER dos{};
    file.read(reinterpret_cast<char*>(&dos), sizeof(dos));
    if (!file || dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew <= 0) {
        return info;
    }

    file.seekg(dos.e_lfanew, std::ios::beg);
    std::uint32_t sig = 0;
    file.read(reinterpret_cast<char*>(&sig), sizeof(sig));
    if (!file || sig != IMAGE_NT_SIGNATURE) {
        return info;
    }

    IMAGE_FILE_HEADER file_hdr{};
    file.read(reinterpret_cast<char*>(&file_hdr), sizeof(file_hdr));
    if (!file) {
        return info;
    }

    std::uint16_t opt_magic = 0;
    const auto opt_pos = file.tellg();
    file.read(reinterpret_cast<char*>(&opt_magic), sizeof(opt_magic));
    if (!file) {
        return info;
    }

    file.seekg(opt_pos, std::ios::beg);
    std::uint32_t size_of_image = 0;
    if (opt_magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
        IMAGE_OPTIONAL_HEADER64 opt64{};
        file.read(reinterpret_cast<char*>(&opt64), sizeof(opt64));
        if (!file) {
            return info;
        }
        size_of_image = opt64.SizeOfImage;
    } else if (opt_magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC) {
        IMAGE_OPTIONAL_HEADER32 opt32{};
        file.read(reinterpret_cast<char*>(&opt32), sizeof(opt32));
        if (!file) {
            return info;
        }
        size_of_image = opt32.SizeOfImage;
    } else {
        return info;
    }

    info.valid = true;
    info.time_date_stamp = file_hdr.TimeDateStamp;
    info.size_of_image = size_of_image;
    info.machine = file_hdr.Machine;
    return info;
}

bool ProcessMemory::read_bytes(std::uintptr_t address, void* out_buf, std::size_t size) const {
    if (!is_attached() || !out_buf || size == 0) {
        return false;
    }
    if (address < kMinUserAddress || address > kMaxUserAddress) {
        return false;
    }
    if (size > (kMaxUserAddress - address + 1)) {
        return false;
    }

    std::size_t bytes_read = 0;
    if (!stealth::NativeApi::read_virtual_memory(handle_, address, out_buf, size, &bytes_read)) {
        return false;
    }
    return bytes_read == size;
}

bool ProcessMemory::write_bytes(std::uintptr_t address, const void* in_buf, std::size_t size) const {
#ifdef RITMADA_READ_ONLY_ONLY
    (void)address;
    (void)in_buf;
    (void)size;
    return false;
#else
    if (!handle_ || !write_enabled_ || !in_buf || size == 0) {
        return false;
    }
    if (address < kMinUserAddress || address > kMaxUserAddress) {
        return false;
    }
    if (size > (kMaxUserAddress - address + 1)) {
        return false;
    }

    std::size_t written = 0;
    if (!stealth::NativeApi::write_virtual_memory(handle_, address, in_buf, size, &written)) {
        return false;
    }
    return written == size;
#endif
}

std::string ProcessMemory::read_c_string(std::uintptr_t address, std::size_t max_len) const {
    if (!is_attached() || max_len == 0 || address < kMinUserAddress || address > kMaxUserAddress) {
        return {};
    }

    std::string buf(max_len, '\0');
    if (!read_bytes(address, buf.data(), max_len)) {
        // Fallback: read byte-by-byte up to page/null boundary if full max_len crosses unmapped memory.
        std::string result;
        result.reserve(std::min<std::size_t>(max_len, 32));
        for (std::size_t i = 0; i < max_len; ++i) {
            char ch = '\0';
            if (!read_bytes(address + i, &ch, 1) || ch == '\0') {
                break;
            }
            result.push_back(ch);
        }
        return result;
    }

    const auto nul = buf.find('\0');
    if (nul != std::string::npos) {
        buf.resize(nul);
    }
    return buf;
}

std::optional<std::vector<std::uint8_t>> ProcessMemory::read_section(
    std::uintptr_t module_base,
    std::string_view section_name,
    std::uint32_t& out_rva
) const {
    out_rva = 0;
    if (!is_attached() || module_base < kMinUserAddress || section_name.empty() || section_name.size() > 8) {
        return std::nullopt;
    }

    const auto dos = read<IMAGE_DOS_HEADER>(module_base);
    if (!dos || dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x1000) {
        return std::nullopt;
    }

    const std::uintptr_t nt_addr = module_base + static_cast<std::uintptr_t>(dos->e_lfanew);
    const auto sig = read<std::uint32_t>(nt_addr);
    if (!sig || *sig != IMAGE_NT_SIGNATURE) {
        return std::nullopt;
    }

    const auto file_hdr = read<IMAGE_FILE_HEADER>(nt_addr + sizeof(std::uint32_t));
    if (!file_hdr || file_hdr->NumberOfSections == 0 || file_hdr->NumberOfSections > 128) {
        return std::nullopt;
    }

    const std::uintptr_t sec_table_addr =
        nt_addr + sizeof(std::uint32_t) + sizeof(IMAGE_FILE_HEADER) + file_hdr->SizeOfOptionalHeader;

    for (std::uint16_t i = 0; i < file_hdr->NumberOfSections; ++i) {
        const auto sec = read<IMAGE_SECTION_HEADER>(sec_table_addr + static_cast<std::uintptr_t>(i) * sizeof(IMAGE_SECTION_HEADER));
        if (!sec) {
            return std::nullopt;
        }

        char name_buf[9] = {};
        std::memcpy(name_buf, sec->Name, 8);
        if (section_name == std::string_view(name_buf)) {
            const std::uint32_t sec_size = sec->Misc.VirtualSize > 0 ? sec->Misc.VirtualSize : sec->SizeOfRawData;
            if (sec_size == 0 || sec_size > 128U * 1024U * 1024U) {
                return std::nullopt;
            }

            std::vector<std::uint8_t> data(sec_size, 0);
            const std::uintptr_t sec_addr = module_base + sec->VirtualAddress;
            if (!read_bytes(sec_addr, data.data(), sec_size)) {
                // Read page-by-page so partial guard/noaccess pages do not abort the whole section.
                constexpr std::size_t kPageSize = 4096;
                std::size_t any_ok = 0;
                for (std::size_t offset = 0; offset < sec_size; offset += kPageSize) {
                    const std::size_t chunk = std::min<std::size_t>(kPageSize, sec_size - offset);
                    if (read_bytes(sec_addr + offset, data.data() + offset, chunk)) {
                        ++any_ok;
                    }
                }
                if (any_ok == 0) {
                    return std::nullopt;
                }
            }

            out_rva = sec->VirtualAddress;
            return data;
        }
    }

    return std::nullopt;
}

} // namespace ritmada
