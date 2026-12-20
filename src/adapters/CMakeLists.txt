# Adaptateurs = les accès techniques (Windows, SQLite, réseau, audio…).
# Chacun implémente un port du cœur ; on peut le remplacer sans toucher au reste.
add_subdirectory(sqlite)
if(WIN32)
    add_subdirectory(windows)
    add_subdirectory(http)
    add_subdirectory(rss)
    add_subdirectory(images)
    add_subdirectory(video)
    add_subdirectory(audio)
    add_subdirectory(presentmon)
    add_subdirectory(discord)
    add_subdirectory(gamepad_sdl)
endif()
