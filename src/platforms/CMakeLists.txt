# Une plateforme = un dossier = un module qui implémente IPlatform (core/ports/IPlatform.h).
# Pour en ajouter une : copier le dossier gog/, renommer, l'ajouter ici et dans
# src/app/Composition.cpp. Rien d'autre ne change.
add_subdirectory(common)
foreach(platform steam epic gog ubisoft ea battlenet xbox riot hoyoplay rockstar local demo showcase)
    add_subdirectory(${platform})
endforeach()

# Cible pratique qui regroupe toutes les plateformes (utilisée par src/app).
add_library(hurbex_platforms INTERFACE)
target_link_libraries(hurbex_platforms INTERFACE
    hurbex_platform_steam hurbex_platform_epic hurbex_platform_gog hurbex_platform_ubisoft
    hurbex_platform_ea hurbex_platform_battlenet hurbex_platform_xbox hurbex_platform_riot
    hurbex_platform_hoyoplay hurbex_platform_rockstar hurbex_platform_local
    hurbex_platform_demo hurbex_platform_showcase)
