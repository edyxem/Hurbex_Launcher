#include "hurbex/adapters/EcdsaSignatureCheck.h"

#include "hurbex/adapters/Sha256.h"

#include <windows.h>
#include <bcrypt.h>

#include <cstring>
#include <vector>

namespace hurbex {
namespace {

// Closes a CNG handle when it goes out of scope.
struct Algorithm {
    BCRYPT_ALG_HANDLE handle = nullptr;
    ~Algorithm() {
        if (handle != nullptr) {
            BCryptCloseAlgorithmProvider(handle, 0);
        }
    }
};
struct Key {
    BCRYPT_KEY_HANDLE handle = nullptr;
    ~Key() {
        if (handle != nullptr) {
            BCryptDestroyKey(handle);
        }
    }
};

} // namespace

EcdsaSignatureCheck::EcdsaSignatureCheck(std::string publicKey) : publicKey_(std::move(publicKey)) {}

bool EcdsaSignatureCheck::verify(std::string_view data, std::string_view signature) const {
    if (publicKey_.size() != 65 || publicKey_[0] != '\x04' || signature.size() != 64) {
        return false;
    }
    std::string digest = sha256(data);
    if (digest.empty()) {
        return false;
    }
    // The public key as Windows reads it: a header, then X and Y.
    std::vector<unsigned char> blob(sizeof(BCRYPT_ECCKEY_BLOB) + 64);
    auto* header = reinterpret_cast<BCRYPT_ECCKEY_BLOB*>(blob.data());
    header->dwMagic = BCRYPT_ECDSA_PUBLIC_P256_MAGIC;
    header->cbKey = 32;
    std::memcpy(blob.data() + sizeof(BCRYPT_ECCKEY_BLOB), publicKey_.data() + 1, 64);
    Algorithm ecdsa;
    Key key;
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&ecdsa.handle, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0)) ||
        !BCRYPT_SUCCESS(BCryptImportKeyPair(ecdsa.handle, nullptr, BCRYPT_ECCPUBLIC_BLOB, &key.handle, blob.data(),
                                            static_cast<ULONG>(blob.size()), 0))) {
        return false;
    }
    return BCRYPT_SUCCESS(BCryptVerifySignature(key.handle, nullptr, reinterpret_cast<PUCHAR>(digest.data()),
                                                static_cast<ULONG>(digest.size()),
                                                reinterpret_cast<PUCHAR>(const_cast<char*>(signature.data())),
                                                static_cast<ULONG>(signature.size()), 0));
}

} // namespace hurbex
