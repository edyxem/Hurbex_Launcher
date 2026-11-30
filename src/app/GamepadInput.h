#pragma once

#include "hurbex/core/GamepadBinding.h"
#include "hurbex/core/ports/ISystem.h"
#include "hurbex/ui/GamepadNavigation.h"

#include <chrono>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

namespace hurbex::app {

class GamepadInput final {
public:
    // key: translation key; detail: text that replaces "{buttons}" in the translation (may be empty).
    using Notice = std::function<void(std::string_view key, std::string_view detail)>;

    GamepadInput(ISystem& system, Notice notice,
                 std::vector<hurbex::core::GamepadBinding> bindings = hurbex::core::defaultGamepadBindings());

    [[nodiscard]] GamepadButtons poll();

    void setBindings(std::vector<hurbex::core::GamepadBinding> bindings);

private:
    void checkPlayStationController();
    void reportUnboundButtons(unsigned short buttons, std::chrono::steady_clock::time_point now);

    ISystem& system_;
    Notice notice_;
    std::vector<hurbex::core::GamepadBinding> bindings_;
    std::chrono::steady_clock::time_point nextDeviceScan_{};
    bool ds4LaunchAttempted_ = false;
    bool deviceScanFailureReported_ = false;
    bool xinputDeviceReported_ = false;
    std::chrono::steady_clock::time_point nextButtonDiagnostic_{};
};

} // namespace hurbex::app
