// HTTP + WebSocket server. Single-threaded, so input needs no locking.
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <boost/beast/websocket.hpp>
#include <boost/json/src.hpp>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <iostream>
#include <memory>
#include <random>
#include <set>
#include <thread>
#include "app.hpp"
#include "input.hpp"
#include "page.hpp"

namespace asio = boost::asio;
namespace beast = boost::beast;
namespace http = beast::http;
namespace ws = beast::websocket;
namespace json = boost::json;
using tcp = asio::ip::tcp;
using namespace std::chrono_literals;

// Releases whatever a client still holds when its session ends.
struct Held {
    Input& input;
    std::set<std::string> keys;
    bool counted = false;
    void release() {
        for (const auto& k : keys) input.set(k, false);
        keys.clear();
        if (counted) { input.stick(0, 0, 0); input.stick(1, 0, 0); }
    }
    ~Held() { release(); if (counted) --clients; }
};

asio::awaitable<void> session(tcp::socket socket, Input& input, std::string token) {
    try {
        socket.set_option(tcp::no_delay(true));
        beast::tcp_stream stream(std::move(socket));
        stream.expires_after(5s);
        beast::flat_buffer buffer;
        http::request<http::string_body> req;
        co_await http::async_read(stream, buffer, req, asio::use_awaitable);

        if (!ws::is_upgrade(req) || req.target() != "/ws") {
            http::response<http::string_body> res{
                req.target() == "/" ? http::status::ok : http::status::not_found, req.version()};
            res.set(http::field::content_type, "text/html; charset=utf-8");
            if (req.target() == "/") res.body() = PAGE;
            res.prepare_payload();
            co_await http::async_write(stream, res, asio::use_awaitable);
            co_return;
        }

        ws::stream<beast::tcp_stream> sock(std::move(stream));
        beast::get_lowest_layer(sock).expires_never();
        // Wi-Fi stalls are normal: only a long silence ends the session.
        sock.set_option(ws::stream_base::timeout{5s, 10s, false});
        sock.read_message_max(16 * 1024);
        co_await sock.async_accept(req, asio::use_awaitable);

        auto state = std::make_shared<Held>(Held{input, {}});
        Held& held = *state;
        asio::steady_timer quiet(co_await asio::this_coro::executor);
        bool authed = false;
        for (;;) {
            beast::flat_buffer frame;
            co_await sock.async_read(frame, asio::use_awaitable);
            // Let go of held inputs after 1.5 s of silence, without disconnecting.
            quiet.expires_after(1500ms);
            quiet.async_wait([weak = std::weak_ptr<Held>(state)](const boost::system::error_code& ec) {
                if (auto h = weak.lock(); h && !ec) h->release();
            });
            const auto msg = json::parse(beast::buffers_to_string(frame.data())).as_object();
            const auto& type = msg.at("t").as_string();
            const auto str = [&](const char* k) { return std::string(msg.at(k).as_string()); };
            const auto num = [&](const char* k, int limit) {
                return std::clamp(msg.at(k).to_number<int>(), -limit, limit);
            };

            if (!authed) {
                if (type != "auth" || str("token") != token) co_return;
                authed = true;
                held.counted = true;
                ++clients;
                co_await sock.async_write(asio::buffer("ok", 2), asio::use_awaitable);
            } else if (type == "ping") {
                co_await sock.async_write(asio::buffer("pong", 4), asio::use_awaitable);
            } else if (type == "down") {
                held.keys.insert(str("a"));
                input.set(str("a"), true);
            } else if (type == "up") {
                held.keys.erase(str("a"));
                input.set(str("a"), false);
            } else if (type == "stick") {
                input.stick(num("s", 1), num("x", 32767), num("y", 32767));
            } else if (type == "move") {
                input.move(num("x", 500), num("y", 500));
            } else if (type == "scroll") {
                input.scroll(num("y", 10));
            } else if (type == "text") {
                input.text(str("s"));
            }
        }
    } catch (const std::exception&) {
        // Disconnects, timeouts and malformed messages all just end the session.
    }
}

asio::awaitable<void> serve(tcp::acceptor& acceptor, Input& input, std::string token) {
    for (;;) {
        auto socket = co_await acceptor.async_accept(asio::use_awaitable);
        asio::co_spawn(acceptor.get_executor(), session(std::move(socket), input, token),
                       asio::detached);
    }
}

std::string lanIp(asio::io_context& io) {
    // Connecting a UDP socket sends nothing; it only selects the outgoing interface.
    try {
        asio::ip::udp::socket s(io, asio::ip::udp::v4());
        s.connect({asio::ip::make_address("8.8.8.8"), 80});
        return s.local_endpoint().address().to_string();
    } catch (const std::exception&) {
        return "<your-PC-IP>";
    }
}

int main() {
    try {
        char token[9];
        std::snprintf(token, sizeof token, "%08x", static_cast<unsigned>(std::random_device{}()));
        Input input;  // must outlive io: ending sessions release keys
        asio::io_context io(1);
        tcp::acceptor acceptor(io, {tcp::v4(), 8080});
        const std::string url = "http://" + lanIp(io) + ":8080/#" + token;
        std::cout << "Open this on your phone (same Wi-Fi):\n  " << url << std::endl;
        asio::co_spawn(io, serve(acceptor, input, token), asio::detached);
#ifdef _WIN32
        std::thread server([&] { io.run(); });
        showWindow(url, input.gamepad());
        io.stop();
        server.join();
#else
        io.run();
#endif
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
#ifdef _WIN32
        MessageBoxA(nullptr, e.what(), "PC Remote could not start (is it already running?)", MB_ICONERROR);
#endif
        return 1;
    }
}
