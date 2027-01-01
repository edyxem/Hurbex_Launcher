#include "hurbex/update/WhatsNew.h"

#include <utility>

namespace hurbex {
namespace {

std::string_view trim(std::string_view text) {
    constexpr std::string_view kBlank = " \t\r";
    const auto first = text.find_first_not_of(kBlank);
    if (first == std::string_view::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(kBlank) - first + 1);
}

// Markdown -> plain text: `code`, **bold** and [text](address) keep only their text.
std::string plain(std::string_view text) {
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '`') {
            continue;
        }
        if (text.substr(i, 2) == "**") {
            ++i;
            continue;
        }
        if (text[i] == '[') {
            const auto middle = text.find("](", i);
            const auto end = middle == std::string_view::npos ? middle : text.find(')', middle);
            if (end != std::string_view::npos) {
                out += plain(text.substr(i + 1, middle - i - 1));
                i = end;
                continue;
            }
        }
        out += text[i];
    }
    return out;
}

// "1.0.3 — 2026-12-25" or "[1.0.3] - …" -> 1.0.3
std::optional<Version> headingVersion(std::string_view heading) {
    if (heading.starts_with('[')) {
        heading.remove_prefix(1);
    }
    return parseVersion(heading.substr(0, heading.find_first_of(" ]")));
}

} // namespace

bool isNewVersion(const std::optional<std::string>& lastSeen, const Version& current, bool knownPlayer) {
    const auto seen = lastSeen ? parseVersion(*lastSeen) : std::nullopt;
    // No version saved: a known player comes from 1.0.2 or before (the setting exists since 1.0.3).
    return seen ? *seen < current : knownPlayer;
}

std::vector<NoteLine> notesOf(std::string_view changelog, const Version& version) {
    std::vector<NoteLine> lines;
    bool wanted = false;   // inside the version asked for
    bool itemOpen = false; // the next line of text continues the last item
    while (!changelog.empty()) {
        const auto end = changelog.find('\n');
        const std::string_view line = trim(changelog.substr(0, end));
        changelog = end == std::string_view::npos ? std::string_view{} : changelog.substr(end + 1);

        if (line.starts_with("## ")) {
            wanted = headingVersion(trim(line.substr(3))) == version;
            itemOpen = false;
        } else if (!wanted) {
            continue;
        } else if (line.empty()) {
            itemOpen = false;
        } else if (line.starts_with("### ")) {
            lines.push_back({NoteLine::Kind::Section, plain(trim(line.substr(4)))});
            itemOpen = false;
        } else if (line.starts_with("- ")) {
            lines.push_back({NoteLine::Kind::Item, std::string(trim(line.substr(2)))});
            itemOpen = true;
        } else if (itemOpen) {
            lines.back().text += ' ';
            lines.back().text += line;
        } else { // a paragraph outside a list
            lines.push_back({NoteLine::Kind::Item, std::string(line)});
            itemOpen = true;
        }
    }
    for (NoteLine& line : lines) {
        if (line.kind == NoteLine::Kind::Item) {
            line.text = plain(line.text); // once whole: a mark may start on one line and end on the next
        }
    }
    return lines;
}

std::vector<NoteLine> newsOf(std::string_view changelog, const Version& version) {
    std::vector<NoteLine> news;
    bool correction = false; // inside a section of corrections
    for (NoteLine& line : notesOf(changelog, version)) {
        if (line.kind == NoteLine::Kind::Section) {
            correction = line.text.starts_with("Fixed") || line.text.starts_with("Corrigé");
        }
        if (!correction) {
            news.push_back(std::move(line));
        }
    }
    return news;
}

} // namespace hurbex
