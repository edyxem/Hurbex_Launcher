#include "Outbox.h"

#include "FriendsJson.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace hurbex {
namespace {

using namespace friends_json;
using Step = Outbox::Message::Step;

constexpr std::size_t kTakenBack = 50; // keys kept: far more than what can be on its way at once

// One list per account: several people may use this PC.
std::string settingOf(const std::string& account) { return "friends.waiting." + account; }

// The same conversation: a friend and a group never have the same id, but nothing promises it.
bool together(const Outbox::Message& a, const Outbox::Message& b) { return a.group == b.group && a.with == b.with; }

} // namespace

void Outbox::open(const std::string& account) {
    account_ = account;
    messages_.clear();
    takenBack_.clear();
    saved_ = storage_ != nullptr ? storage_->setting(settingOf(account_)).value_or("") : std::string();
    const Doc doc = parse(saved_);
    yyjson_val* root = doc ? yyjson_doc_get_root(doc.get()) : nullptr;
    each(root, "taken_back", [this](yyjson_val* v) {
        if (const char* key = yyjson_get_str(v)) {
            takenBack_.emplace_back(key);
        }
    });
    each(root, "messages", [this](yyjson_val* v) {
        Message m{.id = --lastId_, .key = textOf(v, "key"), .with = textOf(v, "with"), .group = yyjson_get_bool(yyjson_obj_get(v, "group")),
                  .text = textOf(v, "text"), .at = timeOf(v, "at"), .late = true};
        if (!m.key.empty() && !m.with.empty() && !m.text.empty()) {
            messages_.push_back(std::move(m));
        }
    });
}

void Outbox::close() {
    account_.clear();
    messages_.clear();
    takenBack_.clear();
    saved_.clear();
}

void Outbox::forget() {
    messages_.clear();
    takenBack_.clear();
    save();
}

void Outbox::add(std::string key, std::string with, bool group, std::string text, Clock::time_point at, bool late) {
    messages_.push_back({.id = --lastId_, .key = std::move(key), .with = std::move(with), .group = group, .text = std::move(text), .at = at, .late = late});
    save();
}

std::vector<Outbox::Message> Outbox::next() {
    std::vector<Message> ready;
    for (auto m = messages_.begin(); m != messages_.end(); ++m) {
        const bool behind = std::any_of(messages_.begin(), m, [&](const Message& before) { return before.step != Step::Sent && together(before, *m); });
        if (m->step == Step::Waiting && !behind) {
            m->step = Step::Leaving;
            ready.push_back(*m);
        }
    }
    return ready;
}

bool Outbox::sent(const std::string& key) {
    Message* m = find(key);
    if (m == nullptr) {
        return false;
    }
    m->step = Step::Sent;
    save();
    return true;
}

bool Outbox::waits(const std::string& key) {
    Message* m = find(key);
    if (m == nullptr) {
        return false;
    }
    m->step = Step::Waiting;
    m->late = true;
    return true;
}

bool Outbox::drop(const std::string& key) {
    const bool was = std::erase_if(messages_, [&](const Message& m) { return m.key == key; }) > 0;
    if (was) {
        save();
    }
    return was;
}

bool Outbox::arrived(const std::string& key) {
    drop(key);
    return std::ranges::find(takenBack_, key) == takenBack_.end();
}

void Outbox::takeBack(std::int64_t id) {
    if (const auto m = std::ranges::find(messages_, id, &Message::id); m != messages_.end()) {
        takenBack_.push_back(m->key); // perhaps the server has it already
        if (takenBack_.size() > kTakenBack) {
            takenBack_.erase(takenBack_.begin());
        }
        messages_.erase(m);
        save();
    }
}

bool Outbox::late(const Message& message) const {
    return message.step != Step::Sent && std::ranges::any_of(messages_, [&](const Message& m) {
        return m.late && m.step != Step::Sent && m.id >= message.id && together(m, message); // ids go down: the older, the higher
    });
}

Outbox::Message* Outbox::find(const std::string& key) {
    const auto m = std::ranges::find(messages_, key, &Message::key);
    return m != messages_.end() ? &*m : nullptr;
}

void Outbox::save() {
    if (storage_ == nullptr || account_.empty()) {
        return;
    }
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    yyjson_mut_val* root = yyjson_mut_obj(doc);
    yyjson_mut_doc_set_root(doc, root);
    yyjson_mut_val* list = yyjson_mut_obj_add_arr(doc, root, "messages");
    yyjson_mut_val* taken = yyjson_mut_obj_add_arr(doc, root, "taken_back");
    for (const std::string& key : takenBack_) {
        yyjson_mut_arr_add_strncpy(doc, taken, key.data(), key.size());
    }
    bool any = !takenBack_.empty();
    for (const Message& m : messages_) {
        if (m.step == Step::Sent) {
            continue;
        }
        any = true;
        yyjson_mut_val* v = yyjson_mut_arr_add_obj(doc, list);
        yyjson_mut_obj_add_strncpy(doc, v, "key", m.key.data(), m.key.size());
        yyjson_mut_obj_add_strncpy(doc, v, "with", m.with.data(), m.with.size());
        yyjson_mut_obj_add_bool(doc, v, "group", m.group);
        yyjson_mut_obj_add_strncpy(doc, v, "text", m.text.data(), m.text.size());
        yyjson_mut_obj_add_sint(doc, v, "at", millis(m.at));
    }
    char* raw = any ? yyjson_mut_write(doc, 0, nullptr) : nullptr;
    std::string text = raw != nullptr ? raw : "";
    std::free(raw);
    yyjson_mut_doc_free(doc);
    if (text != saved_) {
        saved_ = std::move(text);
        storage_->setSetting(settingOf(account_), saved_);
    }
}

} // namespace hurbex
