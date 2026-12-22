#include "hurbex/saves/AutoSaveCopy.h"

#include "hurbex/core/Events.h"
#include "hurbex/saves/SaveService.h"

#include <string>
#include <utility>

namespace hurbex {
namespace {

bool switchedOn(IStorage& storage) {
    const auto value = storage.setting(std::string(AutoSaveCopy::kSettingKey));
    return !(value && (*value == "off" || *value == "0" || *value == "false"));
}

} // namespace

AutoSaveCopy::AutoSaveCopy(IStorage& storage, EventBus& bus, SaveService& saves, SaveFolderOf folderOf,
                           RunInBackground run)
    : bus_(bus) {
    // The event comes on the UI thread: only queue the job there. Even the setting is read in the
    // job (database). The job never uses `this`, which may be gone before it ends.
    subscription_ = bus_.subscribe<events::PartieTerminee>(
        [&storage, &saves, folderOf = std::move(folderOf), run = std::move(run)](const events::PartieTerminee& e) {
            run([&storage, &saves, folderOf, game = e.session.game] {
                if (!switchedOn(storage)) {
                    return;
                }
                const auto folder = folderOf(game);
                if (!folder.empty() && saves.needsCopy(game, folder)) {
                    saves.backup(game, folder, /*automatic=*/true);
                }
            });
        });
}

AutoSaveCopy::~AutoSaveCopy() { bus_.unsubscribe(subscription_); }

} // namespace hurbex
