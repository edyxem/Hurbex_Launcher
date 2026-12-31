#pragma once
// Live connection through WinHTTP, which speaks WebSocket by itself. Implements ILiveConnection.
// No thread of its own waits for the server: Windows calls Hurbex when something comes (0 % CPU).
// Every 30 s Windows checks by itself that the connection still lives.

#include "hurbex/core/ports/ILiveConnection.h"

#include <memory>
#include <thread>

namespace hurbex {

class WinHttpLive final : public ILiveConnection {
public:
    WinHttpLive();
    ~WinHttpLive() override; // close(), and a moment for the goodbye to leave
    WinHttpLive(const WinHttpLive&) = delete;
    WinHttpLive& operator=(const WinHttpLive&) = delete;

    void open(const std::string& url, const HttpHeaders& headers, LiveListener listener) override;
    void close() override;

    // The server only sends a few words: a longer text ends the connection.
    static constexpr std::size_t kLongestText = 16U * 1024U;

private:
    class Link; // one connection, from its opening to its end
    std::shared_ptr<Link> link_;
    std::jthread starter_; // opening WinHTTP takes 80 ms: not on the UI thread
};

} // namespace hurbex
