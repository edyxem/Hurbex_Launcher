#include "hurbex/platforms/XboxPlatform.h"

#include "hurbex/core/ReadFile.h"
#include "hurbex/core/Utf8Path.h"

#include <system_error>

namespace fs = std::filesystem;

namespace hurbex {
namespace {

// Value of attribute `name` in the first <element …> of the XML ("" if absent).
std::string attribute(std::string_view xml, std::string_view element, std::string_view name) {
    const std::string open = "<" + std::string(element);
    std::size_t pos = 0;
    while ((pos = xml.find(open, pos)) != std::string_view::npos) {
        const char after = pos + open.size() < xml.size() ? xml[pos + open.size()] : '>';
        if (after == ' ' || after == '\t' || after == '\r' || after == '\n' || after == '/' || after == '>') {
            break; // <Executable …>, not <ExecutableList>
        }
        pos += open.size();
    }
    if (pos == std::string_view::npos) {
        return {};
    }
    const auto end = xml.find('>', pos);
    const auto tag = xml.substr(pos, end == std::string_view::npos ? std::string_view::npos : end - pos);
    const std::string key = " " + std::string(name) + "=\"";
    auto start = tag.find(key);
    if (start == std::string_view::npos) {
        // attributes may also be on a new line
        for (const char sep : {'\n', '\t'}) {
            start = tag.find(sep + std::string(name) + "=\"");
            if (start != std::string_view::npos) {
                break;
            }
        }
        if (start == std::string_view::npos) {
            return {};
        }
    }
    start += key.size();
    const auto close = tag.find('"', start);
    return close == std::string_view::npos ? std::string() : std::string(tag.substr(start, close - start));
}

// UTF-16 (little endian) text -> UTF-8. Only the Basic Multilingual Plane (folder names).
std::string utf16ToUtf8(std::u16string_view text) {
    std::string out;
    for (const char16_t c : text) {
        if (c < 0x80) {
            out += static_cast<char>(c);
        } else if (c < 0x800) {
            out += static_cast<char>(0xC0 | (c >> 6));
            out += static_cast<char>(0x80 | (c & 0x3F));
        } else {
            out += static_cast<char>(0xE0 | (c >> 12));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
    }
    return out;
}

} // namespace

XboxPlatform::XboxPlatform(ISystem& system, std::vector<fs::path> drives)
    : ExecutablePlatform(system, PlatformId::Xbox, "XboxPcApp.exe"), drives_(std::move(drives)) {}

std::optional<XboxPlatform::GameConfig> XboxPlatform::parseGameConfig(std::string_view xml) {
    GameConfig c;
    c.packageName = attribute(xml, "Identity", "Name");
    c.displayName = attribute(xml, "ShellVisuals", "DefaultDisplayName");
    c.executable = attribute(xml, "Executable", "Name");
    c.appId = attribute(xml, "Executable", "Id");
    if (c.packageName.empty() || c.appId.empty()) {
        return std::nullopt;
    }
    if (c.displayName.empty() || c.displayName.starts_with("ms-resource:")) {
        c.displayName = c.packageName; // translated name stored elsewhere: the package name is better than nothing
    }
    return c;
}

std::vector<std::string> XboxPlatform::parseGamingRoot(std::string_view bytes) {
    std::vector<std::string> folders;
    if (bytes.size() < 8 || bytes.substr(0, 4) != "RGBX") {
        return folders;
    }
    std::u16string current;
    for (std::size_t i = 8; i + 1 < bytes.size(); i += 2) {
        const auto c = static_cast<char16_t>(static_cast<unsigned char>(bytes[i]) |
                                             (static_cast<unsigned char>(bytes[i + 1]) << 8));
        if (c == u'\0') {
            if (!current.empty()) {
                folders.push_back(utf16ToUtf8(current));
            }
            current.clear();
        } else {
            current += c;
        }
    }
    if (!current.empty()) {
        folders.push_back(utf16ToUtf8(current));
    }
    return folders;
}

std::optional<std::string> XboxPlatform::familyName(std::string_view fullName, std::string_view packageName) {
    // Full name: Name_Version_Architecture_ResourceId_PublisherId (ResourceId is often empty: "__").
    if (!fullName.starts_with(packageName) || fullName.size() <= packageName.size() ||
        fullName[packageName.size()] != '_') {
        return std::nullopt;
    }
    const auto lastUnderscore = fullName.rfind('_');
    const auto publisherId = fullName.substr(lastUnderscore + 1);
    if (publisherId.empty()) {
        return std::nullopt;
    }
    return std::string(packageName) + "_" + std::string(publisherId);
}

std::vector<fs::path> XboxPlatform::libraries() const {
    std::vector<fs::path> folders;
    for (const auto& drive : drives_) {
        for (const auto& relative : parseGamingRoot(readFile(drive / ".GamingRoot").value_or(""))) {
            folders.push_back(drive / pathFromUtf8(relative));
        }
    }
    return folders;
}

bool XboxPlatform::isInstalled() const { return !libraries().empty(); }

std::vector<Game> XboxPlatform::detect() const {
    std::vector<Game> games;
    const auto packages = system_.registrySubkeys(RegistryRoot::CurrentUser, kPackagesKey);
    std::error_code ec;
    for (const auto& library : libraries()) {
        for (const auto& entry : fs::directory_iterator(library, ec)) {
            const auto content = entry.path() / "Content";
            const auto config = parseGameConfig(readFile(content / "MicrosoftGame.config").value_or(""));
            if (!config) {
                continue;
            }
            std::optional<std::string> family;
            for (const auto& fullName : packages) {
                if ((family = familyName(fullName, config->packageName))) {
                    break;
                }
            }
            if (!family) {
                continue; // files present but not registered for this user: cannot be launched
            }
            Game g;
            g.platform = PlatformId::Xbox;
            g.platformGameId = *family + "!" + config->appId; // the AUMID
            g.id = makeGameId(g.platform, g.platformGameId);
            g.name = config->displayName;
            g.installDir = content;
            if (!config->executable.empty()) {
                g.executable = content / pathFromUtf8(config->executable); // for the process tracker only
            }
            games.push_back(std::move(g));
        }
    }
    return games;
}

LaunchResult XboxPlatform::launch(const Game& game, const LaunchOptions& options) {
    // Store games cannot be started from their .exe (protected package): Windows activates them.
    const std::string uri = options.openPlatformLauncher ? "xbox://" : "shell:AppsFolder\\" + game.platformGameId;
    if (!system_.openUri(uri)) {
        return {.ok = false, .processId = std::nullopt, .error = "error.launch_failed"};
    }
    return {.ok = true, .processId = std::nullopt, .error = {}};
}

} // namespace hurbex
