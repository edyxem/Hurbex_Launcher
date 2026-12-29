#include "hurbex/journal/Journal.h"

#include <chrono>
#include <ctime>
#include <format>
#include <fstream>
#include <utility>

namespace fs = std::filesystem;

namespace hurbex {
namespace {

// Local time, by hand: see the note on std::format and the time zones in SaveService.cpp.
std::string stamp() {
    const std::time_t t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    return std::format("{:04}-{:02}-{:02} {:02}:{:02}:{:02}", local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                       local.tm_hour, local.tm_min, local.tm_sec);
}

} // namespace

Journal::Journal(fs::path file, std::uintmax_t maxBytes)
    : file_(std::move(file)), maxBytes_(maxBytes), worker_([this](const std::stop_token& stop) { run(stop); }) {}

void Journal::write(std::string_view what, std::string_view details) {
    std::string line = std::format("{}  {}{}{}", stamp(), what, details.empty() ? "" : "  ", details);
    for (char& c : line) {
        if (c == '\n' || c == '\r') {
            c = ' '; // one thing = one line, whatever the details hold
        }
    }
    {
        std::scoped_lock lock(mutex_);
        waiting_.push_back(std::move(line));
    }
    wake_.notify_one();
}

std::string Journal::lastThing(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    std::string line;
    std::string last;
    while (std::getline(in, line)) { // kMaxBytes at most
        last.swap(line);
    }
    constexpr std::size_t kStamp = 21; // "2026-12-29 14:03:12  "
    if (last.size() <= kStamp) {
        return {};
    }
    return last.substr(kStamp, last.find(' ', kStamp) - kStamp);
}

void Journal::run(const std::stop_token& stop) {
    for (;;) {
        std::vector<std::string> lines;
        {
            std::unique_lock lock(mutex_);
            wake_.wait(lock, stop, [this] { return !waiting_.empty(); });
            lines.swap(waiting_);
        }
        if (lines.empty()) {
            return; // stopped, and nothing left to write
        }
        append(lines);
    }
}

void Journal::append(const std::vector<std::string>& lines) const {
    // The journal is a help: a full or read-only disk must never disturb Hurbex.
    std::error_code ec;
    if (const auto size = fs::file_size(file_, ec); !ec && size >= maxBytes_) {
        auto old = file_;
        old += ".old";
        fs::rename(file_, old, ec); // replaces the older one
    }
    std::ofstream out(file_, std::ios::binary | std::ios::app);
    for (const auto& line : lines) {
        out << line << '\n';
    }
}

} // namespace hurbex
