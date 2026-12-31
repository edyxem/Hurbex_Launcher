# Le cœur : types du domaine, interfaces (ports) et bus d'événements.
# Il ne dépend de RIEN (ni Windows, ni RmlUi, ni SQLite).
hurbex_module(hurbex_core
    SOURCES
        Types.cpp
        Gamepad.cpp
        FriendsRules.cpp
        PlayNews.cpp
        PlatformRegistry.cpp
        ReadFile.cpp
        TgaPicture.cpp
)
