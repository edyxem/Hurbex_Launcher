#pragma once
// The technical journal (%LOCALAPPDATA%\Hurbex\hurbex.log): one line per thing Hurbex did or
// failed to do, to understand a problem afterwards.
//
//   2026-12-29 14:03:12  launch.failed  platform=steam reason=store_not_found
//
// - It stays on the PC: Hurbex never sends it. The player may read it (Settings > General) and
//   attach it to a bug report, so NOTHING personal goes in: no e-mail, no friend, no message,
//   no name of a game, no path (a path holds the name of the Windows user).
// - write() only queues the line: a thread of the journal writes it (the UI never waits).
// - Two files at most: at kMaxBytes the journal becomes "hurbex.log.old" and a new one starts.

#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace hurbex {

class Journal {
public:
    static constexpr std::uintmax_t kMaxBytes = 256 * 1024;

    explicit Journal(std::filesystem::path file, std::uintmax_t maxBytes = kMaxBytes);
    ~Journal() = default; // the thread first writes what is still waiting
    Journal(const Journal&) = delete;
    Journal& operator=(const Journal&) = delete;

    // `what`: a short name ("update.refused"); `details`: "key=value" pairs, never personal.
    void write(std::string_view what, std::string_view details = {});
    // The last thing written in this file ("hurbex.stopped"); empty without a file.
    [[nodiscard]] static std::string lastThing(const std::filesystem::path& file);

    [[nodiscard]] const std::filesystem::path& file() const { return file_; }

private:
    void run(const std::stop_token& stop);
    void append(const std::vector<std::string>& lines) const;

    const std::filesystem::path file_;
    const std::uintmax_t maxBytes_;
    std::mutex mutex_; // protects waiting_
    std::condition_variable_any wake_;
    std::vector<std::string> waiting_;
    std::jthread worker_; // last member: it uses the others
};

} // namespace hurbex
