#pragma once
// The local profile: level, XP, badges, and its share card.

#include "Shell.h"
#include "hurbex/ui/ProfileViewModel.h"

namespace hurbex {

class CoversPart;
class PhotosPart;

class ProfilePart {
  public:
    ProfilePart(const Shell& shell, CoversPart& covers, PhotosPart& photos);
    ProfilePart(const ProfilePart&) = delete;
    ProfilePart& operator=(const ProfilePart&) = delete;

    ProfileViewModel page;
    void showInitials(const Rml::String& initials); // in the header and in the round photo

  private:
    const Shell& shell_;
    PhotosPart& photos_;
};

} // namespace hurbex
