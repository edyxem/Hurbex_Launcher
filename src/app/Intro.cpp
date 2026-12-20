#include "Intro.h"

#include "RmlUi_Backend.h"
#include "WindowSleep.h"
#include "hurbex/adapters/SdlGamepads.h"
#include "hurbex/ui/ElementVideo.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/EventListener.h>

#include <windows.h>

#include <malloc.h>

#include <atomic>
#include <chrono>
#include <map>
#include <thread>

namespace hurbex::app {
namespace {

using Clock = std::chrono::steady_clock;
constexpr auto kLongest = std::chrono::seconds(30);       // a safety: the intro never holds Hurbex longer
constexpr auto kNoPicture = std::chrono::seconds(3);      // no new picture for that long: the video is stuck
constexpr GamepadButtonMask kSkipButtons = maskOf(GamepadButton::South) | maskOf(GamepadButton::East) |
                                           maskOf(GamepadButton::Menu) | maskOf(GamepadButton::View);

// A key or a click on the intro skips it.
class SkipOnPress final : public Rml::EventListener {
public:
    void ProcessEvent(Rml::Event&) override { pressed = true; }
    bool pressed = false;
};

void drawFrame(Rml::Context& context) {
    context.Update();
    Backend::BeginFrame();
    context.Render();
    Backend::PresentFrame();
}

// The pictures and the decoder used a lot of memory: what they left empty goes back to Windows.
void frameMemoryBack() {
    (void)_heapmin();
    HeapCompact(GetProcessHeap(), 0);
}

} // namespace

bool playIntro(Rml::Context& context, const std::string& screenFile, const std::filesystem::path& video, bool sound,
               IVideoPlayer& player) {
    std::error_code error;
    if (!std::filesystem::exists(video, error)) {
        return true; // no intro shipped: straight to the logo
    }
    Rml::ElementDocument* doc = context.LoadDocument(screenFile);
    if (doc == nullptr) {
        return true;
    }
    auto* picture = dynamic_cast<ElementVideo*>(doc->GetElementById("intro-video"));
    SkipOnPress skip;
    doc->AddEventListener(Rml::EventId::Keydown, &skip);
    doc->AddEventListener(Rml::EventId::Mousedown, &skip);
    doc->Show();
    bool windowOpen = Backend::ProcessEvents(&context, nullptr, false); // the window's real size first
    drawFrame(context); // black at once: the first frame comes before the video is decoded

    if (picture != nullptr && windowOpen && player.play(video, sound, context.GetDimensions().x, context.GetDimensions().y)) {
        // A button already held when Hurbex starts (launched from a controller) does not skip it:
        // only a new press does. The reader tells the buttons on its own thread.
        std::atomic_bool padPressed = false;
        std::map<GamepadId, GamepadButtonMask> before;
        SdlGamepads gamepads; // stopped at the end of this block, before `before` goes
        gamepads.start({.connected = [](const GamepadInfo&) {},
                        .disconnected = [&before](GamepadId id) { before.erase(id); },
                        .powerChanged = [](GamepadId, GamepadPower, int) {},
                        .buttons = [&before, &padPressed](GamepadId id, GamepadButtonMask held) {
                            const auto [known, first] = before.try_emplace(id, held);
                            if (!first && (held & ~known->second & kSkipButtons) != 0) {
                                padPressed = true;
                            }
                            known->second = held;
                        }});
        Backend::SetReuseTextures(true); // one texture for the whole video
        const auto start = Clock::now();
        auto lastPicture = start;
        VideoFrame frame;
        while (true) {
            windowOpen = Backend::ProcessEvents(&context, nullptr, false);
            if (!windowOpen || skip.pressed) {
                break;
            }
            if (padPressed.exchange(false) && isInFront(nullptr)) {
                break;
            }
            const auto now = Clock::now();
            if (player.nextFrame(frame)) {
                picture->setFrame(frame);
                lastPicture = now;
                drawFrame(context);
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(4)); // between two pictures (24 a second)
            }
            if (player.finished() || now - lastPicture > kNoPicture || now - start > kLongest) {
                break;
            }
        }
    }
    player.stop();
    doc->RemoveEventListener(Rml::EventId::Keydown, &skip);
    doc->RemoveEventListener(Rml::EventId::Mousedown, &skip);
    doc->Close();
    context.Update(); // the document leaves now, before the logo comes
    Backend::SetReuseTextures(false);
    frameMemoryBack();
    return windowOpen;
}

} // namespace hurbex::app
