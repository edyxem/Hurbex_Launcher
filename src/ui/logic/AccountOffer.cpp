#include "hurbex/ui/AccountOffer.h"

namespace hurbex {

AccountOffer accountOffer(const AccountOfferFacts& facts) {
    if (!facts.available || facts.alreadyOffered) {
        return AccountOffer::NotNow;
    }
    return facts.knownPlayer && !facts.signedIn ? AccountOffer::Show : AccountOffer::NotNeeded;
}

} // namespace hurbex
