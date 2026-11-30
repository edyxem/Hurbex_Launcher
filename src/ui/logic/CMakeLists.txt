# Pure screen logic used by the view-models (colours, formatting…).
# No RmlUi and no Windows here, so this module is built everywhere and unit-tested.
hurbex_module(hurbex_ui_logic SOURCES GameColor.cpp AnimationLevel.cpp GameSleep.cpp Screen.cpp Format.cpp Palette.cpp SettingValues.cpp Trouble.cpp PlatformInfo.cpp HomeFilter.cpp MenuPlacement.cpp HomeSheet.cpp CoverRetry.cpp CardDrag.cpp InterfaceSize.cpp CalendarLabels.cpp StoreLinks.cpp GamepadFocus.cpp DEPS hurbex_core hurbex_library PRIVATE_DEPS yyjson::yyjson)
