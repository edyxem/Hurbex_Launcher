#pragma once
// Port « réseau » : requêtes HTTP asynchrones. Implémenté par src/adapters/http (WinHTTP).
// L'interface n'attend jamais le réseau : la réponse arrive dans un rappel.

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace hurbex {

struct HttpResponse {
    int status = 0;     // 0 = pas de réseau
    std::string body;
};

using HttpHeaders = std::vector<std::pair<std::string, std::string>>;

class INetwork {
public:
    virtual ~INetwork() = default;

    virtual void get(const std::string& url, const HttpHeaders& headers,
                     std::function<void(HttpResponse)> onDone) = 0;

    virtual void post(const std::string& url, const HttpHeaders& headers, const std::string& body,
                      std::function<void(HttpResponse)> onDone) = 0;

    virtual void put(const std::string& url, const HttpHeaders& headers, const std::string& body,
                     std::function<void(HttpResponse)> onDone) = 0;

    [[nodiscard]] virtual bool isOnline() const = 0;
};

} // namespace hurbex
