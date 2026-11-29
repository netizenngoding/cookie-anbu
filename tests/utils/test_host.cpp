#include <gtest/gtest.h>
#include "utils/host.hpp"

using namespace utils::network;

TEST(UpstreamHost, IPv4LiteralsDoNotNeedDNS)
{
    for (const auto* ip : { "192.0.2.10", "127.0.0.1", "255.255.255.255" }) {
        EXPECT_TRUE(is_valid_ip_address(ip)) << ip;
        EXPECT_TRUE(is_valid_server_address(ip)) << ip;
    }
    for (const auto* ip : { ".1.2.3.4", "1.2.3.4.", "1.2.3", "1..2.3", "256.1.2.3", "01.2.3.4", "1x.2.3.4" }) {
        EXPECT_FALSE(is_valid_ip_address(ip)) << ip;
    }
}

TEST(UpstreamHost, AcceptsNamesNotURLsOrHostsFileRows)
{
    EXPECT_TRUE(is_valid_server_address("gtps-1.example.net"));
    for (const auto* host : { "", "https://example.net", "example.net:443", "example.net/path", "a@b",
                              "192.0.2.10 example.net", "256.0.0.1", "a..b", "a.-b", "bad\r\nname" }) {
        EXPECT_FALSE(is_valid_server_address(host)) << host;
    }
}
