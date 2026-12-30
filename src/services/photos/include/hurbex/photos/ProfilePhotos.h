#pragma once
// The round profile photos (F-PL-10): the player's own, and the ones of their friends.
//
// The player's photo is always optional: without it, the initials are shown. It is kept on this PC;
// with an account it is also sent to the server, for their friends. Somebody who signs in with
// Discord gets their Discord photo, unless they chose or took away one: the player always wins.
//
// A photo is known by its fingerprint (the first 32 letters of the SHA-256 of its JPEG), which is
// also the name of its files: a new photo is a new name, so the screen never shows the old one, and
// a photo is downloaded only once.
//
// Threads: everything here is called on the UI thread; `run` does the slow work elsewhere.

#include "hurbex/core/Friends.h"
#include "hurbex/core/ports/IPhotoImages.h"
#include "hurbex/core/ports/IStorage.h"

#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace hurbex {

struct PhotoLinks {
    // `work` on another thread, one after the other, then `done` on the UI thread.
    std::function<void(std::function<void()> work, std::function<void()> done)> run;
    std::function<std::string(std::string_view)> sha256; // 32 bytes
    // The rest needs an account; empty without the online part.
    // Sends the player's photo (a JPEG; empty = none). `done`: "" = kept, "offline" = later, else refused.
    std::function<void(const std::string& jpeg, std::function<void(std::string)> done)> send;
    // Asks for the photos of these players (20 at most). Nothing = not reachable.
    std::function<void(const std::vector<FriendId>&, std::function<void(std::optional<std::vector<OnlinePhoto>>)>)> ask;
    // Downloads the photo of Discord; empty = it failed.
    std::function<void(const std::string& url, std::function<void(std::string)> done)> download;
    std::string discordPhotos; // how the address of a Discord photo begins: nothing else is downloaded
};

class ProfilePhotos {
public:
    static constexpr int kMySize = 256, kFriendSize = 96; // pixels of the discs

    // `folder`: only the files made here live in it.
    ProfilePhotos(IPhotoImages& images, IStorage& storage, std::filesystem::path folder, PhotoLinks links);

    // done(false): this file is not a picture that can be read; nothing changed.
    void choose(const std::filesystem::path& picture, std::function<void(bool ok)> done);
    void remove();
    // The online account was deleted: the photo stays on this PC, and goes to the next account made here.
    void accountDeleted();

    // The file to draw, empty = the initials.
    [[nodiscard]] std::filesystem::path mine() const;
    [[nodiscard]] std::filesystem::path of(const FriendId& who) const;

    // What the server says now, and who is signed in. To call each time it changes.
    void update(const FriendsState& state, const FriendId& account, const std::string& discordPhoto);
    // A photo came, changed or went away.
    void onChanged(std::function<void()> listener) { listeners_.push_back(std::move(listener)); }

private:
    [[nodiscard]] std::filesystem::path file(const std::string& hash, const char* end) const;
    [[nodiscard]] std::string setting(const char* key) const;
    // Makes the files of the player's photo, then takes it (with where it comes from).
    void make(std::function<bool(const std::filesystem::path& jpeg)> prepare, std::string from, std::function<void(bool)> done);
    void take(const std::string& hash, const std::string& from);
    void settle();     // the player's photo, here and on the server, become the same
    void askMissing(); // the friends' photos that are not on this PC yet
    void tidy();       // removes the files of the photos no longer shown
    void changed() const;

    IPhotoImages& images_;
    IStorage& storage_;
    std::filesystem::path folder_;
    PhotoLinks links_;
    std::vector<std::function<void()>> listeners_;

    std::string mine_;                     // fingerprint, empty = none
    int making_ = 0;                       // the last photo asked for wins
    int beingMade_ = 0;
    std::map<FriendId, std::string> of_;   // the friends and the members of the groups
    std::set<std::string> here_, refused_; // fingerprints: ready to draw; not to be asked again
    bool looked_ = false;                  // the folder was read (here_ is known)
    bool asking_ = false, settling_ = false;

    std::optional<FriendsState> state_; // without the friends: only the player's own part
    FriendId account_;
    std::string discordPhoto_, discordTried_, sendRefused_;
};

} // namespace hurbex
