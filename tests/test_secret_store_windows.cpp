// The login session on the disk, with the real encryption of Windows (DPAPI).
#include "TempDir.h"
#include "hurbex/adapters/DpapiSecretStore.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <iterator>

using namespace hurbex;

TEST_CASE("Secret store: read back, unreadable in the file, gone after clear") {
    test::TempDir dir;
    const auto file = dir.path() / "sub" / "account.dat";
    DpapiSecretStore store(file);
    CHECK_FALSE(store.load().has_value());
    REQUIRE(store.save("refresh-token-1"));
    REQUIRE(store.save("refresh-token-2")); // replaces the first
    CHECK(DpapiSecretStore(file).load() == "refresh-token-2");
    {
        std::ifstream in(file, std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(in)), {});
        CHECK(bytes.find("refresh-token") == std::string::npos);
    }
    std::ofstream(file, std::ios::binary | std::ios::trunc) << "damaged";
    CHECK_FALSE(store.load().has_value());
    store.clear();
    CHECK_FALSE(std::filesystem::exists(file));
}
