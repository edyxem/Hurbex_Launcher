#include "hurbex/adapters/Sha256.h"

#include <windows.h>
#include <bcrypt.h>

namespace hurbex {

std::string sha256(std::string_view data) {
    std::string digest(32, '\0');
    const NTSTATUS status = BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0,
                                       reinterpret_cast<PUCHAR>(const_cast<char*>(data.data())), static_cast<ULONG>(data.size()),
                                       reinterpret_cast<PUCHAR>(digest.data()), static_cast<ULONG>(digest.size()));
    return BCRYPT_SUCCESS(status) ? digest : std::string();
}

} // namespace hurbex
