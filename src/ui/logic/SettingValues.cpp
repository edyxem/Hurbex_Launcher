#include "hurbex/ui/SettingValues.h"

#include <algorithm>
#include <charconv>

namespace hurbex::settings {

bool readSwitch(const std::optional<std::string>& value, bool fallback) {
    if (!value) {
        return fallback;
    }
    if (*value == "on" || *value == "1" || *value == "true") {
        return true;
    }
    if (*value == "off" || *value == "0" || *value == "false") {
        return false;
    }
    return fallback;
}

std::string writeSwitch(bool on) { return on ? "on" : "off"; }

bool validWallpaperId(std::string_view id) {
    if (id.empty() || id.size() > 24) {
        return false;
    }
    for (const char c : id) {
        if (c < '0' || c > '9') {
            return false;
        }
    }
    return true;
}

int readVolume(const std::optional<std::string>& value) {
    if (!value) {
        return 50;
    }
    int volume = 0;
    const auto [end, error] = std::from_chars(value->data(), value->data() + value->size(), volume);
    if (error != std::errc{} || end != value->data() + value->size()) {
        return 50;
    }
    return std::clamp(volume, 0, 100);
}

std::string readLanguage(const std::optional<std::string>& value, std::string_view fallback) {
    if (value && (*value == "fr" || *value == "en")) {
        return *value;
    }
    return std::string(fallback);
}

} // namespace hurbex::settings
