#pragma once
// "What's new" after an update of Hurbex: is this version new to the player, and its notes, read
// from the changelog shipped with the app (CHANGELOG.md or CHANGELOG.fr.md, copied to
// ui/changelog/ by src/app/CMakeLists.txt). Nothing is asked online: it works offline.
//
// The setting "update.last_seen" keeps the last version whose window was shown. src/app reads it
// at start, shows the window (WhatsNewViewModel) when there is something new, and saves the
// current version: the window comes once per update.

#include "hurbex/update/UpdateService.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hurbex {

// One line of the window.
struct NoteLine {
    enum class Kind {
        Section, // "Added", "Fixed"…
        Item     // one change
    };
    Kind kind = Kind::Item;
    std::string text; // plain text: the changelog's Markdown marks are removed
    friend bool operator==(const NoteLine&, const NoteLine&) = default;
};

inline constexpr std::string_view kLastSeenSettingKey = "update.last_seen";

// Is this version an update the player has not seen yet? `lastSeen`: the setting above.
// `knownPlayer`: Hurbex was already used on this PC (the welcome screen was passed); a first
// installation is not an update, nor is an older version installed again.
[[nodiscard]] bool isNewVersion(const std::optional<std::string>& lastSeen, const Version& current, bool knownPlayer);

// The notes of this version alone, in the changelog's order; empty when it has none.
[[nodiscard]] std::vector<NoteLine> notesOf(std::string_view changelog, const Version& version);

// What the window shows: the notes without the corrections ("Fixed", "Corrigé"), which stay in the
// changelog. Empty for a version that only corrects: no window.
[[nodiscard]] std::vector<NoteLine> newsOf(std::string_view changelog, const Version& version);

} // namespace hurbex
