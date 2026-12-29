#pragma once
// After the update that brings the accounts, a player who already uses Hurbex is offered to create
// one, a single time (second page of the "What's new" window, WhatsNewViewModel). This is the rule
// alone: no window, no database, so it is easy to test.

#include <string_view>

namespace hurbex {

// Set once the offer was shown, or is not needed any more: it never comes back.
inline constexpr std::string_view kAccountOfferedSettingKey = "account.offered";

struct AccountOfferFacts {
    bool available = false;      // this Hurbex has accounts and an online project
    bool alreadyOffered = false; // the setting above
    bool knownPlayer = false;    // the welcome screen was passed: not a first installation
    bool signedIn = false;
};

enum class AccountOffer {
    Show,
    NotNow,    // nothing to do, nothing to remember
    NotNeeded, // to remember: a new player chooses on the welcome screen, a signed-in one has an account
};

// It does not look at the version: a player who goes from 1.0.3 straight to 1.1.1 gets the offer too.
[[nodiscard]] AccountOffer accountOffer(const AccountOfferFacts& facts);

} // namespace hurbex
