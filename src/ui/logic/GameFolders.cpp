#include "hurbex/ui/GameFolders.h"

#include <algorithm>

namespace hurbex {
namespace {

bool isSlash(char c) {
    return c == '\\' || c == '/';
}

// Lower case for the letters A-Z only: the other bytes (accents, in UTF-8) stay as they are.
char folded(char c) {
    if (c >= 'A' && c <= 'Z') {
        return static_cast<char>(c - 'A' + 'a');
    }
    return c == '/' ? '\\' : c;
}

} // namespace

std::string tidyFolder(std::string_view folder) {
    while (!folder.empty() && folder.front() == ' ') {
        folder.remove_prefix(1);
    }
    while (!folder.empty() && (folder.back() == ' ' || isSlash(folder.back()))) {
        folder.remove_suffix(1);
    }
    std::string tidy(folder);
    if (tidy.size() == 2 && tidy[1] == ':') {
        tidy += '\\'; // a drive: "D:\"
    }
    return tidy;
}

bool sameFolder(std::string_view a, std::string_view b) {
    const auto left = tidyFolder(a);
    const auto right = tidyFolder(b);
    return std::ranges::equal(left, right, [](char x, char y) { return folded(x) == folded(y); });
}

int addFolders(std::vector<std::string>& list, const std::vector<std::string>& added) {
    int count = 0;
    for (const auto& raw : added) {
        auto folder = tidyFolder(raw);
        if (folder.empty() ||
            std::ranges::any_of(list, [&folder](const std::string& f) { return sameFolder(f, folder); })) {
            continue;
        }
        list.push_back(std::move(folder));
        ++count;
    }
    return count;
}

std::vector<std::string> readFolders(std::string_view text) {
    std::vector<std::string> list;
    while (!text.empty()) {
        const auto end = text.find('\n');
        auto line = text.substr(0, end);
        text = end == std::string_view::npos ? std::string_view() : text.substr(end + 1);
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }
        if (!line.empty()) {
            list.emplace_back(line);
        }
    }
    return list;
}

std::string writeFolders(const std::vector<std::string>& list) {
    std::string text;
    for (const auto& folder : list) {
        if (!text.empty()) {
            text += '\n';
        }
        text += folder;
    }
    return text;
}

} // namespace hurbex
