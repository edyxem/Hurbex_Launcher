// gamepad_probe: trial of SDL3's gamepad part before it goes into Hurbex (v1.0.1).
//
// It answers the questions of the trial:
//   - does SDL read the controllers on a thread of its own, without any SDL window?
//   - which controllers are recognised, with which name, family, labels and battery?
//   - how much memory and CPU does it cost, and what comes back when it stops (Hurbex asleep)?
//
// Usage (console):
//   gamepad_probe                  until Ctrl+C, SDL waits for events (--mode=wait)
//   gamepad_probe --mode=poll      reads the controllers 30 times a second, as Hurbex would
//   gamepad_probe --seconds=60     stops by itself after 60 s (for the measures)
//
// Not shipped with Hurbex: compiled only with -DHURBEX_BUILD_TOOLS=ON.

#include <SDL3/SDL.h>

#include <Windows.h>
#include <psapi.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <thread>

namespace {

std::atomic<bool> g_stop{false};

BOOL WINAPI onConsoleClose(DWORD) {
    g_stop = true;
    return TRUE; // handled: the program ends by itself and prints its summary
}

struct Memory {
    double privateMb = 0.0;    // memory that belongs to the process only
    double workingSetMb = 0.0; // memory in RAM right now (what the Task Manager shows)
};

Memory memoryNow() {
    PROCESS_MEMORY_COUNTERS_EX counters{};
    counters.cb = sizeof(counters);
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
                         sizeof(counters));
    constexpr double mb = 1024.0 * 1024.0;
    return {static_cast<double>(counters.PrivateUsage) / mb, static_cast<double>(counters.WorkingSetSize) / mb};
}

// CPU time used by the whole process so far, in seconds (all threads, user + kernel).
double cpuSeconds() {
    FILETIME creation{}, exit{}, kernel{}, user{};
    GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user);
    const auto toTicks = [](const FILETIME& time) {
        return (static_cast<unsigned long long>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
    };
    return static_cast<double>(toTicks(kernel) + toTicks(user)) / 10'000'000.0; // 100 ns ticks
}

void printMemory(const char* when) {
    const Memory memory = memoryNow();
    std::printf("[memory] %-28s private %6.1f MB   in RAM %6.1f MB\n", when, memory.privateMb, memory.workingSetMb);
}

const char* powerText(SDL_PowerState state) {
    switch (state) {
    case SDL_POWERSTATE_ON_BATTERY: return "on battery";
    case SDL_POWERSTATE_NO_BATTERY: return "no battery (wired)";
    case SDL_POWERSTATE_CHARGING: return "charging";
    case SDL_POWERSTATE_CHARGED: return "charged";
    case SDL_POWERSTATE_UNKNOWN: return "unknown";
    default: return "error";
    }
}

const char* connectionText(SDL_JoystickConnectionState state) {
    switch (state) {
    case SDL_JOYSTICK_CONNECTION_WIRED: return "wired";
    case SDL_JOYSTICK_CONNECTION_WIRELESS: return "wireless";
    case SDL_JOYSTICK_CONNECTION_UNKNOWN: return "unknown";
    default: return "invalid";
    }
}

const char* labelText(SDL_GamepadButtonLabel label) {
    switch (label) {
    case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
    case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
    case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
    case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "Cross";
    case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "Circle";
    case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return "Square";
    case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return "Triangle";
    default: return "?";
    }
}

void printBattery(SDL_Gamepad* gamepad) {
    int percent = -1;
    const SDL_PowerState state = SDL_GetGamepadPowerInfo(gamepad, &percent);
    std::printf("          battery: %s, %s\n", powerText(state),
                percent >= 0 ? (std::to_string(percent) + " %").c_str() : "percentage not given");
}

void describe(SDL_Gamepad* gamepad) {
    const SDL_GamepadType type = SDL_GetGamepadType(gamepad);
    const char* name = SDL_GetGamepadName(gamepad);
    const char* path = SDL_GetGamepadPath(gamepad);
    std::printf("[added]   #%u \"%s\"\n", static_cast<unsigned>(SDL_GetGamepadID(gamepad)), name ? name : "?");
    std::printf("          family: %s   vendor:product %04X:%04X   %s\n",
                SDL_GetGamepadStringForType(type) ? SDL_GetGamepadStringForType(type) : "unknown",
                SDL_GetGamepadVendor(gamepad), SDL_GetGamepadProduct(gamepad),
                connectionText(SDL_GetGamepadConnectionState(gamepad)));
    std::printf("          labels: bottom=%s right=%s left=%s top=%s\n",
                labelText(SDL_GetGamepadButtonLabel(gamepad, SDL_GAMEPAD_BUTTON_SOUTH)),
                labelText(SDL_GetGamepadButtonLabel(gamepad, SDL_GAMEPAD_BUTTON_EAST)),
                labelText(SDL_GetGamepadButtonLabel(gamepad, SDL_GAMEPAD_BUTTON_WEST)),
                labelText(SDL_GetGamepadButtonLabel(gamepad, SDL_GAMEPAD_BUTTON_NORTH)));
    std::printf("          path: %s\n", path ? path : "?");
    printBattery(gamepad);
}

void handle(const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_JOYSTICK_ADDED:
        // A device that SDL sees but cannot read as a gamepad (no mapping): the "unknown" case.
        if (!SDL_IsGamepad(event.jdevice.which)) {
            char guid[64] = {};
            SDL_GUIDToString(SDL_GetJoystickGUIDForID(event.jdevice.which), guid, sizeof(guid));
            const char* name = SDL_GetJoystickNameForID(event.jdevice.which);
            std::printf("[unknown] \"%s\" seen as a joystick without a mapping (GUID %s)\n", name ? name : "?", guid);
        }
        break;
    case SDL_EVENT_GAMEPAD_ADDED:
        if (SDL_Gamepad* gamepad = SDL_OpenGamepad(event.gdevice.which)) {
            describe(gamepad);
        } else {
            std::printf("[error]   cannot open gamepad #%u: %s\n", static_cast<unsigned>(event.gdevice.which),
                        SDL_GetError());
        }
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        std::printf("[removed] #%u\n", static_cast<unsigned>(event.gdevice.which));
        if (SDL_Gamepad* gamepad = SDL_GetGamepadFromID(event.gdevice.which)) {
            SDL_CloseGamepad(gamepad);
        }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: {
        SDL_Gamepad* gamepad = SDL_GetGamepadFromID(event.gbutton.which);
        const auto button = static_cast<SDL_GamepadButton>(event.gbutton.button);
        std::printf("[button]  #%u %s (label %s)\n", static_cast<unsigned>(event.gbutton.which),
                    SDL_GetGamepadStringForButton(button),
                    gamepad ? labelText(SDL_GetGamepadButtonLabel(gamepad, button)) : "?");
        break;
    }
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
        // Only the moves past half of the course, as the navigation will use them.
        static int lastSign[SDL_GAMEPAD_AXIS_COUNT] = {};
        const int value = event.gaxis.value;
        const int sign = value > 16000 ? 1 : value < -16000 ? -1 : 0;
        if (event.gaxis.axis < SDL_GAMEPAD_AXIS_COUNT && sign != lastSign[event.gaxis.axis]) {
            lastSign[event.gaxis.axis] = sign;
            if (sign != 0) {
                std::printf("[axis]    #%u %s %s\n", static_cast<unsigned>(event.gaxis.which),
                            SDL_GetGamepadStringForAxis(static_cast<SDL_GamepadAxis>(event.gaxis.axis)),
                            sign > 0 ? "+" : "-");
            }
        }
        break;
    }
    case SDL_EVENT_JOYSTICK_BATTERY_UPDATED:
        std::printf("[battery] #%u %s, %d %%\n", static_cast<unsigned>(event.jbattery.which),
                    powerText(event.jbattery.state), event.jbattery.percent);
        break;
    default:
        break;
    }
}

} // namespace

int main(int argc, char** argv) {
    SetConsoleOutputCP(CP_UTF8); // controller names may have accents
    SetConsoleCtrlHandler(onConsoleClose, TRUE);

    bool poll = false;
    int seconds = 0; // 0: until Ctrl+C
    for (int i = 1; i < argc; ++i) {
        const std::string_view argument = argv[i];
        if (argument == "--mode=poll") {
            poll = true;
        } else if (argument.starts_with("--seconds=")) {
            seconds = std::atoi(argv[i] + 10);
        }
    }
    std::printf("gamepad_probe: SDL %d.%d.%d, mode %s%s\n", SDL_VERSIONNUM_MAJOR(SDL_GetVersion()),
                SDL_VERSIONNUM_MINOR(SDL_GetVersion()), SDL_VERSIONNUM_MICRO(SDL_GetVersion()),
                poll ? "poll (30 per second)" : "wait", seconds > 0 ? "" : " - Ctrl+C to stop");
    printMemory("before SDL");

    double cpuAtStart = 0.0;
    double cpuAtEnd = 0.0;
    const auto started = std::chrono::steady_clock::now();

    // Everything SDL happens on this thread: Hurbex's UI thread will never touch SDL.
    std::jthread sdlThread([&] {
        // Hurbex draws its own window (not an SDL one): SDL must deliver the inputs anyway.
        // Hurbex will check itself that its window is in front.
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5_PLAYER_LED, "0"); // do not change the player lights
        if (!SDL_Init(SDL_INIT_GAMEPAD)) {
            std::printf("[error]   SDL_Init: %s\n", SDL_GetError());
            g_stop = true;
            return;
        }
        printMemory("after SDL_Init(GAMEPAD)");
        cpuAtStart = cpuSeconds();

        auto nextBattery = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (!g_stop) {
            SDL_Event event;
            if (poll) {
                while (SDL_PollEvent(&event)) {
                    handle(event);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(33));
            } else if (SDL_WaitEventTimeout(&event, 1000)) {
                handle(event);
            }
            if (std::chrono::steady_clock::now() >= nextBattery) {
                // Battery read every 30 s (as Hurbex will do), in case no event says it.
                nextBattery += std::chrono::seconds(30);
                int count = 0;
                if (SDL_JoystickID* ids = SDL_GetGamepads(&count)) {
                    for (int i = 0; i < count; ++i) {
                        if (SDL_Gamepad* gamepad = SDL_GetGamepadFromID(ids[i])) {
                            std::printf("[30 s]    #%u\n", static_cast<unsigned>(ids[i]));
                            printBattery(gamepad);
                        }
                    }
                    SDL_free(ids);
                }
            }
            if (seconds > 0 && std::chrono::steady_clock::now() - started >= std::chrono::seconds(seconds)) {
                g_stop = true;
            }
        }
        cpuAtEnd = cpuSeconds();
        printMemory("SDL running, at the end");

        // What Hurbex will do when it falls asleep during a game: give everything back.
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
        printMemory("after SDL_QuitSubSystem");
        SDL_Quit();
        printMemory("after SDL_Quit");
    });
    sdlThread.join();

    const double elapsed =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    const double cpu = cpuAtEnd - cpuAtStart;
    std::printf("[cpu]     %.3f s of CPU in %.0f s = %.3f %% of one core\n", cpu, elapsed,
                elapsed > 0 ? cpu / elapsed * 100.0 : 0.0);
    return 0;
}
