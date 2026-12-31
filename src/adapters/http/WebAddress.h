#pragma once
// Reads an address (https://host/path) and decides whether Hurbex may go there: HTTPS only.
// Shared by the requests (WinHttpNetwork) and the live connection (WinHttpLive).

#include "hurbex/core/ports/INetwork.h"

#include <windows.h>
#include <winhttp.h>

#include <optional>
#include <string>

namespace hurbex {

struct WebAddress {
    std::wstring host, path;
    INTERNET_PORT port = 0;
    bool secure = true;
};

[[nodiscard]] std::optional<WebAddress> webAddress(const std::string& url); // nothing: not allowed
[[nodiscard]] std::wstring headerLines(const HttpHeaders& headers);

} // namespace hurbex
