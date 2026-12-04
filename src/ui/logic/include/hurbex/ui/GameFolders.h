#pragma once
// The list of games folders (Settings › Games folders, welcome screen): how a folder chosen
// in the Windows "Choose a folder" window, or typed, joins the list. Pure functions: tested.

#include <string>
#include <string_view>
#include <vector>

namespace hurbex {

// Removes the spaces around the path and the slashes at its end ("D:\Games\ " -> "D:\Games").
// A drive keeps its slash: "D:\" stays "D:\" ("D:" alone means "the current folder of D").
[[nodiscard]] std::string tidyFolder(std::string_view folder);

// Is it the same folder? Windows ignores upper/lower case and reads "/" as "\".
[[nodiscard]] bool sameFolder(std::string_view a, std::string_view b);

// Adds the folders at the end of `list` (tidied), skipping the empty ones and the ones already
// in it. Returns how many were added.
int addFolders(std::vector<std::string>& list, const std::vector<std::string>& added);

// The folders as they are kept in the settings ("local.folders", read by LocalPlatform): one per
// line. Empty lines are skipped.
[[nodiscard]] std::vector<std::string> readFolders(std::string_view text);
[[nodiscard]] std::string writeFolders(const std::vector<std::string>& list);

} // namespace hurbex
