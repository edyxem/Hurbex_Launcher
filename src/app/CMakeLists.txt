# L'application : le seul endroit qui connaît tous les modules et les assemble.
# hurbex.rc : l'icône (hurbex.ico, scripts/make_icon.py) et la version de project() dans les
# propriétés du fichier.
set(HURBEX_ICON "${CMAKE_CURRENT_SOURCE_DIR}/hurbex.ico")
configure_file(hurbex.rc.in "${CMAKE_CURRENT_BINARY_DIR}/hurbex.rc" @ONLY)
# parts/: the window, one file per subject (covers, friends, settings…), put together by main.cpp.
add_executable(hurbex WIN32 main.cpp Composition.cpp UiDispatcher.cpp FrameScheduler.cpp Bench.cpp WindowSleep.cpp BackgroundQueue.cpp Alarm.cpp Splash.cpp
    StartOptions.cpp OpenLibrary.cpp Shortcuts.cpp Shell.cpp
    parts/OnlineServices.cpp parts/PhotosPart.cpp parts/CoversPart.cpp parts/GamePart.cpp parts/FriendsPart.cpp
    parts/ProfilePart.cpp parts/NewsPart.cpp parts/SettingsPart.cpp parts/WelcomePart.cpp parts/PalettePart.cpp
    parts/WindowBarPart.cpp parts/UpdatesPart.cpp parts/ControllersPart.cpp parts/PlayPart.cpp
    hurbex.manifest
    "${CMAKE_CURRENT_BINARY_DIR}/hurbex.rc")
target_include_directories(hurbex PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(hurbex PRIVATE
    hurbex_core hurbex_notifications hurbex_startup hurbex_library hurbex_launch hurbex_sessions hurbex_saves hurbex_metadata
    hurbex_platforms hurbex_adapter_sqlite hurbex_adapter_windows hurbex_adapter_images hurbex_export hurbex_adapter_http
    hurbex_adapter_audio hurbex_adapter_presentmon hurbex_adapter_discord
    hurbex_update hurbex_journal hurbex_photos hurbex_gamepad hurbex_adapter_gamepad_sdl hurbex_ui hurbex_rmlui_backend RmlUi::RmlUi)
if(HURBEX_WITH_SOCIAL)
    target_link_libraries(hurbex PRIVATE hurbex_social)
endif()
# The version of this build (project(Hurbex VERSION ...)): shown in Settings, compared with the
# latest release by the update check.
target_compile_definitions(hurbex PRIVATE HURBEX_VERSION="${PROJECT_VERSION}")
hurbex_set_warnings(hurbex)

# Les écrans (ui/) et les ressources (assets/) sont copiés à côté de hurbex.exe.
# Cible à part, refaite à CHAQUE compilation : modifier seulement un .rml ou un .rcss
# suffit donc pour le voir (F8 recharge les styles). Avec un POST_BUILD, la copie
# n'avait lieu que si le C++ changeait.
add_custom_target(hurbex_ui_files ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/ui" "$<TARGET_FILE_DIR:hurbex>/ui"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:hurbex>/assets"
    # The changelogs, for the "What's new" window after an update (services/update/WhatsNew.h).
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:hurbex>/ui/changelog"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PROJECT_SOURCE_DIR}/CHANGELOG.md" "$<TARGET_FILE_DIR:hurbex>/ui/changelog/en.md"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PROJECT_SOURCE_DIR}/CHANGELOG.fr.md" "$<TARGET_FILE_DIR:hurbex>/ui/changelog/fr.md"
    COMMENT "Copie de ui/ et assets/ à côté de hurbex.exe")
add_dependencies(hurbex hurbex_ui_files)
