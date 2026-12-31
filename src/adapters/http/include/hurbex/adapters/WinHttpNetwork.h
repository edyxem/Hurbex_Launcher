#pragma once
// Network through WinHTTP (the TLS of Windows, nothing to ship). Implements INetwork.
// Requests run one after the other on a dedicated thread: the UI never waits for the network.
// The callback is called ON THAT THREAD: the caller brings the result back to the UI thread
// (UiDispatcher).

#include "hurbex/core/ports/INetwork.h"

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace hurbex {

class WinHttpNetwork final : public INetwork {
public:
    WinHttpNetwork();
    ~WinHttpNetwork() override; // stop()
    WinHttpNetwork(const WinHttpNetwork&) = delete;
    WinHttpNetwork& operator=(const WinHttpNetwork&) = delete;

    void get(const std::string& url, const HttpHeaders& headers, std::function<void(HttpResponse)> onDone) override;
    void post(const std::string& url, const HttpHeaders& headers, const std::string& body,
              std::function<void(HttpResponse)> onDone) override;
    void put(const std::string& url, const HttpHeaders& headers, const std::string& body,
             std::function<void(HttpResponse)> onDone) override;
    // Hurbex closes: waits for the request in progress, drops the others and calls nobody any more.
    // Called before anything the callbacks use goes away.
    void stop();
    // Always true: a request without network simply answers status 0.
    [[nodiscard]] bool isOnline() const override { return true; }

    // Answers bigger than this are cut off (status 0): a cover is far smaller.
    static constexpr std::size_t kMaxBody = 16U * 1024U * 1024U;

private:
    struct Request {
        std::wstring verb;
        std::string url;
        HttpHeaders headers;
        std::string body;
        std::function<void(HttpResponse)> onDone;
    };
    void enqueue(Request request);
    void run(std::stop_token stop);
    HttpResponse send(const Request& request) const;

    void* session_ = nullptr; // HINTERNET
    std::mutex mutex_;
    std::condition_variable_any wake_;
    std::deque<Request> queue_;
    std::jthread worker_; // last: started after everything it uses
};

} // namespace hurbex
