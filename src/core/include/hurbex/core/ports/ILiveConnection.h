#pragma once
// Port "live connection": a connection to the server that stays open, through which the server
// speaks first (WebSocket). Implemented by src/adapters/http (WinHttpLive).
// Hurbex only listens; what it has to say goes through INetwork.

#include "hurbex/core/ports/INetwork.h"

#include <functional>
#include <string>

namespace hurbex {

// Called on a network thread: bring the work back to the UI thread.
struct LiveListener {
    std::function<void()> opened;
    std::function<void(std::string text)> heard;
    // Refused, cut, or closed by the server; not after close(). `why`: the HTTP status of a refusal
    // (401, 429…), the code the server closed with (1000 and more), 0 = no network.
    std::function<void(int why)> ended;
};

class ILiveConnection {
public:
    virtual ~ILiveConnection() = default;

    // Opens the connection (https://…), at once and without waiting. One at a time: the one before
    // is closed.
    virtual void open(const std::string& url, const HttpHeaders& headers, LiveListener listener) = 0;
    // Says goodbye to the server. Once it returns, the listener is not called any more.
    virtual void close() = 0;
};

} // namespace hurbex
