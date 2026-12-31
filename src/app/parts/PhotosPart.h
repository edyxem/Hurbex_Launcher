#pragma once
// The round photos (F-PL-10): the player's own, and the ones of their friends.

#include "Shell.h"
#include "hurbex/photos/ProfilePhotos.h"
#include "hurbex/ui/PhotoViewModel.h"

namespace hurbex {

class OnlineServices;

class PhotosPart {
  public:
    PhotosPart(const Shell& shell, OnlineServices& online);
    PhotosPart(const PhotosPart&) = delete;
    PhotosPart& operator=(const PhotosPart&) = delete;

    ProfilePhotos photos;
    PhotoViewModel mine; // the player's, in the header and on the screens where it can be changed

  private:
    static PhotoLinks links(const Shell& shell, OnlineServices& online);
};

} // namespace hurbex
