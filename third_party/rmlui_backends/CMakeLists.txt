# Backend officiel RmlUi 6.3 « Win32_DX11 » (MIT, voir LICENSE.txt), copié tel quel
# depuis https://github.com/mikke89/RmlUi/tree/6.3/Backends. Ne pas modifier :
# si un changement est nécessaire, le faire dans src/app ou src/adapters.
add_library(hurbex_rmlui_backend STATIC
    RmlUi_Backend_Win32_DX11.cpp
    RmlUi_Platform_Win32.cpp
    RmlUi_Renderer_DX11.cpp
)
target_include_directories(hurbex_rmlui_backend PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" PRIVATE "${Stb_INCLUDE_DIR}")
target_compile_definitions(hurbex_rmlui_backend PRIVATE RMLUI_USE_STB_IMAGE_LOADER)
target_link_libraries(hurbex_rmlui_backend PUBLIC RmlUi::RmlUi d3d11.lib dxgi.lib d3dcompiler.lib
    PRIVATE hurbex_ui_logic) # SmoothEdges.h
if(MSVC)
    target_compile_options(hurbex_rmlui_backend PRIVATE /utf-8 /W0)
endif()
