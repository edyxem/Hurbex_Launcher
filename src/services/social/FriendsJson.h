#pragma once
// Writing and reading the JSON of the online friends (yyjson), for OnlineFriends.cpp only.

#include "hurbex/core/Session.h" // Clock

#include <yyjson.h>

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace hurbex::friends_json {

class Json {
public:
    Json() : doc_(yyjson_mut_doc_new(nullptr)), root_(yyjson_mut_obj(doc_)) { yyjson_mut_doc_set_root(doc_, root_); }
    ~Json() { yyjson_mut_doc_free(doc_); }
    Json(const Json&) = delete;
    Json& operator=(const Json&) = delete;

    Json& text(const char* key, const std::string& value) {
        yyjson_mut_obj_add_strncpy(doc_, root_, key, value.data(), value.size());
        return *this;
    }
    // An empty text is sent as null.
    Json& textOrNull(const char* key, const std::string& value) {
        if (value.empty()) {
            yyjson_mut_obj_add_null(doc_, root_, key);
            return *this;
        }
        return text(key, value);
    }
    Json& number(const char* key, std::int64_t value) {
        yyjson_mut_obj_add_sint(doc_, root_, key, value);
        return *this;
    }
    Json& yes(const char* key, bool value) {
        yyjson_mut_obj_add_bool(doc_, root_, key, value);
        return *this;
    }
    Json& texts(const char* key, const std::vector<std::string>& values) {
        yyjson_mut_val* list = yyjson_mut_obj_add_arr(doc_, root_, key);
        for (const auto& value : values) {
            yyjson_mut_arr_add_strncpy(doc_, list, value.data(), value.size());
        }
        return *this;
    }
    [[nodiscard]] std::string str() const {
        char* raw = yyjson_mut_write(doc_, 0, nullptr);
        std::string out = raw != nullptr ? raw : "{}";
        std::free(raw);
        return out;
    }

private:
    yyjson_mut_doc* doc_;
    yyjson_mut_val* root_;
};

struct FreeDoc {
    void operator()(yyjson_doc* doc) const { yyjson_doc_free(doc); }
};
using Doc = std::unique_ptr<yyjson_doc, FreeDoc>;

inline Doc parse(const std::string& json) { return Doc(yyjson_read(json.data(), json.size(), 0)); }

inline std::string textOf(yyjson_val* object, const char* key) {
    const char* text = yyjson_get_str(yyjson_obj_get(object, key));
    return text != nullptr ? text : "";
}
inline std::int64_t numberOf(yyjson_val* object, const char* key) { return yyjson_get_sint(yyjson_obj_get(object, key)); }

inline Clock::time_point timeOf(yyjson_val* object, const char* key) {
    return Clock::time_point(std::chrono::duration_cast<Clock::duration>(std::chrono::milliseconds(numberOf(object, key))));
}
inline std::int64_t millis(Clock::time_point at) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(at.time_since_epoch()).count();
}

template <typename Work>
void each(yyjson_val* object, const char* key, Work work) {
    yyjson_val* list = yyjson_obj_get(object, key);
    std::size_t i = 0, n = 0;
    yyjson_val* item = nullptr;
    yyjson_arr_foreach(list, i, n, item) { work(item); }
}

} // namespace hurbex::friends_json
