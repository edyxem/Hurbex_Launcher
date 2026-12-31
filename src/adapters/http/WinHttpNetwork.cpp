#include "hurbex/adapters/WinHttpNetwork.h"

#include "hurbex/core/Utf8Path.h"

#include <windows.h>
#include <winhttp.h>

#include <string>

namespace hurbex {
namespace {

std::wstring wide(const std::string& utf8) { return pathFromUtf8(utf8).wstring(); }

// Closes a WinHTTP handle at the end of a scope.
class Handle {
public:
    explicit Handle(HINTERNET h) : h_(h) {}
    ~Handle() {
        if (h_ != nullptr) {
            WinHttpCloseHandle(h_);
        }
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    [[nodiscard]] HINTERNET get() const { return h_; }
    explicit operator bool() const { return h_ != nullptr; }

private:
    HINTERNET h_;
};

} // namespace

WinHttpNetwork::WinHttpNetwork() : worker_([this](std::stop_token stop) { run(stop); }) {}

WinHttpNetwork::~WinHttpNetwork() {
    stop();
    if (session_ != nullptr) {
        WinHttpCloseHandle(static_cast<HINTERNET>(session_));
    }
}

void WinHttpNetwork::stop() {
    worker_.request_stop();
    wake_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
}

void WinHttpNetwork::get(const std::string& url, const HttpHeaders& headers, std::function<void(HttpResponse)> onDone) {
    enqueue(Request{L"GET", url, headers, {}, std::move(onDone)});
}

void WinHttpNetwork::post(const std::string& url, const HttpHeaders& headers, const std::string& body,
                          std::function<void(HttpResponse)> onDone) {
    enqueue(Request{L"POST", url, headers, body, std::move(onDone)});
}

void WinHttpNetwork::put(const std::string& url, const HttpHeaders& headers, const std::string& body,
                         std::function<void(HttpResponse)> onDone) {
    enqueue(Request{L"PUT", url, headers, body, std::move(onDone)});
}

void WinHttpNetwork::enqueue(Request request) {
    {
        std::scoped_lock lock(mutex_);
        queue_.push_back(std::move(request));
    }
    wake_.notify_one();
}

void WinHttpNetwork::run(std::stop_token stop) {
    // Opened here and not in the constructor: Windows takes 80 ms, and the window would wait.
    session_ = WinHttpOpen(L"Hurbex/0.1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (session_ != nullptr) {
        // Resolve, connect, send, receive: never more than a few seconds each.
        WinHttpSetTimeouts(static_cast<HINTERNET>(session_), 5000, 5000, 10000, 15000);
    }
    while (!stop.stop_requested()) {
        Request request;
        {
            std::unique_lock lock(mutex_);
            if (!wake_.wait(lock, stop, [this] { return !queue_.empty(); })) {
                return; // stopped
            }
            request = std::move(queue_.front());
            queue_.pop_front();
        }
        HttpResponse response = send(request);
        if (request.onDone && !stop.stop_requested()) {
            try {
                request.onDone(std::move(response));
            } catch (...) {
                // The answer could not be kept (a database error): this request is lost, the
                // network thread goes on (an exception here would close Hurbex).
            }
        }
    }
}

HttpResponse WinHttpNetwork::send(const Request& request) const {
    if (session_ == nullptr) {
        return {};
    }
    const std::wstring url = wide(request.url);
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = static_cast<DWORD>(-1);
    parts.dwUrlPathLength = static_cast<DWORD>(-1);
    parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (WinHttpCrackUrl(url.c_str(), 0, 0, &parts) == FALSE) {
        return {};
    }
    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    const std::wstring path = std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength) +
                              std::wstring(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    // HTTPS only, whoever asks: an http:// address would travel in clear and could be changed
    // on the way (a cover, an update). WinHTTP never follows a redirection from https to http.
    const bool secure = parts.nScheme == INTERNET_SCHEME_HTTPS;
#ifndef NDEBUG
    // Debug builds only: the trial server of supabase/tests, on this very PC.
    const bool trial = parts.nScheme == INTERNET_SCHEME_HTTP && host == L"127.0.0.1";
#else
    constexpr bool trial = false;
#endif
    if (!secure && !trial) {
        return {};
    }

    const Handle connection(WinHttpConnect(static_cast<HINTERNET>(session_), host.c_str(), parts.nPort, 0));
    if (!connection) {
        return {};
    }
    const Handle req(WinHttpOpenRequest(connection.get(), request.verb.c_str(), path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                        WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0));
    if (!req) {
        return {};
    }
    std::wstring headers;
    for (const auto& [name, value] : request.headers) {
        headers += wide(name) + L": " + wide(value) + L"\r\n";
    }
    void* body = request.body.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char*>(request.body.data());
    const auto size = static_cast<DWORD>(request.body.size());
    if (WinHttpSendRequest(req.get(), headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : headers.c_str(),
                           headers.empty() ? 0 : static_cast<DWORD>(-1), body, size, size, 0) == FALSE ||
        WinHttpReceiveResponse(req.get(), nullptr) == FALSE) {
        return {};
    }
    DWORD status = 0;
    DWORD statusSize = sizeof(status);
    WinHttpQueryHeaders(req.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                        &status, &statusSize, WINHTTP_NO_HEADER_INDEX);
    HttpResponse response;
    response.status = static_cast<int>(status);
    for (;;) {
        DWORD available = 0;
        if (WinHttpQueryDataAvailable(req.get(), &available) == FALSE) {
            return {};
        }
        if (available == 0) {
            break;
        }
        if (response.body.size() + available > kMaxBody) {
            return {}; // far too big for what Hurbex asks
        }
        const std::size_t old = response.body.size();
        response.body.resize(old + available);
        DWORD read = 0;
        if (WinHttpReadData(req.get(), response.body.data() + old, available, &read) == FALSE) {
            return {};
        }
        response.body.resize(old + read);
    }
    return response;
}

} // namespace hurbex
