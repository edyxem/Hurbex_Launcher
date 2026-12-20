#include "hurbex/library/CoverLooks.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <fstream>

namespace hurbex {
namespace {

bool plainName(std::string_view name) {
    return name.find_first_of("/\\:") == std::string_view::npos && name != "." && name != "..";
}

} // namespace

std::string looksToText(const std::vector<CoverLook>& looks) {
    std::string text;
    for (const auto& look : looks) {
        text += std::format("{}|{}|{}|{}\n", look.key, look.source, look.coverFile, look.backdropFile);
    }
    return text;
}

std::vector<CoverLook> looksFromText(std::string_view text) {
    std::vector<CoverLook> looks;
    while (!text.empty()) {
        const auto end = text.find('\n');
        std::string_view line = text.substr(0, end);
        text = end == std::string_view::npos ? std::string_view() : text.substr(end + 1);

        std::array<std::string, 4> part;
        std::size_t count = 0;
        for (;;) {
            const auto bar = line.find('|');
            if (count < part.size()) {
                part[count] = std::string(line.substr(0, bar));
            }
            ++count;
            if (bar == std::string_view::npos) {
                break;
            }
            line = line.substr(bar + 1);
        }
        if (count == part.size() && !part[0].empty() && !part[2].empty() && plainName(part[2]) && plainName(part[3])) {
            looks.push_back({part[0], part[1], part[2], part[3]});
        }
    }
    return looks;
}

std::vector<CoverLook> putLookFirst(std::vector<CoverLook>& looks, CoverLook look) {
    std::vector<CoverLook> left;
    const auto same = std::ranges::find(looks, look.key, &CoverLook::key);
    if (same != looks.end()) {
        if (*same != look) {
            left.push_back(*same);
        }
        looks.erase(same);
    }
    looks.insert(looks.begin(), std::move(look));
    while (looks.size() > kMaxLooks) {
        left.push_back(std::move(looks.back()));
        looks.pop_back();
    }
    return left;
}

std::string coverKeyOf(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return {};
    }
    std::uint64_t hash = 14695981039346656037ULL;
    std::array<char, 16384> block{};
    while (in.read(block.data(), static_cast<std::streamsize>(block.size())) || in.gcount() > 0) {
        for (std::streamsize i = 0; i < in.gcount(); ++i) {
            hash ^= static_cast<unsigned char>(block[static_cast<std::size_t>(i)]);
            hash *= 1099511628211ULL;
        }
    }
    return std::format("{:016x}", hash);
}

} // namespace hurbex
