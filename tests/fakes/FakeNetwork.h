#pragma once
// Fake network for the tests: answers from a table (address -> status and body), at once,
// and remembers every request.

#include "hurbex/core/ports/INetwork.h"

#include <map>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace hurbex::test {

class FakeNetwork final : public INetwork {
public:
    std::map<std::string, HttpResponse> answers; // by exact address; missing = status 0 (no network)
    std::vector<std::string> asked;
    std::vector<HttpHeaders> headersSent;
    std::vector<std::string> bodies; // of the POST and PUT requests

    // hold = true: requests wait in `waiting` until answerNext() answers them, one at a time and
    // in order, like the real network thread (two quick clicks, a window closed meanwhile).
    bool hold = false;
    std::vector<std::pair<std::string, std::function<void(HttpResponse)>>> waiting;

    void get(const std::string& url, const HttpHeaders& headers, std::function<void(HttpResponse)> onDone) override {
        asked.push_back(url);
        headersSent.push_back(headers);
        if (hold) {
            waiting.emplace_back(url, std::move(onDone));
            return;
        }
        const auto it = answers.find(url);
        onDone(it != answers.end() ? it->second : HttpResponse{});
    }
    // Answers the oldest waiting request; false when none waits.
    bool answerNext() {
        if (waiting.empty()) {
            return false;
        }
        auto [url, onDone] = std::move(waiting.front());
        waiting.erase(waiting.begin());
        const auto it = answers.find(url);
        onDone(it != answers.end() ? it->second : HttpResponse{});
        return true;
    }
    void post(const std::string& url, const HttpHeaders& headers, const std::string& body,
              std::function<void(HttpResponse)> onDone) override {
        bodies.push_back(body);
        get(url, headers, std::move(onDone));
    }
    void put(const std::string& url, const HttpHeaders& headers, const std::string& body,
             std::function<void(HttpResponse)> onDone) override {
        post(url, headers, body, std::move(onDone));
    }
    [[nodiscard]] bool isOnline() const override { return true; }
};

} // namespace hurbex::test
