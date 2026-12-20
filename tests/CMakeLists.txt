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
    test_saves.cpp
    test_sqlite.cpp
    test_demo.cpp
    test_showcase.cpp
    test_game_color.cpp
    test_backdrop.cpp
    test_soft_backdrop.cpp
    test_cover_reflection.cpp
    test_cover_retry.cpp
    test_visuals_gallery.cpp
    test_card_drag.cpp
    test_interface_size.cpp
    test_calendar_labels.cpp
    test_update.cpp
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
    test_notifications.cpp
    test_trouble.cpp
    test_game_folders.cpp
    test_data_erase.cpp
    test_platform_info.cpp
    test_home_filter.cpp
    test_menu_placement.cpp
    test_motion.cpp
    test_home_sheet.cpp
    test_screen_tabs.cpp
    test_home_layout.cpp
    test_hub.cpp
    test_store_links.cpp
    test_covers.cpp
    test_cover_tint.cpp
    test_cover_looks.cpp
    test_switch_game.cpp
    test_cover_images_windows.cpp
    test_export.cpp
    test_share_card_windows.cpp
    test_metadata.cpp
    test_news.cpp
    test_metadata_online_windows.cpp
    test_gamepad.cpp
)
target_include_directories(hurbex_tests PRIVATE fakes)
target_link_libraries(hurbex_tests PRIVATE
    Catch2::Catch2WithMain
    hurbex_core hurbex_startup hurbex_notifications hurbex_library hurbex_launch hurbex_sessions hurbex_saves
    hurbex_platform_steam hurbex_platform_epic hurbex_platform_local hurbex_platform_demo hurbex_platform_gog hurbex_platform_ubisoft hurbex_platform_ea hurbex_platform_battlenet hurbex_platform_riot hurbex_platform_hoyoplay hurbex_platform_rockstar hurbex_platform_xbox
    hurbex_platform_showcase
    hurbex_adapter_sqlite hurbex_adapter_images hurbex_export hurbex_metadata hurbex_news hurbex_adapter_http hurbex_ui_logic hurbex_update hurbex_hub hurbex_gamepad
    unofficial::sqlite3::sqlite3 # test_sqlite_schema.cpp builds "old" databases directly
    yyjson::yyjson) # test_export.cpp reads the exported JSON back
if(WIN32)
    # Windows adapters tested for real (folder watcher on a temporary folder).
    target_sources(hurbex_tests PRIVATE test_folder_watcher.cpp test_startup_windows.cpp test_sounds_windows.cpp test_elevation_fallback.cpp test_offline_windows.cpp test_update_windows.cpp test_rss_parser.cpp)
    target_link_libraries(hurbex_tests PRIVATE hurbex_adapter_windows hurbex_adapter_audio hurbex_adapter_rss)
    target_compile_definitions(hurbex_tests PRIVATE HURBEX_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
endif()
hurbex_set_warnings(hurbex_tests)

# Test names are ASCII only: ctest passes them through the Windows console code page.
include(Catch)
catch_discover_tests(hurbex_tests)
