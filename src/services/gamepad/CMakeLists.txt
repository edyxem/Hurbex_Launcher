# Controllers: buttons turned into actions, list of controllers (copies hidden), low battery.
# The controllers themselves are read by src/adapters/gamepad_sdl (port IGamepads).
hurbex_module(hurbex_gamepad SOURCES GamepadService.cpp DEPS hurbex_core)
