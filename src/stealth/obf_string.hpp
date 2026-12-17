#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#ifndef RITMADA_BUILD_SEED
#define RITMADA_BUILD_SEED 0x9E3779B97F4A7C15ULL
#endif

namespace ritmada::stealth {

namespace detail {

constexpr std::uint64_t splitmix64(std::uint64_t x) noexcept {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27U)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31U);
}

template <typename CharT>
constexpr CharT key_unit(std::uint64_t key, std::size_t idx) noexcept {
    const std::uint64_t mixed = splitmix64(key ^ (static_cast<std::uint64_t>(idx) * 0xD6E8FEB86659FD93ULL));
    if constexpr (sizeof(CharT) == 1) {
        return static_cast<CharT>(static_cast<std::uint8_t>((mixed & 0xFFU) | 0x01U));
    } else {
        return static_cast<CharT>(static_cast<std::uint16_t>((mixed & 0xFFFFU) | 0x0001U));
    }
}

inline void wipe_buffer(void* ptr, std::size_t bytes) noexcept {
    if (!ptr || bytes == 0) {
        return;
    }
#ifdef _WIN32
    SecureZeroMemory(ptr, bytes);
#else
    volatile std::uint8_t* p = static_cast<volatile std::uint8_t*>(ptr);
    for (std::size_t i = 0; i < bytes; ++i) {
        p[i] = 0;
    }
#endif
}

} // namespace detail

template <typename CharT, std::size_t N>
class ScopedObfString {
public:
    explicit ScopedObfString(const std::array<CharT, N>& encrypted, std::uint64_t key) noexcept {
        for (std::size_t i = 0; i < N; ++i) {
            using UChar = std::make_unsigned_t<CharT>;
            const auto enc = static_cast<UChar>(encrypted[i]);
            const auto k = static_cast<UChar>(detail::key_unit<CharT>(key, i));
            buf_[i] = static_cast<CharT>(enc ^ k);
        }
        if constexpr (N > 0) {
            buf_[N - 1] = CharT{0};
        }
    }

    ~ScopedObfString() noexcept {
        detail::wipe_buffer(buf_.data(), buf_.size() * sizeof(CharT));
    }

    ScopedObfString(const ScopedObfString&) = delete;
    ScopedObfString& operator=(const ScopedObfString&) = delete;

    ScopedObfString(ScopedObfString&& other) noexcept : buf_(other.buf_) {
        detail::wipe_buffer(other.buf_.data(), other.buf_.size() * sizeof(CharT));
    }

    const CharT* c_str() const noexcept { return buf_.data(); }
    std::basic_string_view<CharT> view() const noexcept {
        return std::basic_string_view<CharT>(buf_.data(), N > 0 ? N - 1 : 0);
    }
    std::basic_string<CharT> str() const {
        return std::basic_string<CharT>(buf_.data(), N > 0 ? N - 1 : 0);
    }

    operator std::basic_string_view<CharT>() const noexcept { return view(); }

private:
    std::array<CharT, N> buf_{};
};

template <typename CharT, std::size_t N, std::uint64_t Key>
class ObfLiteral {
public:
    consteval ObfLiteral(const CharT (&str)[N]) noexcept {
        for (std::size_t i = 0; i < N; ++i) {
            using UChar = std::make_unsigned_t<CharT>;
            const auto ch = static_cast<UChar>(str[i]);
            const auto k = static_cast<UChar>(detail::key_unit<CharT>(Key, i));
            data_[i] = static_cast<CharT>(ch ^ k);
        }
    }

    ScopedObfString<CharT, N> decrypt_scoped() const noexcept {
        return ScopedObfString<CharT, N>(data_, Key);
    }

    std::basic_string<CharT> decrypt() const {
        return decrypt_scoped().str();
    }

private:
    std::array<CharT, N> data_{};
};

} // namespace ritmada::stealth

#define RITMADA_OBF_KEY(salt) \
    (::ritmada::stealth::detail::splitmix64( \
        static_cast<std::uint64_t>(RITMADA_BUILD_SEED) ^ \
        (static_cast<std::uint64_t>(__LINE__) * 0x9E3779B97F4A7C15ULL) ^ \
        static_cast<std::uint64_t>(salt)))

#define OBF_S(lit) \
    ([]() noexcept { \
        constexpr ::ritmada::stealth::ObfLiteral<char, sizeof(lit), RITMADA_OBF_KEY(sizeof(lit))> obf(lit); \
        return obf.decrypt_scoped(); \
    }())

#define OBF_WS(lit) \
    ([]() noexcept { \
        constexpr ::ritmada::stealth::ObfLiteral<wchar_t, sizeof(lit) / sizeof(wchar_t), RITMADA_OBF_KEY(sizeof(lit) + 17ULL)> obf(lit); \
        return obf.decrypt_scoped(); \
    }())
