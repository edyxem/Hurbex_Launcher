// The real live connection (src/adapters/http/WinHttpLive.cpp) with a tiny WebSocket server made
// here, on this PC (127.0.0.1): what Windows really does when it opens, talks, breaks or closes.
// Debug builds only: the published one refuses http://, even here.
#ifndef NDEBUG
#include <winsock2.h>
// winsock2 first: windows.h would bring the older one.
#include <ws2tcpip.h>

#include <bcrypt.h>
#include <wincrypt.h>

#include "hurbex/adapters/WinHttpLive.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace hurbex;
using namespace std::chrono_literals;

namespace {

// The answer to the key of a client, as the WebSocket standard (RFC 6455) wants it.
std::string acceptOf(const std::string& key) {
    std::string text = key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    std::array<UCHAR, 20> hash{};
    BCryptHash(BCRYPT_SHA1_ALG_HANDLE, nullptr, 0, reinterpret_cast<PUCHAR>(text.data()), static_cast<ULONG>(text.size()), hash.data(),
               static_cast<ULONG>(hash.size()));
    std::array<char, 64> out{};
    DWORD size = static_cast<DWORD>(out.size());
    CryptBinaryToStringA(hash.data(), static_cast<DWORD>(hash.size()), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, out.data(), &size);
    return {out.data(), size};
}

// Accepts one visitor, reads its request, then does what the test says.
class TinyServer {
public:
    explicit TinyServer(std::function<void(TinyServer&)> play) : play_(std::move(play)) {
        WSADATA data{};
        WSAStartup(MAKEWORD(2, 2), &data);
        listener_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        sockaddr_in here{};
        here.sin_family = AF_INET;
        here.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        bind(listener_, reinterpret_cast<sockaddr*>(&here), sizeof(here));
        listen(listener_, 1);
        int size = sizeof(here);
        getsockname(listener_, reinterpret_cast<sockaddr*>(&here), &size);
        url = "http://127.0.0.1:" + std::to_string(ntohs(here.sin_port)) + "/v1/live";
        thread_ = std::jthread([this] {
            visitor_ = accept(listener_, nullptr, nullptr);
            while (request.find("\r\n\r\n") == std::string::npos) {
                const std::string part = read();
                if (part.empty()) {
                    return;
                }
                request += part;
            }
            play_(*this);
        });
    }
    ~TinyServer() {
        cut();
        closesocket(listener_);
        thread_ = {};
        WSACleanup();
    }
    TinyServer(const TinyServer&) = delete;
    TinyServer& operator=(const TinyServer&) = delete;

    void say(const std::string& bytes) const { send(visitor_, bytes.data(), static_cast<int>(bytes.size()), 0); }
    std::string read() const {
        std::array<char, 2048> part{};
        const int got = recv(visitor_, part.data(), static_cast<int>(part.size()), 0);
        return got > 0 ? std::string(part.data(), static_cast<std::size_t>(got)) : std::string();
    }
    void accepted() const {
        const auto at = request.find("Sec-WebSocket-Key: ") + 19;
        say("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " +
            acceptOf(request.substr(at, request.find("\r\n", at) - at)) + "\r\n\r\n");
    }
    // A piece of message; first byte: 0x81 a whole text, 0x01 its beginning, 0x80 its end, 0x88 the goodbye.
    void frame(int first, const std::string& body) const {
        std::string head{static_cast<char>(first)};
        if (body.size() < 126) {
            head += static_cast<char>(body.size());
        } else {
            head += {static_cast<char>(126), static_cast<char>(body.size() >> 8U), static_cast<char>(body.size() & 0xFFU)};
        }
        say(head + body);
    }
    void cut() {
        if (const SOCKET s = std::exchange(visitor_, INVALID_SOCKET); s != INVALID_SOCKET) {
            shutdown(s, SD_BOTH);
            closesocket(s);
        }
    }

    std::string url, request;

private:
    std::function<void(TinyServer&)> play_;
    SOCKET listener_ = INVALID_SOCKET, visitor_ = INVALID_SOCKET;
    std::jthread thread_;
};

// What the listener was told, in order.
struct Heard {
    std::mutex mutex;
    std::condition_variable changed;
    std::vector<std::string> all;
    void add(const std::string& what) {
        {
            std::scoped_lock lock(mutex);
            all.push_back(what);
        }
        changed.notify_all();
    }
    LiveListener listener() {
        return {.opened = [this] { add("opened"); },
                .heard = [this](const std::string& text) { add(text.size() > 100 ? std::to_string(text.size()) + " letters" : text); },
                .ended = [this](int why) { add("ended " + std::to_string(why)); }};
    }
    std::vector<std::string> wait(std::size_t count) {
        std::unique_lock lock(mutex);
        changed.wait_for(lock, 10s, [&] { return all.size() >= count; });
        return all;
    }
};
using Told = std::vector<std::string>;

} // namespace

TEST_CASE("Live connection: opens with the token, hears whole texts, and why the server closed", "[live]") {
    Heard heard;
    TinyServer server([](TinyServer& s) {
        s.accepted();
        s.frame(0x81, R"({"type":"changed"})");
        s.frame(0x01, "in two ");
        s.frame(0x80, "pieces");
        s.frame(0x81, std::string(3000, 'x')); // longer than one reading
        s.frame(0x88, std::string("\x0F\xA0", 2) + "too_many"); // 4000
        s.read();
    });
    WinHttpLive live;
    live.open(server.url, {{"Authorization", "Bearer abc"}}, heard.listener());
    CHECK(heard.wait(5) == Told{"opened", R"({"type":"changed"})", "in two pieces", "3000 letters", "ended 4000"});
    CHECK(server.request.find("GET /v1/live HTTP/1.1\r\n") == 0);
    CHECK(server.request.find("Authorization: Bearer abc\r\n") != std::string::npos);
}

TEST_CASE("Live connection: refused, cut, or nobody there", "[live]") {
    WinHttpLive live;
    {
        Heard heard;
        TinyServer server([](TinyServer& s) { s.say("HTTP/1.1 401 Unauthorized\r\nContent-Length: 0\r\n\r\n"); });
        live.open(server.url, {}, heard.listener());
        CHECK(heard.wait(1) == Told{"ended 401"});
        live.close();
    }
    {
        Heard heard; // the token must not follow to another address
        TinyServer other([](TinyServer& s) { s.accepted(); });
        TinyServer server([&other](TinyServer& s) { s.say("HTTP/1.1 302 Found\r\nLocation: " + other.url + "\r\nContent-Length: 0\r\n\r\n"); });
        live.open(server.url, {{"Authorization", "Bearer abc"}}, heard.listener());
        CHECK(heard.wait(1) == Told{"ended 302"});
        live.close();
        CHECK(other.request.empty());
    }
    {
        Heard heard;
        TinyServer server([](TinyServer& s) {
            s.accepted();
            s.cut();
        });
        live.open(server.url, {}, heard.listener());
        CHECK(heard.wait(2) == Told{"opened", "ended 0"});
        live.close();
    }
    {
        Heard heard; // far more than a few words
        TinyServer server([](TinyServer& s) {
            s.accepted();
            s.frame(0x81, std::string(WinHttpLive::kLongestText + 1, 'x'));
            s.read();
        });
        live.open(server.url, {}, heard.listener());
        CHECK(heard.wait(2) == Told{"opened", "ended 0"});
        live.close();
    }
    for (const char* never : {"http://127.0.0.1:1/v1/live", "http://example.com/v1/live", "ftp://127.0.0.1/", "nothing"}) {
        Heard heard;
        live.open(never, {}, heard.listener());
        CHECK(heard.wait(1) == Told{"ended 0"});
        live.close();
    }
}

TEST_CASE("Live connection: closing says goodbye to the server, and the listener hears nothing more", "[live]") {
    Heard heard, seen;
    TinyServer server([&seen](TinyServer& s) {
        s.accepted();
        const std::string bytes = s.read(); // the frame of the goodbye: 0x88, then the code, masked
        if (bytes.size() >= 8) {
            const auto at = [&](std::size_t i) { return static_cast<unsigned char>(bytes[i]); };
            seen.add(std::to_string(at(0)) + " " + std::to_string(((at(6) ^ at(2)) << 8U) | (at(7) ^ at(3))));
        }
    });
    {
        WinHttpLive live;
        live.open(server.url, {}, heard.listener());
        CHECK(heard.wait(1) == Told{"opened"});
    } // Hurbex closes
    CHECK(seen.wait(1) == Told{"136 1000"});
    CHECK(heard.all == Told{"opened"});
}

TEST_CASE("Live connection: opened and closed quickly, many times", "[live]") {
    Heard heard;
    WinHttpLive live;
    for (int i = 0; i < 20; ++i) {
        TinyServer server([](TinyServer& s) {
            s.accepted();
            s.frame(0x81, "hello");
        });
        live.open(server.url, {}, heard.listener());
        std::this_thread::sleep_for(std::chrono::milliseconds(i * 5));
        i % 2 == 0 ? live.close() : live.open(server.url, {}, {});
    }
    live.close();
    const auto count = heard.all.size();
    std::this_thread::sleep_for(100ms);
    CHECK(heard.all.size() == count);
}
#endif
