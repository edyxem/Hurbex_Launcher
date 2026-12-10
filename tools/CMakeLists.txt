# Developer tools: small programs that are not shipped with Hurbex.
# Compiled only with -DHURBEX_BUILD_TOOLS=ON. They may talk to Windows directly: they are
# outside the layers of src/ (docs/development.md, Troubleshooting).

if(WIN32)
    find_package(SDL3 CONFIG REQUIRED)
    add_executable(gamepad_probe gamepad_probe/main.cpp)
    target_link_libraries(gamepad_probe PRIVATE SDL3::SDL3 psapi)
    hurbex_set_warnings(gamepad_probe)
endif()
