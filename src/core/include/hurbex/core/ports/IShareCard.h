#pragma once
// Port: the share card (F-ST-07), a 1200 × 630 picture of the player's profile to send to
// friends. Implemented by src/adapters/images (Direct2D and DirectWrite draw it, WIC saves it as
// PNG; all part of Windows). Every text arrives already translated.

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace hurbex {

struct ShareCardGame {
    std::string name;
    std::string caption;      // "100 h · favourite"
    std::uint32_t accent = 0; // 0xRRGGBB, the game's colours (gradient of its small cover)
    std::uint32_t deep = 0;
    std::filesystem::path cover; // the game's cover file; empty or unreadable: the gradient
};

struct ShareCardFigure {
    std::string value; // "579 h"
    std::string label; // "played in total"
};

struct ShareCard {
    std::string initials;  // "JO"
    std::filesystem::path photo; // the round photo, instead of the initials; empty = none
    std::string name;      // "Joueur"
    std::string levelLine; // "Level 11 · Sunday strategist"
    std::vector<ShareCardFigure> figures; // up to 4
    std::string gamesTitle;               // "MOST PLAYED"
    std::vector<ShareCardGame> games;     // up to 3
    std::string footer;                   // "hurbex · open source game launcher · 2026-11-20"
    std::filesystem::path fontsFolder;    // assets/fonts (Anybody, Rubik, Oxanium); system font if missing
};

class IShareCard {
public:
    virtual ~IShareCard() = default;

    // Draws the card and saves it as a PNG file. Slow: call it on a worker thread.
    virtual bool savePng(const ShareCard& card, const std::filesystem::path& file) = 0;
    // Draws the card and puts it on the Windows clipboard (paste it in Discord…). UI thread.
    virtual bool copyToClipboard(const ShareCard& card) = 0;
};

} // namespace hurbex
