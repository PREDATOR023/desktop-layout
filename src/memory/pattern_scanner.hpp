#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace ritmada {

struct Pattern {
    std::vector<std::uint8_t> bytes;
    std::vector<bool> mask;
};

std::optional<Pattern> parse_ida_pattern(std::string_view ida_pattern);

std::vector<std::size_t> find_all(
    std::span<const std::uint8_t> haystack,
    const Pattern& pattern
);

std::optional<std::size_t> find_unique(
    std::span<const std::uint8_t> haystack,
    const Pattern& pattern
);

std::optional<std::uint32_t> resolve_rip_relative(
    std::span<const std::uint8_t> section_bytes,
    std::uint32_t section_rva,
    std::size_t match_offset,
    std::size_t disp_offset,
    std::size_t instr_len
);

std::optional<std::int32_t> read_disp32(
    std::span<const std::uint8_t> section_bytes,
    std::size_t match_offset,
    std::size_t disp_offset
);

} // namespace ritmada
