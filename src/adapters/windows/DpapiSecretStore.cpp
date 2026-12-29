#include "hurbex/adapters/DpapiSecretStore.h"

#include <windows.h>
#include <dpapi.h>

#include <fstream>
#include <iterator>

namespace hurbex {
namespace {

DATA_BLOB blobOf(const std::string& bytes) {
    // DPAPI only reads its input, but its structure is not const.
    return {static_cast<DWORD>(bytes.size()), reinterpret_cast<BYTE*>(const_cast<char*>(bytes.data()))};
}

// Takes the bytes DPAPI allocated, wiping them before giving the memory back.
std::string take(DATA_BLOB& blob) {
    std::string bytes(reinterpret_cast<const char*>(blob.pbData), blob.cbData);
    SecureZeroMemory(blob.pbData, blob.cbData);
    LocalFree(blob.pbData);
    return bytes;
}

} // namespace

bool DpapiSecretStore::save(const std::string& secret) {
    DATA_BLOB in = blobOf(secret);
    DATA_BLOB out{};
    if (CryptProtectData(&in, L"Hurbex", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out) == FALSE) {
        return false;
    }
    const std::string encrypted = take(out);
    // Written beside, then renamed: a power cut never leaves half a file.
    std::error_code ec;
    std::filesystem::create_directories(file_.parent_path(), ec);
    auto beside = file_;
    beside += ".tmp";
    {
        std::ofstream file(beside, std::ios::binary | std::ios::trunc);
        file.write(encrypted.data(), static_cast<std::streamsize>(encrypted.size()));
        file.close();
        if (file.fail()) {
            return false;
        }
    }
    std::filesystem::rename(beside, file_, ec);
    return !ec;
}

std::optional<std::string> DpapiSecretStore::load() {
    std::string encrypted;
    {
        std::ifstream file(file_, std::ios::binary);
        encrypted.assign(std::istreambuf_iterator<char>(file), {});
    }
    if (encrypted.empty()) {
        return std::nullopt;
    }
    DATA_BLOB in = blobOf(encrypted);
    DATA_BLOB out{};
    if (CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out) == FALSE) {
        return std::nullopt;
    }
    return take(out);
}

void DpapiSecretStore::clear() {
    std::error_code ec;
    std::filesystem::remove(file_, ec);
}

} // namespace hurbex
