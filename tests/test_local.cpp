#include "FakeSystem.h"
#include "TempDir.h"
#include "hurbex/core/Utf8Path.h"
#include "hurbex/platforms/LocalPlatform.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>
#include <vector>

using namespace hurbex;

TEST_CASE("Local folder: one subfolder = one game, biggest exe except installers") {
    test::TempDir dir;
    dir.write("Celeste/Celeste.exe", std::string(5000, 'x'));
    dir.write("Celeste/unins000.exe", std::string(90000, 'x'));
    dir.write("Celeste/tools/CrashReporter.exe", std::string(80000, 'x'));
    dir.write("Vide/readme.txt", "rien");

    test::FakeSystem sys;
    LocalPlatform local(sys, {dir.path()});
    const auto games = local.detect();
    REQUIRE(games.size() == 1);
    CHECK(games[0].name == "Celeste");
    CHECK(games[0].executable.filename() == "Celeste.exe");

    CHECK(local.launch(games[0], {}).ok);
    CHECK(sys.startedExes.size() == 1);
}

TEST_CASE("Local folder: the exe named after the folder wins over a bigger tool") {
    test::TempDir dir;
    dir.write("Hollow Knight/hollow_knight.exe", std::string(3000, 'x'));
    dir.write("Hollow Knight/ModInstaller.exe", std::string(90000, 'x')); // "install": a tool
    dir.write("Hollow Knight/Editor.exe", std::string(80000, 'x'));       // bigger, wrong name
    test::FakeSystem sys;
    LocalPlatform local(sys, {dir.path()});
    const auto games = local.detect();
    REQUIRE(games.size() == 1);
    CHECK(games[0].executable.filename() == "hollow_knight.exe");
}

TEST_CASE("Local folder: Unreal games are found three levels down") {
    test::TempDir dir;
    dir.write("Ruins/Engine/Binaries/Win64/CrashReportClient.exe", std::string(90000, 'x'));
    dir.write("Ruins/Ruins/Binaries/Win64/Ruins-Win64-Shipping.exe", std::string(70000, 'x'));
    dir.write("Ruins/Manual.pdf", "pdf");
    test::FakeSystem sys;
    LocalPlatform local(sys, {dir.path()});
    const auto games = local.detect();
    REQUIRE(games.size() == 1);
    CHECK(games[0].executable.filename() == "Ruins-Win64-Shipping.exe");
}

TEST_CASE("Local folder: checksum and redistributable tools are never the game") {
    test::TempDir dir;
    dir.write("Persona 3 Reload/_Redist/QuickSFV.EXE", std::string(90000, 'x'));
    dir.write("Persona 3 Reload/MD5/QuickSFV.EXE", std::string(90000, 'x'));
    dir.write("Persona 3 Reload/P3R/Binaries/Win64/P3R-Win64-Shipping.exe", std::string(70000, 'x'));
    // A repack that was never installed: only its installer and checksum tool, no game.
    dir.write("Well Dweller (FitGirl Repack)/setup.exe", std::string(90000, 'x'));
    dir.write("Well Dweller (FitGirl Repack)/MD5/QuickSFV.EXE", std::string(90000, 'x'));
    test::FakeSystem sys;
    LocalPlatform local(sys, {dir.path()});
    const auto games = local.detect();
    REQUIRE(games.size() == 1);
    CHECK(games[0].executable.filename() == "P3R-Win64-Shipping.exe");
}

TEST_CASE("Local folder: Japanese file names do not stop the scan") {
    test::TempDir dir;
    // Japanese games often ship files named in Japanese ("ゲーム" = game, "説明書" = manual).
    dir.write(std::filesystem::path(L"Shrine/ゲーム.exe"), std::string(5000, 'x'));
    dir.write(std::filesystem::path(L"Shrine/説明書.txt"), "manual");
    test::FakeSystem sys;
    LocalPlatform local(sys, {dir.path()});
    std::vector<Game> games;
    REQUIRE_NOTHROW(games = local.detect());
    REQUIRE(games.size() == 1);
    CHECK(games[0].name == "Shrine");
}

TEST_CASE("Paths saved as text: UTF-8 with slashes, accents and Japanese alike") {
    const std::filesystem::path accents = pathFromUtf8("C:/Jeux/\xc3\x89lan/game.exe"); // "Élan"
    CHECK(pathToGenericUtf8(accents) == "C:/Jeux/\xc3\x89lan/game.exe");
    CHECK(pathFromUtf8(pathToGenericUtf8(accents)) == accents);
    const std::filesystem::path japanese(L"C:/Jeux/\u30b2\u30fc\u30e0/game.exe");
    CHECK(pathFromUtf8(pathToGenericUtf8(japanese)) == japanese); // generic_string() would throw here
}

TEST_CASE("Local folder: without a named exe, the biggest one near the top") {
    test::TempDir dir;
    dir.write("Space Game/launcher/start.exe", std::string(4000, 'x'));
    dir.write("Space Game/bin/x64/engine.exe", std::string(99000, 'x')); // deeper: only if nothing above
    dir.write("Space Game/play.exe", std::string(5000, 'x'));
    test::FakeSystem sys;
    LocalPlatform local(sys, {dir.path()});
    const auto games = local.detect();
    REQUIRE(games.size() == 1);
    CHECK(games[0].executable.filename() == "play.exe");
}

TEST_CASE("Local folder: readable names from folder names") {
    CHECK(LocalPlatform::cleanFolderName("Balatro.v1.0.1N") == "Balatro");
    CHECK(LocalPlatform::cleanFolderName("Have a Nice Death [FitGirl Repack]") == "Have a Nice Death");
    CHECK(LocalPlatform::cleanFolderName("pcsx2-v2.7.520-windows-x64-Qt") == "pcsx2");
    CHECK(LocalPlatform::cleanFolderName("The.Coffin.of.Andy.and.Leyley.v20240912") == "The Coffin of Andy and Leyley");
    CHECK(LocalPlatform::cleanFolderName("MARVEL Tokon - Fighting Souls") == "MARVEL Tokon - Fighting Souls");
    CHECK(LocalPlatform::cleanFolderName("SUPERHOT - MIND CONTROL DELETE") == "SUPERHOT - MIND CONTROL DELETE");
    CHECK(LocalPlatform::cleanFolderName("Half-Life 2") == "Half-Life 2");
    CHECK(LocalPlatform::cleanFolderName("Persona3 Reload") == "Persona3 Reload");
    CHECK(LocalPlatform::cleanFolderName("Hollow_Knight_Portable") == "Hollow Knight");
    CHECK(LocalPlatform::cleanFolderName("Cyberpunk 2077 (GOG)") == "Cyberpunk 2077");
    CHECK(LocalPlatform::cleanFolderName("[Repack]") == "[Repack]"); // nothing left: the folder name
}

TEST_CASE("Local folder: the local.folders setting, one folder per line") {
    const auto folders = LocalPlatform::parseFolders("C:/Jeux\r\n  D:/Games/Itch  \n\nC:/Jeux\n\xC3\x89mulation/PC\n");
    REQUIRE(folders.size() == 3); // empty lines and duplicates ignored
    CHECK(folders[0] == std::filesystem::path("C:/Jeux"));
    CHECK(folders[1] == std::filesystem::path("D:/Games/Itch"));
    CHECK(folders[2] == std::filesystem::path(u8"\u00C9mulation/PC")); // accents kept (UTF-8)
    CHECK(LocalPlatform::parseFolders(LocalPlatform::formatFolders(folders)) == folders); // round-trip
    CHECK(LocalPlatform::parseFolders("").empty());

    test::FakeSystem sys;
    LocalPlatform local(sys, {});
    CHECK_FALSE(local.isInstalled());
    local.setFolders(folders);
    CHECK(local.isInstalled());
}

TEST_CASE("Local folder: a whole drive as games folder does not show the folders of Windows") {
    // Seen on a real PC: "D:\\" chosen as games folder, and "$RECYCLE BIN" became a game because
    // a deleted program was still in the recycle bin.
    test::TempDir dir;
    const std::string exe(5000, 'x');
    for (const char* folder : {"$RECYCLE.BIN", "$WinREAgent", "System Volume Information", "Windows", "Windows.old",
                               "Program Files", "Program Files (x86)", "ProgramData", "Users", "Recovery", "Tools"}) {
        dir.write(std::string(folder) + "/$RCR43G6.exe", exe);
    }
    dir.write("GRIS/GRIS.exe", exe);
    dir.write("Windows Defenders/game.exe", exe); // only the exact names are left out
    test::FakeSystem sys;
    LocalPlatform local(sys, {dir.path()});
    std::vector<std::string> names;
    for (const auto& g : local.detect()) {
        names.push_back(g.installDir.filename().string());
    }
    std::ranges::sort(names);
    CHECK(names == std::vector<std::string>{"GRIS", "Windows Defenders"});
}
