#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace hurbex::core {

// Un rôle qu'un bouton ou un axe de manette peut jouer dans l'interface Hurbex.
enum class GamepadAction : std::uint8_t {
    Up,        // monter dans une liste / menu
    Down,      // descendre
    Left,      // aller à gauche / page précédente
    Right,     // aller à droite / page suivante
    Confirm,   // valider / ouvrir (croix sur PS, A sur Xbox)
    Back,      // revenir / fermer (rond sur PS, B sur Xbox)
    Menu,      // menu contextuel du jeu sélectionné
    Share,     // panneau des notifications (View/Back sur Xbox, Share sur PS)
    Options,   // paramètres (Menu/Start sur Xbox, Options sur PS)
    PrevScreen, // onglet précédent du header
    NextScreen, // onglet suivant du header
    PageUp,     // défiler d'une page vers le haut
    PageDown,   // défiler d'une page vers le bas
    ScrollUp,   // défiler en continu vers le haut
    ScrollDown, // défiler en continu vers le bas
    Search,     // palette de recherche (Ctrl K)
    Home,       // écran d'accueil
    Profile,    // profil
    Count      // nombre d'actions (sentinelle)
};

// Une entrée physique de manette, lisible sans dépendre de Windows.
struct GamepadInputCode {
    enum class Type : std::uint8_t {
        Button,   // bouton numérique (appuyé / relâché)
        Axis,     // axe analogique avec un seuil et une direction
        Dpad,     // croix directionnelle (haut/bas/gauche/droite)
        Touchpad  // pavé tactile (zone ou clic)
    };

    Type type = Type::Button;
    // Pour un bouton : index du bouton (XInput 0..14, ou autre selon backend).
    // Pour un axe : index de l'axe.
    // Pour le D-pad : direction (0=haut,1=bas,2=gauche,3=droite).
    std::uint16_t index = 0;
    // Pour un axe : 1 = positif, -1 = négatif. Ignoré pour les autres types.
    int direction = 1;
    // Seuil pour considérer un axe comme activé (0..32767). Ignoré hors Axis.
    std::uint16_t threshold = 8000;

    [[nodiscard]] bool operator==(const GamepadInputCode&) const = default;
};

// Une affectation : une action de l'interface déclenchée par une entrée physique.
struct GamepadBinding {
    GamepadAction action = GamepadAction::Up;
    GamepadInputCode code;

    [[nodiscard]] bool operator==(const GamepadBinding&) const = default;
};

// Seuils par défaut : stick = 16000 sur 32767 (environ la moitié de la course, évite la dérive),
// gâchette = 100 sur 255.
inline constexpr std::uint16_t kDefaultStickThreshold = 16000;
inline constexpr std::uint16_t kDefaultTriggerThreshold = 100;

// Mapping par défaut pour une manette Xbox/XInput (« style console ») ; chaque bouton a un rôle.
// Index des boutons : 0 A, 1 B, 2 X, 3 Y, 4 LB, 5 RB, 6 View/Back, 7 Menu/Start, 9 L3, 10 R3.
// Index des axes : 0 stick gauche X, 1 stick gauche Y, 2 stick droit X, 3 stick droit Y, 4 LT, 5 RT.
inline std::vector<GamepadBinding> defaultGamepadBindings() {
    using Type = GamepadInputCode::Type;
    return {
        {GamepadAction::Up,         {Type::Dpad, 0, 1, 0}},
        {GamepadAction::Down,       {Type::Dpad, 1, 1, 0}},
        {GamepadAction::Left,       {Type::Dpad, 2, 1, 0}},
        {GamepadAction::Right,      {Type::Dpad, 3, 1, 0}},
        {GamepadAction::Up,         {Type::Axis, 1, 1, kDefaultStickThreshold}},   // stick gauche
        {GamepadAction::Down,       {Type::Axis, 1, -1, kDefaultStickThreshold}},
        {GamepadAction::Left,       {Type::Axis, 0, -1, kDefaultStickThreshold}},
        {GamepadAction::Right,      {Type::Axis, 0, 1, kDefaultStickThreshold}},
        {GamepadAction::Confirm,    {Type::Button, 0, 1, 0}},  // A / croix
        {GamepadAction::Back,       {Type::Button, 1, 1, 0}},  // B / rond
        {GamepadAction::Menu,       {Type::Button, 2, 1, 0}},  // X / carré
        {GamepadAction::Search,     {Type::Button, 3, 1, 0}},  // Y / triangle
        {GamepadAction::PrevScreen, {Type::Button, 4, 1, 0}},  // LB / L1
        {GamepadAction::NextScreen, {Type::Button, 5, 1, 0}},  // RB / R1
        {GamepadAction::Share,      {Type::Button, 6, 1, 0}},  // View / Share
        {GamepadAction::Options,    {Type::Button, 7, 1, 0}},  // Menu / Options
        {GamepadAction::Home,       {Type::Button, 9, 1, 0}},  // L3
        {GamepadAction::Profile,    {Type::Button, 10, 1, 0}}, // R3
        {GamepadAction::PageUp,     {Type::Axis, 4, 1, kDefaultTriggerThreshold}}, // LT / L2
        {GamepadAction::PageDown,   {Type::Axis, 5, 1, kDefaultTriggerThreshold}}, // RT / R2
        {GamepadAction::ScrollUp,   {Type::Axis, 3, 1, kDefaultStickThreshold}},   // stick droit
        {GamepadAction::ScrollDown, {Type::Axis, 3, -1, kDefaultStickThreshold}},
    };
}

} // namespace hurbex::core
