#include "memory/pattern_scanner.hpp"

#include <cctype>
#include <cstring>
#include <limits>

namespace ritmada {

namespace {

int hex_val(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return 10 + (c - 'a');
    }
    if (c >= 'A' && c <= 'F') {
        return 10 + (c - 'A');
    }
    return -1;
}

} // namespace

std::optional<Pattern> parse_ida_pattern(std::string_view ida_pattern) {
    Pattern out;
    std::size_t i = 0;
    const std::size_t n = ida_pattern.size();

    while (i < n) {
        while (i < n && std::isspace(static_cast<unsigned char>(ida_pattern[i]))) {
            ++i;
        }
        if (i >= n) {
            break;
        }

        const std::size_t start = i;
        while (i < n && !std::isspace(static_cast<unsigned char>(ida_pattern[i]))) {
            ++i;
        }
        const std::string_view token = ida_pattern.substr(start, i - start);

        if (token == "?" || token == "??") {
            out.bytes.push_back(0);
            out.mask.push_back(false);
        } else if (token.size() == 2) {
            const int hi = hex_val(token[0]);
            const int lo = hex_val(token[1]);
            if (hi < 0 || lo < 0) {
                return std::nullopt;
            }
            out.bytes.push_back(static_cast<std::uint8_t>((hi << 4) | lo));
            out.mask.push_back(true);
        } else {
            return std::nullopt;
        }
    }

    if (out.bytes.empty()) {
        return std::nullopt;
    }
    return out;
}

std::vector<std::size_t> find_all(
    std::span<const std::uint8_t> haystack,
    const Pattern& pattern
) {
    std::vector<std::size_t> matches;
    const std::size_t pat_len = pattern.bytes.size();
    if (pat_len == 0 || pattern.mask.size() != pat_len || haystack.size() < pat_len) {
        return matches;
    }

    const std::size_t limit = haystack.size() - pat_len;
    for (std::size_t i = 0; i <= limit; ++i) {
        bool ok = true;
        for (std::size_t j = 0; j < pat_len; ++j) {
            if (pattern.mask[j] && haystack[i + j] != pattern.bytes[j]) {
                ok = false;
                break;
            }
        }
        if (ok) {
            matches.push_back(i);
        }
    }
    return matches;
}

std::optional<std::size_t> find_unique(
    std::span<const std::uint8_t> haystack,
    const Pattern& pattern
) {
    const auto matches = find_all(haystack, pattern);
    if (matches.size() != 1) {
        return std::nullopt;
    }
    return matches[0];
}

std::optional<std::int32_t> read_disp32(
    std::span<const std::uint8_t> section_bytes,
    std::size_t match_offset,
    std::size_t disp_offset
) {
    if (match_offset > section_bytes.size() ||
        disp_offset > section_bytes.size() - match_offset ||
        section_bytes.size() - (match_offset + disp_offset) < sizeof(std::int32_t)) {
        return std::nullopt;
    }

    std::int32_t disp = 0;
    std::memcpy(&disp, section_bytes.data() + match_offset + disp_offset, sizeof(std::int32_t));
    return disp;
}

std::optional<std::uint32_t> resolve_rip_relative(
    std::span<const std::uint8_t> section_bytes,
    std::uint32_t section_rva,
    std::size_t match_offset,
    std::size_t disp_offset,
    std::size_t instr_len
) {
    const auto disp = read_disp32(section_bytes, match_offset, disp_offset);
    if (!disp) {
        return std::nullopt;
    }

    const std::int64_t target_rva =
        static_cast<std::int64_t>(section_rva) +
        static_cast<std::int64_t>(match_offset) +
        static_cast<std::int64_t>(instr_len) +
        static_cast<std::int64_t>(*disp);

    if (target_rva < 0 || target_rva > static_cast<std::int64_t>(std::numeric_limits<std::uint32_t>::max())) {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>(target_rva);
}

} // namespace ritmada
