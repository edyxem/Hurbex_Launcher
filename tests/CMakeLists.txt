# Tests automatiques (Catch2). Ils tournent sans Windows réel ni vrai jeu :
# on remplace le système, la base et les dossiers des plateformes par des faux.
find_package(Catch2 3 REQUIRED)

add_executable(hurbex_tests
    test_event_bus.cpp
    test_platform_registry.cpp
    test_vdf.cpp
    test_steam.cpp
    test_epic.cpp
    test_local.cpp
    test_library.cpp
    test_launch_sessions.cpp
    test_open_sessions.cpp
    test_saves.cpp
    test_sqlite.cpp
    test_demo.cpp
    test_showcase.cpp
    test_game_color.cpp
    test_backdrop.cpp
    test_picture_memory.cpp
    test_shelf.cpp
    test_soft_backdrop.cpp
    test_cover_reflection.cpp
    test_cover_retry.cpp
    test_visuals_gallery.cpp
    test_card_drag.cpp
    test_interface_size.cpp
    test_game_keys.cpp
    test_calendar_labels.cpp
    test_update.cpp
    test_whats_new.cpp
    test_account_offer.cpp
    test_friends_format.cpp
    test_picture_fit.cpp
    test_smooth_edges.cpp
    test_friends_rules.cpp
    test_library_query.cpp
    test_sqlite_schema.cpp
    test_gog.cpp
    test_process_tracker.cpp
    test_ubisoft.cpp
    test_ea.cpp
    test_battlenet.cpp
    test_riot.cpp
    test_hoyoplay.cpp
    test_rockstar.cpp
    test_xbox.cpp
    test_launch_fallback.cpp
    test_startup.cpp
    test_play_stats.cpp
    test_recent_news.cpp
    test_notifications.cpp
    test_trouble.cpp
    test_game_folders.cpp
    test_data_erase.cpp
    test_platform_info.cpp
    test_home_filter.cpp
    test_menu_placement.cpp
    test_motion.cpp
    test_home_sheet.cpp
    test_covers.cpp
    test_cover_tint.cpp
    test_cover_images_windows.cpp
    test_export.cpp
    test_journal.cpp
    test_share_card_windows.cpp
    test_metadata.cpp
    test_metadata_online_windows.cpp
    test_gamepad.cpp
    test_photos.cpp
    test_files.cpp
    test_photo_images_windows.cpp
)
target_include_directories(hurbex_tests PRIVATE fakes)
if(HURBEX_WITH_SOCIAL)
    target_sources(hurbex_tests PRIVATE test_account.cpp test_demo_friends.cpp test_friends_notifier.cpp test_live_news.cpp test_online_friends.cpp)
    target_link_libraries(hurbex_tests PRIVATE hurbex_social)
endif()
# The version and the changelogs of the project, for this file only: a new version number then
# compiles one test file again, not all of them.
set_source_files_properties(test_whats_new.cpp PROPERTIES COMPILE_DEFINITIONS
    "HURBEX_VERSION=\"${PROJECT_VERSION}\";HURBEX_ROOT_DIR=\"${PROJECT_SOURCE_DIR}\"")
target_link_libraries(hurbex_tests PRIVATE
    Catch2::Catch2WithMain
    hurbex_core hurbex_startup hurbex_notifications hurbex_library hurbex_launch hurbex_sessions hurbex_saves
    hurbex_platform_steam hurbex_platform_epic hurbex_platform_local hurbex_platform_demo hurbex_platform_gog hurbex_platform_ubisoft hurbex_platform_ea hurbex_platform_battlenet hurbex_platform_riot hurbex_platform_hoyoplay hurbex_platform_rockstar hurbex_platform_xbox
    hurbex_platform_showcase
    hurbex_adapter_sqlite hurbex_adapter_images hurbex_export hurbex_journal hurbex_photos hurbex_metadata hurbex_adapter_http hurbex_ui_logic hurbex_update hurbex_gamepad
    unofficial::sqlite3::sqlite3 # test_sqlite_schema.cpp builds "old" databases directly
    yyjson::yyjson) # test_export.cpp reads the exported JSON back
if(WIN32)
    # Windows adapters tested for real (folder watcher on a temporary folder).
    target_sources(hurbex_tests PRIVATE test_live_connection_windows.cpp test_folder_watcher.cpp test_startup_windows.cpp test_sounds_windows.cpp test_elevation_fallback.cpp test_offline_windows.cpp test_update_windows.cpp test_secret_store_windows.cpp test_single_instance_windows.cpp)
    # Two pieces of the application itself, small enough to be tested alone.
    target_sources(hurbex_tests PRIVATE test_background_queue_windows.cpp
        ${PROJECT_SOURCE_DIR}/src/app/BackgroundQueue.cpp ${PROJECT_SOURCE_DIR}/src/app/UiDispatcher.cpp
        test_start_options_windows.cpp ${PROJECT_SOURCE_DIR}/src/app/StartOptions.cpp)
    target_include_directories(hurbex_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/app)
    target_link_libraries(hurbex_tests PRIVATE hurbex_adapter_windows hurbex_adapter_audio ws2_32 bcrypt crypt32)
    target_compile_definitions(hurbex_tests PRIVATE HURBEX_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
endif()
hurbex_set_warnings(hurbex_tests)

# Test names are ASCII only: ctest passes them through the Windows console code page.
include(Catch)
catch_discover_tests(hurbex_tests)
