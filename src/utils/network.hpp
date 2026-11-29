#pragma once
#include <cstdint>
#include <string>
#include <fmt/format.h>

namespace utils::network {
inline std::string format_ip_address(const std::uint32_t ip_address)
{
    return fmt::format(
        "{}.{}.{}.{}",
        ip_address & 0xFF,
        (ip_address >> 8) & 0xFF,
        (ip_address >> 16) & 0xFF,
        (ip_address >> 24) & 0xFF
    );
}
}
