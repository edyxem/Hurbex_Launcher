#pragma once
// Permet aux autres fils (analyse des jeux, fin de partie, réseau) de demander
// un travail au fil de l'interface, qui est le SEUL à toucher RmlUi.

#include <cstdint>
#include <functional>
#include <mutex>
#include <vector>

namespace hurbex {

class UiDispatcher {
public:
    UiDispatcher();

    // Depuis n'importe quel fil : met le travail en file et réveille la boucle.
    void post(std::function<void()> work);
    // The same, for work that usually changes nothing on screen (a question to the server every few
    // seconds): no frame is drawn for it. When something did change, it calls post() itself.
    void postQuiet(std::function<void()> work);

    // Depuis le fil de l'interface, à chaque tour de boucle.
    // Returns true if some work was run (then the screen may have changed), quiet work aside.
    bool drain();

private:
    std::uint32_t uiThreadId_;
    std::mutex mutex_;
    struct Work {
        std::function<void()> run;
        bool quiet = false;
    };
    void add(Work work);
    std::vector<Work> queue_;
};

} // namespace hurbex
