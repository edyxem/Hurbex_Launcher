#include "StartOptions.h"

#include <algorithm>
#include <charconv>
#include <cstdlib>

namespace hurbex {
namespace {

// Does the command line hold exactly this word ("--demo")?
bool hasArgument(std::string_view commandLine, std::string_view argument) {
    constexpr std::string_view kSpaces = " \t";
    while (!commandLine.empty()) {
        const auto start = commandLine.find_first_not_of(kSpaces);
        if (start == std::string_view::npos) {
            break;
        }
        commandLine.remove_prefix(start);
        const auto end = commandLine.find_first_of(kSpaces);
        if (commandLine.substr(0, end) == argument) {
            return true;
        }
        commandLine.remove_prefix(end == std::string_view::npos ? commandLine.size() : end);
    }
    return false;
}

// Value of an argument written "--name=value" (no spaces in the value), if present.
std::optional<std::string> argumentValue(std::string_view commandLine, std::string_view prefix) {
    const auto start = commandLine.find(prefix);
    if (start == std::string_view::npos) {
        return std::nullopt;
    }
    auto value = commandLine.substr(start + prefix.size());
    value = value.substr(0, value.find_first_of(" 	"));
    if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
        value = value.substr(1, value.size() - 2);
    }
    return std::string(value);
}

} // namespace

StartOptions readStartOptions(std::string_view arguments) {
    StartOptions options;
    // What follows "--link" is a text, not options.
    if (const auto at = arguments.find("--link "); at != std::string_view::npos) {
        options.openedLink = arguments.substr(at + 7, 500);
        arguments = arguments.substr(0, at);
    }
#ifndef NDEBUG
    options.trialFolder = argumentValue(arguments, "--try-folder=").value_or("");
    options.trialServer = argumentValue(arguments, "--try-online=").value_or("");
    options.trialLive = argumentValue(arguments, "--try-live=").value_or("");
#endif
    options.bench = hasArgument(arguments, "--bench");
    options.mode =
        hasArgument(arguments, "--showcase") && (options.bench || !hasArgument(arguments, "--demo"))
            ? LibraryMode::Showcase
        : options.bench || hasArgument(arguments, "--demo") ? LibraryMode::Demo
                                                            : LibraryMode::Real;
    options.windowed = hasArgument(arguments, "--windowed");
    options.previewUpdate =
        options.mode == LibraryMode::Demo && !options.bench && hasArgument(arguments, "--preview-update");
    if (const auto count = argumentValue(arguments, "--friends=")) {
        std::size_t total = 0;
        std::from_chars(count->data(), count->data() + count->size(), total);
        options.demoFriends = std::min<std::size_t>(total, 1000);
    }
    options.benchView = argumentValue(arguments, "--view=").value_or("");
    options.benchOut = argumentValue(arguments, "--bench-out=");
    options.benchShort = hasArgument(arguments, "--bench-short");
    if (const auto seconds = argumentValue(arguments, "--bench-asleep=")) {
        options.benchAsleep = std::atoi(seconds->c_str());
    }
    return options;
}

} // namespace hurbex
