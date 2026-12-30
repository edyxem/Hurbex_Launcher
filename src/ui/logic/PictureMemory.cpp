#include "hurbex/ui/PictureMemory.h"

#include "hurbex/ui/GameColor.h"

#include <algorithm>
#include <iterator>
#include <unordered_set>

namespace hurbex {

std::vector<std::string> picturesToFree(const std::vector<std::string>& loaded, const std::string& folder,
                                        const std::vector<std::string>& used) {
    if (folder.empty()) {
        return {};
    }
    // The path is what is between the quotes of a decorator.
    std::unordered_set<std::string> kept;
    for (const std::string& decorator : used) {
        const auto open = decorator.find('"');
        const auto close = open == std::string::npos ? open : decorator.find('"', open + 1);
        if (close != std::string::npos) {
            kept.insert(decorator.substr(open + 1, close - open - 1));
        }
    }
    const std::string inside = rcssPicturePath(folder) + "/";
    std::vector<std::string> out;
    std::ranges::copy_if(loaded, std::back_inserter(out), [&](const std::string& file) {
        return file.starts_with(inside) && !kept.contains(file);
    });
    return out;
}

} // namespace hurbex
