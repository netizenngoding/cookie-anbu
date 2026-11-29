#pragma once
#include <memory>
#include <vector>

#include <spdlog/spdlog.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>

namespace core {
inline void initialize_logger()
{
    auto console = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
#ifdef GTPROXY_DEBUG
    console->set_level(spdlog::level::trace);
#else
    console->set_level(spdlog::level::info);
#endif
    std::vector<spdlog::sink_ptr> sinks{ console };
    try {
        sinks.push_back(std::make_shared<spdlog::sinks::rotating_file_sink_mt>("proxy.log", 2 * 1024 * 1024, 4));
    } catch (const spdlog::spdlog_ex& e) {
        spdlog::warn("Cannot write proxy.log; logging to console only: {}", e.what());
    }
    auto logger = std::make_shared<spdlog::logger>("GTProxy", sinks.begin(), sinks.end());
    logger->set_level(spdlog::level::trace);
    logger->flush_on(spdlog::level::err);
    spdlog::set_default_logger(logger);
    spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%t] [%^%l%$] %v");
}
}
