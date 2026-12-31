#include "PhotosPart.h"

#include "OnlineServices.h"
#include "hurbex/adapters/AppPaths.h"
#include "hurbex/adapters/Sha256.h"
#include "hurbex/adapters/WicPhotoImages.h"

#include <utility>

namespace hurbex {
namespace {

WicPhotoImages& photoImages() {
    static WicPhotoImages images;
    return images;
}

} // namespace

PhotoLinks PhotosPart::links(const Shell& shell, [[maybe_unused]] OnlineServices& online) {
    PhotoLinks links;
    links.run = [&background = shell.background](std::function<void()> work, std::function<void()> done) {
        background.run(std::move(work), std::move(done));
    };
    links.sha256 = sha256;
#ifdef HURBEX_WITH_SOCIAL
    if (OnlineFriends* onlineFriends = online.onlineFriends) {
        const std::string& trialServer = shell.options.trialServer;
        links.send = [onlineFriends](const std::string& jpeg, std::function<void(std::string)> done) {
            onlineFriends->sendPhoto(jpeg, std::move(done));
        };
        links.ask = [onlineFriends](const std::vector<FriendId>& who, auto done) {
            onlineFriends->askPhotos(who, std::move(done));
        };
        links.discordPhotos =
            trialServer.empty() ? "https://cdn.discordapp.com/avatars/" : trialServer + "/avatars/";
        links.download = [&accountNetwork = online.accountNetwork, &dispatcher = shell.dispatcher](
                             const std::string& url, std::function<void(std::string)> done) {
            accountNetwork.get(url, {}, [&dispatcher, done = std::move(done)](HttpResponse r) {
                const bool good = r.status == 200 && r.body.size() < 8'000'000;
                dispatcher.post([done, bytes = good ? std::move(r.body) : std::string()] { done(bytes); });
            });
        };
    }
#endif
    return links;
}

PhotosPart::PhotosPart(const Shell& shell, OnlineServices& online)
    : photos(photoImages(), *shell.app.storage,
             paths::dataDir() / (shell.options.mode == LibraryMode::Real ? "photos" : "demo-photos"),
             links(shell, online)),
      mine(shell.translator, {
                                 .current = [this] { return photos.mine(); },
                                 .choose =
                                     [this, &shell](std::function<void(bool, bool)> done) {
                                         shell.afterClick([this, done](FilePicker& picker) {
                                             const auto picture = picker.pickFile(FileKind::Picture, {});
                                             if (!picture) {
                                                 done(false, false);
                                                 return;
                                             }
                                             photos.choose(*picture, [done](bool ok) { done(true, ok); });
                                         });
                                     },
                                 .remove = [this] { photos.remove(); },
                             }) {
    photos.onChanged([this] { mine.refresh(); });
    if (auto erase = online.accountActions.deleteAccount) {
        online.accountActions.deleteAccount = [this, erase](AccountActions::Done done) {
            erase([this, done = std::move(done)](const std::string& error) {
                if (error.empty()) {
                    photos.accountDeleted(); // what is on this PC does not change
                }
                done(error);
            });
        };
    }
}

} // namespace hurbex
