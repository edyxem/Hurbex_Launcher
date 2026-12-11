# Controllers with SDL3 (zlib licence, only its controller part is started): port IGamepads.
# The only module of Hurbex that includes SDL.
find_package(SDL3 CONFIG REQUIRED)
hurbex_module(hurbex_adapter_gamepad_sdl
    SOURCES SdlGamepads.cpp
    DEPS hurbex_core
    PRIVATE_DEPS SDL3::SDL3)
