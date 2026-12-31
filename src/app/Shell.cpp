#include "Shell.h"

#include "hurbex/core/Utf8Path.h"
#include "hurbex/ui/Format.h"
#include "hurbex/ui/SettingValues.h"

#include <utility>
#include <windows.h>

namespace hurbex {

Rml::ElementDocument* Shell::load(const char* file) const {
    return context.LoadDocument((exeDir / "ui" / "screens" / file).string());
}

std::optional<std::string> Shell::setting(std::string_view key) const {
    return app.storage->setting(std::string(key));
}

bool Shell::isOn(std::string_view key, bool byDefault) const {
    return settings::readSwitch(setting(key), byDefault);
}

bool Shell::inFrench() const {
    return isFrench(translator.tr("app.locale"));
}

void Shell::rescan(std::function<void()> done) const {
    app.refreshLibraryInBackground([&home = home, done = std::move(done)] {
        home.refresh();
        if (done) {
            done();
        }
    });
}

void Shell::afterClick(std::function<void(FilePicker&)> ask) const {
    dispatcher.post([&translator = translator, ask = std::move(ask)] {
        const auto wide = [&translator](const char* key) {
            return pathFromUtf8(translator.tr(key)).wstring();
        };
        FilePicker picker(GetActiveWindow(), {.pictures = wide("files.pictures"),
                                              .programs = wide("files.programs"),
                                              .exportFile = wide("files.export"),
                                              .png = wide("files.png")});
        ask(picker);
    });
}

} // namespace hurbex
