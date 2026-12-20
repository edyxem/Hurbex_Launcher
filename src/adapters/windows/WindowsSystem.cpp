#include "hurbex/adapters/WindowsSystem.h"

#include "hurbex/adapters/ElevationFallback.h"

#include <windows.h>
#include <shellapi.h>
#include <softpub.h>
#include <tlhelp32.h>
#include <wincrypt.h>
#include <wintrust.h>

#include <charconv>
#include <fstream>
#include <string>
#include <vector>

namespace hurbex {

std::wstring toWide(std::string_view utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring out(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), n);
    return out;
}

std::string toUtf8(std::wstring_view wide) {
    if (wide.empty()) {
        return {};
    }
    const int n = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), out.data(), n, nullptr, nullptr);
    return out;
}

namespace {

std::vector<DWORD> processIds(const std::wstring& exeName) {
    std::vector<DWORD> ids;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return ids;
    }
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    for (BOOL ok = Process32FirstW(snap, &entry); ok; ok = Process32NextW(snap, &entry)) {
        if (_wcsicmp(entry.szExeFile, exeName.c_str()) == 0) {
            ids.push_back(entry.th32ProcessID);
        }
    }
    CloseHandle(snap);
    return ids;
}

struct CloseContext {
    std::vector<DWORD> pids;
    bool posted = false;
};

BOOL CALLBACK closeWindowsOf(HWND hwnd, LPARAM param) {
    auto* ctx = reinterpret_cast<CloseContext*>(param);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    for (const DWORD p : ctx->pids) {
        if (p == pid && GetWindow(hwnd, GW_OWNER) == nullptr) {
            PostMessageW(hwnd, WM_CLOSE, 0, 0); // demande polie, comme un clic sur la croix
            ctx->posted = true;
        }
    }
    return TRUE;
}

// Same, for the windows a game shows (its hidden ones, of a library or an overlay, are left alone).
BOOL CALLBACK closeShownWindowsOf(HWND hwnd, LPARAM param) {
    auto* ctx = reinterpret_cast<CloseContext*>(param);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (IsWindowVisible(hwnd) != FALSE && GetWindow(hwnd, GW_OWNER) == nullptr &&
        std::ranges::find(ctx->pids, pid) != ctx->pids.end() && PostMessageW(hwnd, WM_CLOSE, 0, 0) != FALSE) {
        ctx->posted = true;
    }
    return TRUE;
}

// The first visible top-level window of these processes.
struct FindContext {
    std::vector<DWORD> pids;
    HWND found = nullptr;
};

BOOL CALLBACK findWindowOf(HWND hwnd, LPARAM param) {
    auto* ctx = reinterpret_cast<FindContext*>(param);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (IsWindowVisible(hwnd) != FALSE && GetWindow(hwnd, GW_OWNER) == nullptr &&
        std::ranges::find(ctx->pids, pid) != ctx->pids.end()) {
        ctx->found = hwnd;
        return FALSE; // stop
    }
    return TRUE;
}

// Starts the program "as administrator": Windows shows its confirmation (UAC) first.
// Empty when the player says no or the start fails.
std::optional<std::uint32_t> startElevated(const std::filesystem::path& exe, const std::wstring& args,
                                           const std::wstring& dir) {
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOCLOSEPROCESS;
    info.lpVerb = L"runas";
    info.lpFile = exe.c_str();
    info.lpParameters = args.empty() ? nullptr : args.c_str();
    info.lpDirectory = dir.empty() ? nullptr : dir.c_str();
    info.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&info) || info.hProcess == nullptr) {
        return std::nullopt;
    }
    const DWORD pid = GetProcessId(info.hProcess);
    CloseHandle(info.hProcess);
    return pid;
}

// Starts the program the way a double click in the Explorer does (ShellExecuteEx "open"): for a
// file downloaded from the Internet, Windows shows its own security warning (and SmartScreen)
// first, and asks for administrator rights when the program needs them. Empty when the player
// says no or the start fails.
std::optional<std::uint32_t> startLikeExplorer(const std::filesystem::path& exe, const std::wstring& args,
                                               const std::wstring& dir) {
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOCLOSEPROCESS;
    info.lpFile = exe.c_str();
    info.lpParameters = args.empty() ? nullptr : args.c_str();
    info.lpDirectory = dir.empty() ? nullptr : dir.c_str();
    info.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&info) || info.hProcess == nullptr) {
        return std::nullopt;
    }
    const DWORD pid = GetProcessId(info.hProcess);
    CloseHandle(info.hProcess);
    return pid;
}

} // namespace

bool hasMarkOfTheWeb(const std::filesystem::path& file) {
    // The browsers write it in a hidden part of the file (an NTFS stream): "file.exe:Zone.Identifier",
    // a small text with "ZoneId=3" (Internet) or 4 (restricted sites).
    std::ifstream in(file.wstring() + L":Zone.Identifier");
    std::string line;
    while (std::getline(in, line)) {
        if (line.starts_with("ZoneId=")) {
            int zone = 0;
            const auto* start = line.data() + 7;
            std::from_chars(start, line.data() + line.size(), zone);
            return zone >= 3;
        }
    }
    return false;
}

std::optional<BatteryStatus> WindowsSystem::batteryStatus() const {
    SYSTEM_POWER_STATUS status{};
    if (GetSystemPowerStatus(&status) == FALSE || (status.BatteryFlag & 128) != 0 ||
        status.BatteryLifePercent == 255) {
        return std::nullopt;
    }
    return BatteryStatus{status.BatteryLifePercent, (status.BatteryFlag & 8) != 0};
}

bool WindowsSystem::openFolder(const std::filesystem::path& folder) {
    // The Explorer itself, with the folder in quotes: works without COM and with any path.
    const std::wstring arguments = L"\"" + folder.wstring() + L"\"";
    const auto result = reinterpret_cast<INT_PTR>(
        ShellExecuteW(nullptr, L"open", L"explorer.exe", arguments.c_str(), nullptr, SW_SHOWNORMAL));
    return result > 32;
}

bool WindowsSystem::bringToFront(std::uint32_t pid) {
    FindContext ctx{{pid}, nullptr};
    EnumWindows(&findWindowOf, reinterpret_cast<LPARAM>(&ctx));
    if (ctx.found == nullptr) {
        return false;
    }
    if (IsIconic(ctx.found) != FALSE) {
        ShowWindow(ctx.found, SW_RESTORE);
    }
    return SetForegroundWindow(ctx.found) != FALSE;
}

bool WindowsSystem::openUri(const std::string& uri) {
    const auto result = reinterpret_cast<INT_PTR>(
        ShellExecuteW(nullptr, L"open", toWide(uri).c_str(), nullptr, nullptr, SW_SHOWNORMAL));
    return result > 32;
}

std::optional<std::uint32_t> WindowsSystem::startProcess(const std::filesystem::path& exe, const std::string& arguments,
                                                         const std::filesystem::path& workingDir, bool elevated) {
    const std::wstring args = toWide(arguments);
    const std::wstring dir = workingDir.wstring();
    if (elevated) {
        return startElevated(exe, args, dir);
    }
    // Downloaded from the Internet: never started silently (CreateProcess would skip the warning
    // that a double click shows). Windows asks the player first.
    if (hasMarkOfTheWeb(exe)) {
        return startLikeExplorer(exe, args, dir);
    }

    // A game that requires administrator rights in its own .exe is started again as
    // administrator, as a double click would (ElevationFallback.h).
    static_assert(kErrorElevationRequired == ERROR_ELEVATION_REQUIRED);
    const auto normal = [&]() -> NormalStart {
        std::wstring commandLine = L"\"" + exe.wstring() + L"\"";
        if (!args.empty()) {
            commandLine += L" " + args;
        }
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(exe.c_str(), commandLine.data(), nullptr, nullptr, FALSE, 0, nullptr,
                            dir.empty() ? nullptr : dir.c_str(), &si, &pi)) {
            return {.pid = std::nullopt, .error = GetLastError()};
        }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return {.pid = pi.dwProcessId, .error = 0};
    };
    return startWithElevationFallback(normal, [&] { return startElevated(exe, args, dir); });
}

bool WindowsSystem::isProcessRunning(const std::string& exeName) const { return !processIds(toWide(exeName)).empty(); }

std::optional<std::string> WindowsSystem::signerOf(const std::filesystem::path& file) const {
    // WinVerifyTrust: the check of the Explorer's "Digital signatures" tab. No window, no network
    // (revocation is not asked: a launch never waits for the Internet).
    const std::wstring path = file.wstring();
    WINTRUST_FILE_INFO fileInfo{};
    fileInfo.cbStruct = sizeof(fileInfo);
    fileInfo.pcwszFilePath = path.c_str();
    WINTRUST_DATA data{};
    data.cbStruct = sizeof(data);
    data.dwUIChoice = WTD_UI_NONE;
    data.fdwRevocationChecks = WTD_REVOKE_NONE;
    data.dwUnionChoice = WTD_CHOICE_FILE;
    data.pFile = &fileInfo;
    data.dwStateAction = WTD_STATEACTION_VERIFY;
    data.dwProvFlags = WTD_CACHE_ONLY_URL_RETRIEVAL;
    GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    const LONG status = WinVerifyTrust(static_cast<HWND>(INVALID_HANDLE_VALUE), &action, &data);
    std::optional<std::string> signer;
    if (status == ERROR_SUCCESS) {
        // The certificate of the signer: the first one of the chain of the first signature.
        CRYPT_PROVIDER_DATA* provider = WTHelperProvDataFromStateData(data.hWVTStateData);
        CRYPT_PROVIDER_SGNR* sgnr = provider != nullptr ? WTHelperGetProvSignerFromChain(provider, 0, FALSE, 0) : nullptr;
        CRYPT_PROVIDER_CERT* cert = sgnr != nullptr ? WTHelperGetProvCertFromChain(sgnr, 0) : nullptr;
        if (cert != nullptr && cert->pCert != nullptr) {
            std::wstring name(256, L'\0');
            const DWORD n = CertGetNameStringW(cert->pCert, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, name.data(),
                                               static_cast<DWORD>(name.size()));
            if (n > 1) {
                name.resize(n - 1); // n counts the final zero
                signer = toUtf8(name);
            }
        }
    }
    data.dwStateAction = WTD_STATEACTION_CLOSE; // frees what WinVerifyTrust kept
    WinVerifyTrust(static_cast<HWND>(INVALID_HANDLE_VALUE), &action, &data);
    return signer;
}

std::vector<ProcessInfo> WindowsSystem::runningProcesses() const {
    std::vector<ProcessInfo> processes;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return processes;
    }
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    for (BOOL ok = Process32FirstW(snap, &entry); ok; ok = Process32NextW(snap, &entry)) {
        // PROCESS_QUERY_LIMITED_INFORMATION: the smallest right (path and times only).
        // Protected processes (anti-cheat, system) refuse it: they are simply skipped.
        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID);
        if (process == nullptr) {
            continue;
        }
        std::wstring path(MAX_PATH * 4, L'\0');
        auto size = static_cast<DWORD>(path.size());
        FILETIME created{};
        FILETIME exited{};
        FILETIME kernel{};
        FILETIME user{};
        if (QueryFullProcessImageNameW(process, 0, path.data(), &size) != FALSE &&
            GetProcessTimes(process, &created, &exited, &kernel, &user) != FALSE) {
            path.resize(size);
            ULARGE_INTEGER t;
            t.LowPart = created.dwLowDateTime;
            t.HighPart = created.dwHighDateTime;
            // FILETIME counts 100 ns steps since 1601; system_clock counts since 1970.
            constexpr std::uint64_t k1601To1970 = 116444736000000000ULL;
            const auto since1970 = std::chrono::duration<std::int64_t, std::ratio<1, 10'000'000>>(
                static_cast<std::int64_t>(t.QuadPart - k1601To1970));
            processes.push_back(ProcessInfo{
                entry.th32ProcessID, std::filesystem::path(path),
                std::chrono::system_clock::time_point(
                    std::chrono::duration_cast<std::chrono::system_clock::duration>(since1970))});
        }
        CloseHandle(process);
    }
    CloseHandle(snap);
    return processes;
}

bool WindowsSystem::requestClose(const std::string& exeName) {
    CloseContext ctx{processIds(toWide(exeName)), false};
    if (ctx.pids.empty()) {
        return false;
    }
    EnumWindows(&closeWindowsOf, reinterpret_cast<LPARAM>(&ctx));
    return ctx.posted;
}

bool WindowsSystem::requestCloseProcess(std::uint32_t pid) {
    CloseContext ctx{{pid}, false};
    EnumWindows(&closeShownWindowsOf, reinterpret_cast<LPARAM>(&ctx));
    return ctx.posted;
}

bool WindowsSystem::endProcess(std::uint32_t pid) {
    const HANDLE process = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
    if (process == nullptr) {
        return false; // gone already, or started as administrator
    }
    const bool ended = TerminateProcess(process, 1) != FALSE;
    CloseHandle(process);
    return ended;
}

std::optional<std::string> WindowsSystem::registryString(RegistryRoot root, const std::string& key,
                                                         const std::string& value) const {
    const HKEY hive = root == RegistryRoot::CurrentUser ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE;
    const std::wstring k = toWide(key);
    const std::wstring v = toWide(value);
    DWORD size = 0;
    if (RegGetValueW(hive, k.c_str(), v.c_str(), RRF_RT_REG_SZ, nullptr, nullptr, &size) != ERROR_SUCCESS) {
        return std::nullopt;
    }
    std::wstring data(size / sizeof(wchar_t), L'\0');
    if (RegGetValueW(hive, k.c_str(), v.c_str(), RRF_RT_REG_SZ, nullptr, data.data(), &size) != ERROR_SUCCESS) {
        return std::nullopt;
    }
    data.resize(wcsnlen(data.c_str(), data.size()));
    return toUtf8(data);
}

std::vector<std::string> WindowsSystem::registrySubkeys(RegistryRoot root, const std::string& key) const {
    const HKEY hive = root == RegistryRoot::CurrentUser ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE;
    std::vector<std::string> names;
    HKEY opened = nullptr;
    // Read only (KEY_READ): Hurbex never writes in the registry of the stores.
    if (RegOpenKeyExW(hive, toWide(key).c_str(), 0, KEY_READ, &opened) != ERROR_SUCCESS) {
        return names;
    }
    std::wstring name(256, L'\0'); // registry key names are at most 255 characters
    for (DWORD index = 0;; ++index) {
        auto length = static_cast<DWORD>(name.size());
        const LSTATUS rc = RegEnumKeyExW(opened, index, name.data(), &length, nullptr, nullptr, nullptr, nullptr);
        if (rc != ERROR_SUCCESS) {
            break; // ERROR_NO_MORE_ITEMS: done
        }
        names.push_back(toUtf8(std::wstring_view(name.data(), length)));
    }
    RegCloseKey(opened);
    return names;
}

} // namespace hurbex
