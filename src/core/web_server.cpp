#include "web_server.hpp"

#include <charconv>
#include <stdexcept>

#include <fmt/format.h>
#include <spdlog/spdlog.h>

#include "../utils/host.hpp"
#include "../utils/text_parse.hpp"

namespace core {
namespace {
constexpr auto cert_path = "./resources/cert.pem";
constexpr auto key_path = "./resources/key.pem";

void require_tls_resources(const httplib::SSLServer& server)
{
    if (!server.is_valid()) {
        throw std::runtime_error{ "Cannot load the local TLS certificate/key. Check resources/cert.pem and resources/key.pem in the working directory (readable, matching PEM files)." };
    }
}
}

void WebServer::check_tls_resources()
{
    require_tls_resources(httplib::SSLServer{ cert_path, key_path });
}

WebServer::WebServer(
    Config& config,
    event::Dispatcher& dispatcher,
    network::Client& client,
    network::Server& server
)
    : config_{ config }
    , dispatcher_{ dispatcher }
    , client_{ client }
    , server_{ server }
    , dns_resolver_{ network::create_dns_provider(config_.get_client_config().dns_server) }
    , https_server_{ cert_path, key_path }
{
    require_tls_resources(https_server_);
    setup_server();

    dispatcher_.appendListener(event::Type::ClientConnect, [this](const event::Event& e) { on_client_connect(e); });
    dispatcher_.appendListener(event::Type::ClientDisconnect, [this](const event::Event& e) { on_client_disconnect(e); });

    // Register routes before starting the worker. Do not leave a half-started
    // proxy on a bind failure or call stop() before listen() has started.
    server_thread_ = std::thread{ [this] {
        if (!https_server_.listen("127.0.0.1", 443)) {
            spdlog::error("Local HTTPS listener stopped on 127.0.0.1:443");
        }
    } };
    https_server_.wait_until_ready();
    if (!https_server_.is_running()) {
        server_thread_.join();
        throw std::runtime_error{ "Cannot start local HTTPS on 127.0.0.1:443. Check whether TCP port 443 is already in use or reserved." };
    }
    spdlog::info("Local HTTPS listening on 127.0.0.1:443");
}

WebServer::~WebServer()
{
    if (server_thread_.joinable()) {
        https_server_.stop();
        server_thread_.join();
    }
}

void WebServer::setup_server()
{
    https_server_.set_logger([](const httplib::Request& req, const httplib::Response& res) {
        spdlog::info("{} {} {}", req.method, req.path, res.status);
    });

    https_server_.set_error_handler([](const httplib::Request&, httplib::Response& res) {
        res.set_content(
            fmt::format("{} ({})", httplib::status_message(res.status), res.status),
            "text/plain"
        );
    });

    https_server_.set_exception_handler([](const httplib::Request&, httplib::Response& res, const std::exception_ptr& ep) {
        res.status = 500;
        try {
            std::rethrow_exception(ep);
        }
        catch (const std::exception& e) {
            res.set_content(fmt::format("{}", e.what()), "text/plain");
        }
        catch (...) { // This should never happen, but just in case
            res.set_content("Unknown Exception", "text/plain");
        }
    });

    https_server_.Post("/growtopia/server_data.php", [this](
        const httplib::Request& req,
        httplib::Response& res
    ) -> bool {
        const auto& upstream = config_.get_server_config();
        const auto ip = dns_resolver_.resolve_ip(upstream.address);
        if (ip.empty()) {
            res.status = 502;
            res.set_content("Failed to resolve configured upstream", "text/plain");
            return true;
        }

        // Connect to the resolved address, but verify TLS and send SNI/Host
        // for the configured upstream itself, not the incoming request's Host.
        httplib::SSLClient cli{ upstream.address, upstream.https_port };
        if (upstream.address != ip) cli.set_hostname_addr_map({ { upstream.address, ip } });
        cli.set_connection_timeout(5);
        cli.set_read_timeout(10);
        cli.set_write_timeout(5);
        httplib::Headers headers{ { "User-Agent", req.get_header_value("User-Agent") } };
        httplib::Result response{ cli.Post("/growtopia/server_data.php", headers, req.params) };
        if (!response || response.error() != httplib::Error::Success) {
            spdlog::error("HTTPS metadata from {}:{} failed: {}", upstream.address, upstream.https_port,
                          httplib::to_string(response.error()));
            res.status = 502;
            res.set_content("Upstream HTTPS request failed", "text/plain");
            return true;
        }
        if (response->status != 200) {
            spdlog::error("Metadata endpoint returned HTTP {}", response->status);
            res.status = 502;
            res.set_content("Unexpected upstream HTTP status", "text/plain");
            return true;
        }

        if (response->body.empty()) {
            res.status = 502;
            res.set_content("Empty response from server", "text/plain");
            return true;
        }

        utils::TextParse text_parse{ response->body };
        if (text_parse.empty()) {
            spdlog::error("Failed to parse server_data.php response");
            res.status = 500;
            return true;
        }

        auto address = text_parse.get("server");
        auto port = text_parse.get("port");
        if (address.ends_with('\r')) address.pop_back();
        if (port.ends_with('\r')) port.pop_back();
        std::uint16_t game_port{};
        const auto end = port.data() + port.size();
        const auto [ptr, ec] = std::from_chars(port.data(), end, game_port);
        if (!utils::network::is_valid_server_address(address) || ec != std::errc{} || ptr != end || game_port == 0) {
            spdlog::error("Invalid game server address or port in metadata");
            res.status = 502;
            res.set_content("Invalid upstream game endpoint", "text/plain");
            return true;
        }

        text_parse.set("server", { "127.0.0.1" });
        text_parse.set("port", { std::to_string(config_.get_server_config().port) });
        text_parse.set("type2", { "1" });

        res.set_content(text_parse.get_raw(), "text/html");
        std::lock_guard lock{ pending_mutex_ };
        pending_.emplace(std::move(address), game_port);
        return true;
    });
}

void WebServer::on_client_connect(const event::Event&)
{
    std::optional<Endpoint> endpoint;
    {
        std::lock_guard lock{ pending_mutex_ };
        endpoint = std::exchange(pending_, std::nullopt);
    }
    if (endpoint && !client_.connect(endpoint->first, endpoint->second)) {
        spdlog::error("Cannot connect to game endpoint {}:{}", endpoint->first, endpoint->second);
    }
}

void WebServer::on_client_disconnect(const event::Event&)
{
    std::lock_guard lock{ pending_mutex_ };
    pending_.reset();
}
}
