#include "hurbex/adapters/WinHttpLive.h"

#include "WebAddress.h"

#include <array>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

namespace hurbex {

// WinHTTP works in its "asynchronous" way here: each call returns at once, and Windows calls
// onStatus() when it is done, on a thread of its own. The steps follow each other from there:
//   send the request -> receive the answer (101) -> become a WebSocket -> receive, receive…
//
// Life of a Link: Windows may still call back a little after a handle was closed. The Link keeps
// itself alive (self_) until Windows said that its last handle is gone.
// The lock is held while the listener is called: once close() returns, it is called no more.
// Handles are closed without the lock: closing may itself call onStatus().
class WinHttpLive::Link {
public:
    explicit Link(LiveListener listener) : listener_(std::move(listener)) {}
    ~Link() {
        for (HINTERNET h : {connection_, session_}) {
            if (h != nullptr) {
                WinHttpCloseHandle(h);
            }
        }
    }
    Link(const Link&) = delete;
    Link& operator=(const Link&) = delete;

    void start(const std::shared_ptr<Link>& self, const std::string& url, const HttpHeaders& headers) {
        std::vector<HINTERNET> doomed;
        {
            std::scoped_lock lock(mutex_);
            if (over_) {
                return; // closed before it began
            }
            self_ = self;
            if (!begin(url, headers)) {
                end(0);
            }
            doomed = takeDoomed();
        }
        closeAll(doomed);
    }

    void goodbye() {
        std::vector<HINTERNET> doomed;
        {
            std::scoped_lock lock(mutex_);
            if (over_) {
                return;
            }
            over_ = true;
            listener_ = {};
            // The handle goes away once the goodbye left (onStatus).
            leaving_ = socket_ != nullptr &&
                       WinHttpWebSocketShutdown(socket_, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, nullptr, 0) == NO_ERROR;
            doomed = takeDoomed();
        }
        closeAll(doomed);
    }

    // Waits until Windows has finished with it.
    void waitGone(std::chrono::milliseconds longest) {
        std::unique_lock lock(mutex_);
        gone_.wait_for(lock, longest, [this] { return !self_; });
    }

private:
    bool begin(const std::string& url, const HttpHeaders& headers) {
        const auto address = webAddress(url);
        if (!address) {
            return false;
        }
        session_ = WinHttpOpen(L"Hurbex/0.1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS,
                               WINHTTP_FLAG_ASYNC);
        if (session_ == nullptr) {
            return false;
        }
        WinHttpSetTimeouts(session_, 5000, 5000, 10000, 15000);
        connection_ = WinHttpConnect(session_, address->host.c_str(), address->port, 0);
        if (connection_ == nullptr) {
            return false;
        }
        HINTERNET request = WinHttpOpenRequest(connection_, L"GET", address->path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                               WINHTTP_DEFAULT_ACCEPT_TYPES, address->secure ? WINHTTP_FLAG_SECURE : 0);
        if (request == nullptr) {
            return false;
        }
        DWORD_PTR context = reinterpret_cast<DWORD_PTR>(this);
        if (WinHttpSetOption(request, WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof(context)) == FALSE ||
            WinHttpSetStatusCallback(request, &Link::onStatus, WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS | WINHTTP_CALLBACK_FLAG_HANDLES, 0) ==
                WINHTTP_INVALID_STATUS_CALLBACK) {
            WinHttpCloseHandle(request); // Windows does not know us yet: nobody will be told
            return false;
        }
        request_ = request;
        ++handles_;
        // Never sent to another address than the one asked: the token of the player is in the headers.
        DWORD never = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        WinHttpSetOption(request_, WINHTTP_OPTION_REDIRECT_POLICY, &never, sizeof(never));
        const std::wstring lines = headerLines(headers);
        return WinHttpSetOption(request_, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0) != FALSE &&
               (lines.empty() || WinHttpAddRequestHeaders(request_, lines.c_str(), static_cast<DWORD>(-1), WINHTTP_ADDREQ_FLAG_ADD) != FALSE) &&
               WinHttpSendRequest(request_, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, context) != FALSE;
    }

    static void CALLBACK onStatus(HINTERNET handle, DWORD_PTR context, DWORD status, LPVOID info, DWORD) {
        auto* link = reinterpret_cast<Link*>(context);
        if (link == nullptr) {
            return;
        }
        std::shared_ptr<Link> last; // the Link may die at the end of this function, not before
        std::vector<HINTERNET> doomed;
        {
            std::scoped_lock lock(link->mutex_);
            if (status == WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING) {
                if (--link->handles_ == 0) {
                    last = std::move(link->self_);
                    link->self_.reset();
                    link->gone_.notify_all();
                }
            } else {
                link->next(handle, status, info);
                doomed = link->takeDoomed();
            }
        }
        closeAll(doomed);
    }

    void next(HINTERNET handle, DWORD status, const void* info) {
        if (over_) {
            // The goodbye left, or nothing can leave any more.
            leaving_ = leaving_ && status != WINHTTP_CALLBACK_STATUS_SHUTDOWN_COMPLETE && status != WINHTTP_CALLBACK_STATUS_REQUEST_ERROR;
            return;
        }
        switch (status) {
        case WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE:
            if (WinHttpReceiveResponse(request_, nullptr) == FALSE) {
                end(0);
            }
            break;
        case WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE:
            upgrade();
            break;
        case WINHTTP_CALLBACK_STATUS_READ_COMPLETE:
            if (handle == socket_) {
                read(*static_cast<const WINHTTP_WEB_SOCKET_STATUS*>(info));
            }
            break;
        case WINHTTP_CALLBACK_STATUS_REQUEST_ERROR:
            end(0);
            break;
        default:
            break;
        }
    }

    void upgrade() {
        DWORD status = 0;
        DWORD size = sizeof(status);
        WinHttpQueryHeaders(request_, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size,
                            WINHTTP_NO_HEADER_INDEX);
        if (status != HTTP_STATUS_SWITCH_PROTOCOLS) {
            end(static_cast<int>(status));
            return;
        }
        socket_ = WinHttpWebSocketCompleteUpgrade(request_, reinterpret_cast<DWORD_PTR>(this));
        if (socket_ == nullptr) {
            end(0);
            return;
        }
        ++handles_;
        DWORD forever = 0; // the server may say nothing for hours
        WinHttpSetOption(socket_, WINHTTP_OPTION_RECEIVE_TIMEOUT, &forever, sizeof(forever));
        if (listener_.opened) {
            listener_.opened();
        }
        receive();
    }

    void receive() {
        if (!over_ && WinHttpWebSocketReceive(socket_, buffer_.data(), static_cast<DWORD>(buffer_.size()), nullptr, nullptr) != NO_ERROR) {
            end(0);
        }
    }

    void read(const WINHTTP_WEB_SOCKET_STATUS& what) {
        if (what.eBufferType == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) {
            USHORT code = 0;
            DWORD size = 0;
            const bool known = WinHttpWebSocketQueryCloseStatus(socket_, &code, nullptr, 0, &size) == NO_ERROR ||
                               code != 0; // the code is given even when the reason does not fit
            end(known ? code : 0);
            return;
        }
        text_.append(buffer_.data(), what.dwBytesTransferred);
        if (text_.size() > kLongestText) {
            end(0);
            return;
        }
        if (what.eBufferType == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE) { // whole, not a piece of it
            if (listener_.heard) {
                listener_.heard(std::exchange(text_, {}));
            }
        } else if (what.eBufferType == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE) {
            text_.clear(); // not for us
        }
        receive();
    }

    void end(int why) {
        if (std::exchange(over_, true)) {
            return;
        }
        if (listener_.ended) {
            listener_.ended(why);
        }
        listener_ = {};
    }

    // With the lock: the handles to close once it is released.
    std::vector<HINTERNET> takeDoomed() {
        std::vector<HINTERNET> doomed;
        if (over_ && !leaving_) {
            for (HINTERNET* h : {&socket_, &request_}) {
                if (*h != nullptr) {
                    doomed.push_back(std::exchange(*h, nullptr));
                }
            }
            if (doomed.empty() && handles_ == 0) {
                self_.reset(); // Windows never knew it: start() still holds it
                gone_.notify_all();
            }
        }
        return doomed;
    }
    static void closeAll(const std::vector<HINTERNET>& handles) {
        for (HINTERNET h : handles) {
            WinHttpCloseHandle(h);
        }
    }

    std::recursive_mutex mutex_; // Windows may call back from inside one of our calls
    std::condition_variable_any gone_;
    LiveListener listener_;
    std::shared_ptr<Link> self_;
    HINTERNET session_ = nullptr, connection_ = nullptr, request_ = nullptr, socket_ = nullptr;
    int handles_ = 0;      // those Windows will say are gone
    bool over_ = false;    // ended or closed: the listener is not called any more
    bool leaving_ = false; // the goodbye is on its way
    std::array<char, 1024> buffer_{};
    std::string text_;
};

WinHttpLive::WinHttpLive() = default;

WinHttpLive::~WinHttpLive() {
    close();
    if (link_) {
        link_->waitGone(std::chrono::milliseconds(300));
    }
}

void WinHttpLive::open(const std::string& url, const HttpHeaders& headers, LiveListener listener) {
    close();
    link_ = std::make_shared<Link>(std::move(listener));
    starter_ = std::jthread([link = link_, url, headers] { link->start(link, url, headers); });
}

void WinHttpLive::close() {
    if (link_) {
        link_->goodbye();
    }
    if (starter_.joinable()) {
        starter_.join();
    }
}

} // namespace hurbex
