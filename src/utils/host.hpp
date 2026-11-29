#pragma once
#include <charconv>
#include <string_view>

namespace utils::network {
[[nodiscard]] inline bool is_valid_ip_address(std::string_view host)
{
    for (int i = 0; i < 4; ++i) {
        const auto dot = host.find('.');
        const auto part = host.substr(0, dot);
        if ((dot == host.npos) != (i == 3) || part.empty() || part.size() > 3 ||
            (part.size() > 1 && part.front() == '0')) {
            return false;
        }
        unsigned value{};
        const auto end = part.data() + part.size();
        const auto [ptr, ec] = std::from_chars(part.data(), end, value);
        if (ec != std::errc{} || ptr != end || value > 255) {
            return false;
        }
        if (dot != host.npos) host.remove_prefix(dot + 1);
    }
    return true;
}

// A bare IPv4 literal or DNS name, never a URL, Host header or hosts-file row.
[[nodiscard]] inline bool is_valid_server_address(std::string_view host)
{
    if (host.empty() || host.size() > 253) return false;
    if (host.find_first_not_of("0123456789.") == host.npos) return is_valid_ip_address(host);
    for (;;) {
        const auto dot = host.find('.');
        const auto label = host.substr(0, dot);
        if (label.empty() || label.size() > 63 || label.front() == '-' || label.back() == '-' ||
            label.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-") != label.npos) {
            return false;
        }
        if (dot == host.npos) return true;
        host.remove_prefix(dot + 1);
    }
}
}
