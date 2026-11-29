#include <atomic>
#include <csignal>
#include <cstdio>
#include <string_view>
#include <spdlog/spdlog.h>

#include "core/core.hpp"
#include "core/logger.hpp"

namespace {
std::atomic_flag interrupted{};
void signal_handler(int) { interrupted.test_and_set(std::memory_order_relaxed); }
}

int main(int argc, char** argv)
{
    const bool check = argc == 2 && std::string_view{ argv[1] } == "--check";
    if (argc != 1 && !check) {
        std::fputs("Usage: Proxy [--check]\n", stderr);
        return 2;
    }
    if (check) std::fputs("[check] Initializing logging\n", stderr);
    try {
        core::initialize_logger();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Log initialization failed: %s\n", e.what());
        return 1;
    }

    try {
        if (check) {
            std::fputs("[check] Reading config.json\n", stderr);
            core::Config config{};
            std::fputs("[check] Loading local TLS files\n", stderr);
            core::WebServer::check_tls_resources();
            spdlog::info("Local configuration and TLS files loaded. No ports opened or upstream contacted.");
            return 0;
        }

        spdlog::info(
            "Starting GTProxy (v{}.{}.{}{})",
            GTPROXY_VERSION_MAJOR,
            GTPROXY_VERSION_MINOR,
            GTPROXY_VERSION_PATCH,
#ifdef GTPROXY_BUILD_VERSION
            fmt::format("-{}", GTPROXY_BUILD_VERSION)
#else
            ""
#endif
        );

        core::Core app{};
        std::signal(SIGINT, signal_handler);
        std::signal(SIGTERM, signal_handler);
        app.run(interrupted);
    } catch (const std::exception& e) {
        spdlog::error("Proxy stopped: {}", e.what());
        return 1;
    }

    spdlog::info("GTProxy stopped");
    return 0;
}
