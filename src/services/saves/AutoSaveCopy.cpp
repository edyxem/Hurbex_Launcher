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
    const auto copyOf = [&storage, &saves, folderOf = std::move(folderOf), run = std::move(run)](const GameId& ended) {
        run([&storage, &saves, folderOf, game = ended] {
            if (!switchedOn(storage)) {
                return;
            }
            const auto folder = folderOf(game);
            if (!folder.empty() && saves.needsCopy(game, folder)) {
                saves.backup(game, folder, /*automatic=*/true);
            }
        });
    };
    subscription_ = bus_.subscribe<events::PartieTerminee>(
        [copyOf](const events::PartieTerminee& e) { copyOf(e.session.game); });
    foundSubscription_ = bus_.subscribe<events::PartieRetrouvee>(
        [copyOf](const events::PartieRetrouvee& e) { copyOf(e.session.game); });
}

AutoSaveCopy::~AutoSaveCopy() {
    bus_.unsubscribe(subscription_);
    bus_.unsubscribe(foundSubscription_);
}

} // namespace hurbex
