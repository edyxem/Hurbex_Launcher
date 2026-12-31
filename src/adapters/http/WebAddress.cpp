#include "WebAddress.h"

#include "hurbex/core/Utf8Path.h"

namespace hurbex {
namespace {

std::wstring wide(const std::string& utf8) { return pathFromUtf8(utf8).wstring(); }

} // namespace

std::optional<WebAddress> webAddress(const std::string& address) {
    const std::wstring url = wide(address);
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = static_cast<DWORD>(-1);
    parts.dwUrlPathLength = static_cast<DWORD>(-1);
    parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (WinHttpCrackUrl(url.c_str(), 0, 0, &parts) == FALSE) {
        return std::nullopt;
    }
    WebAddress out{.host = std::wstring(parts.lpszHostName, parts.dwHostNameLength),
                   .path = std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength) +
                           std::wstring(parts.lpszExtraInfo, parts.dwExtraInfoLength),
                   .port = parts.nPort,
                   .secure = parts.nScheme == INTERNET_SCHEME_HTTPS};
    // HTTPS only, whoever asks: an http:// address would travel in clear and could be changed
    // on the way (a cover, an update). WinHTTP never follows a redirection from https to http.
#ifndef NDEBUG
    // Debug builds only: the trial servers (supabase/tests, server/), on this very PC.
    const bool trial = parts.nScheme == INTERNET_SCHEME_HTTP && out.host == L"127.0.0.1";
#else
    constexpr bool trial = false;
#endif
    if (!out.secure && !trial) {
        return std::nullopt;
    }
    return out;
}

std::wstring headerLines(const HttpHeaders& headers) {
    std::wstring lines;
    for (const auto& [name, value] : headers) {
        lines += wide(name) + L": " + wide(value) + L"\r\n";
    }
    return lines;
}

} // namespace hurbex
