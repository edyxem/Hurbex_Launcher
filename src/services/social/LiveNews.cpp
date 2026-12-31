#include "hurbex/social/LiveNews.h"

#include <yyjson.h>

#include <algorithm>
#include <random>
#include <string_view>
#include <utility>

namespace hurbex {
namespace {

using std::chrono::seconds;

constexpr seconds kFirstRetry{4}, kLongestRetry{600}; // 4 s: back before the friends see us offline (server/src/live/Hub.ts)
constexpr seconds kSolid{60};                         // a connection that lasted this long was a good one

// Refused (signed out, too fast…) or put out by the server: insisting would change nothing.
bool refused(int why) {
    constexpr int kUnexpected = 1008, kTooManyOfUs = 4000; // server/src/live/Hub.ts
    return (why >= 400 && why < 500) || why == kUnexpected || why == kTooManyOfUs;
}

double anyChance() {
    static std::mt19937 random{std::random_device{}()};
    return std::uniform_real_distribution<double>(0.0, 1.0)(random);
}

} // namespace

LiveNews::LiveNews(ILiveConnection& connection, AccountService& accounts, LiveNewsConfig config)
    : connection_(connection), accounts_(accounts), config_(std::move(config)) {
    if (!config_.chance) {
        config_.chance = anyChance;
    }
}

LiveNews::~LiveNews() { stop(); }

void LiveNews::follow(bool wanted) {
    const auto who = accounts_.account();
    if (!wanted || !who || config_.serverUrl.empty()) {
        stop();
        return;
    }
    if (who->userId != account_) {
        stop();
        account_ = who->userId;
    }
    if (state_ == State::Off) {
        open();
    }
}

void LiveNews::retry() {
    if (state_ == State::Waiting) {
        open();
    }
}

void LiveNews::stop() {
    if (state_ == State::Opening || state_ == State::Open) {
        connection_.close();
    }
    state_ = State::Off;
    current_.reset();
    account_.clear();
    failures_ = 0;
}

std::function<void(std::function<void()>)> LiveNews::back() const {
    return [onUi = config_.onUi, mine = std::weak_ptr<int>(current_)](std::function<void()> work) {
        onUi([mine, work = std::move(work)] {
            if (!mine.expired()) {
                work();
            }
        });
    };
}

void LiveNews::open() {
    state_ = State::Opening;
    current_ = std::make_shared<int>(0);
    accounts_.withToken([this, back = back()](const std::string& token, AccountError) {
        back([this, token, back] {
            if (token.empty()) {
                ended(0);
                return;
            }
            connection_.open(config_.serverUrl + "/v1/live", {{"Authorization", "Bearer " + token}},
                             {.opened = [this, back] {
                                  back([this] {
                                      state_ = State::Open;
                                      openedAt_ = config_.now();
                                      config_.changed(); // what happened before we were listening
                                  });
                              },
                              .heard = [this, back](const std::string& text) { back([this, text] { heard(text); }); },
                              .ended = [this, back](int why) { back([this, why] { ended(why); }); }});
        });
    });
}

void LiveNews::heard(const std::string& text) {
    const std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> doc(yyjson_read(text.data(), text.size(), 0), yyjson_doc_free);
    const char* type = doc ? yyjson_get_str(yyjson_obj_get(yyjson_doc_get_root(doc.get()), "type")) : nullptr;
    if (type != nullptr && std::string_view(type) == "changed") { // another word: for a later version of Hurbex
        config_.changed();
    }
}

void LiveNews::ended(int why) {
    if (state_ == State::Open && config_.now() - openedAt_ >= kSolid) {
        failures_ = 0;
    }
    state_ = State::Waiting;
    current_.reset();
    const seconds base = refused(why) ? kLongestRetry : std::min(kFirstRetry * (1 << std::min(failures_++, 8)), kLongestRetry);
    // Up to half more: when the server comes back, everybody does not arrive together.
    config_.wakeAfter(base + seconds(static_cast<int>(static_cast<double>(base.count()) * config_.chance() / 2.0)));
}

} // namespace hurbex
