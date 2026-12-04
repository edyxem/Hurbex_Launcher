#include "hurbex/export/DataErase.h"

#include <fstream>
#include <string>

namespace hurbex {
namespace fs = std::filesystem;

namespace {

constexpr const char* kAll = "all";
constexpr const char* kKeepCopies = "keep-save-copies";

} // namespace

bool askErase(const fs::path& dataDir, bool withSaveCopies) {
    std::ofstream file(dataDir / kEraseRequestFile, std::ios::binary | std::ios::trunc);
    file << (withSaveCopies ? kAll : kKeepCopies);
    file.close();
    return !file.fail();
}

bool eraseIfAsked(const fs::path& dataDir) {
    const fs::path request = dataDir / kEraseRequestFile;
    std::error_code error;
    if (!fs::exists(request, error)) {
        return false;
    }
    std::string what;
    {
        std::ifstream file(request, std::ios::binary);
        std::getline(file, what);
    }
    // Anything else than "all" keeps the copies: when in doubt, nothing irreplaceable is lost.
    const bool keepCopies = what != kAll;
    for (const auto& entry : fs::directory_iterator(dataDir, error)) {
        const auto name = entry.path().filename();
        if (name == kEraseRequestFile || (keepCopies && name == kSaveCopiesFolder)) {
            continue;
        }
        std::error_code ignored; // a file still in use stays; the rest is deleted
        fs::remove_all(entry.path(), ignored);
    }
    fs::remove(request, error); // last: an erase cut in the middle is done again at the next start
    return true;
}

} // namespace hurbex
