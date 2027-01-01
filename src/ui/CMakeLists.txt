# Modèles de vue (MVVM) : un par écran. Ils exposent des données et des actions
# à RmlUi (data-model) et appellent les services. Aucune logique métier ici.
# logic/: screen computations without RmlUi (colours, sorting labels), built everywhere and tested.
add_subdirectory(logic)

if(WIN32)
    hurbex_module(hurbex_ui
        SOURCES Translator.cpp TranslatingSystemInterface.cpp HomeViewModel.cpp HomeCollections.cpp HomeDrag.cpp HomeDice.cpp HomeView.cpp ScreenHost.cpp NavViewModel.cpp GameViewModel.cpp PaletteViewModel.cpp SessionViewModel.cpp StatsViewModel.cpp ProfileViewModel.cpp NotificationsViewModel.cpp SettingsViewModel.cpp WelcomeViewModel.cpp PlatformsViewModel.cpp Motion.cpp VisualsViewModel.cpp WindowBarViewModel.cpp GamepadNavigation.cpp WhatsNewViewModel.cpp AccountViewModel.cpp PhotoViewModel.cpp FriendsKit.cpp FriendsViewModel.cpp GroupsViewModel.cpp ChatPane.cpp FriendsView.cpp RoundedPicture.cpp Toast.cpp PlayTogether.cpp
        DEPS hurbex_core hurbex_notifications hurbex_startup hurbex_library hurbex_launch hurbex_sessions hurbex_metadata hurbex_update hurbex_ui_logic RmlUi::RmlUi
        PRIVATE_DEPS yyjson::yyjson)
endif()
