#include "config.hpp"

#include <filesystem>
#include <glaze/glaze.hpp>
#include <spdlog/spdlog.h>

#include "../utils/host.hpp"

namespace core {
Config::Config()
{
    if (const auto read_ec = glz::read_file_json(config_, "config.json", std::string{})) {
        if (read_ec.ec != glz::error_code::file_open_failure || std::filesystem::exists("config.json")) {
            throw std::runtime_error{
                fmt::format("Failed to load configuration file: {}", glz::format_error(read_ec))
            };
        }

        spdlog::warn("Configuration file \"config.json\" not found. Creating default configuration file...");
        if (const auto write_ec = glz::write_file_json<glz::opts{.prettify = true}>(config_, "config.json", std::string{})) {
            throw std::runtime_error{
                fmt::format("Failed to create default configuration file: {}", glz::format_error(write_ec))
            };
        }

        spdlog::info("Default configuration file \"config.json\" created successfully.");
    }

    const auto& server = config_.server;
    if (!utils::network::is_valid_server_address(server.address)) {
        throw std::runtime_error{ "config.json: server.address must be a bare IPv4 address or DNS name (no URL, port or hosts-file entry)" };
    }
    if (server.https_port < 1 || server.https_port > 65535 || server.port < 1 || server.port > 65535) {
        throw std::runtime_error{ "config.json: server.https_port and server.port must be between 1 and 65535" };
    }
    spdlog::info("Configured HTTPS upstream: {}:{}; local game port: {}", server.address, server.https_port, server.port);
}
}

// FIXME: Clangd: In template: constexpr variable 'str' must be initialized by a constant expression
// template<> struct glz::meta<core::Config::ServerConfig> : glz::camel_case {};
// template<> struct glz::meta<core::Config::ClientConfig> : glz::camel_case {};
// template<> struct glz::meta<core::Config::LogConfig> : glz::camel_case {};
// template<> struct glz::meta<core::Config::WrapperConfig> : glz::camel_case {};
