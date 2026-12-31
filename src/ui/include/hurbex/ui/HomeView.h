#pragma once
// The few things of the home screen that data bindings cannot do on their own:
// animating the ambient colour, scrolling the grid to the selected card, and
// giving the keyboard focus to the search box.
//
// It is still the View (MVVM): it only touches RmlUi elements, never a service.
// HomeViewModel calls it through the IHomeView interface, so the view-model
// stays independent from the elements of home.rml.

#include "hurbex/ui/Backdrop.h"
#include "hurbex/ui/HomeViewModel.h"

#include <RmlUi/Core/EventListener.h>

#include <RmlUi/Core/Types.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Rml {
class ElementDocument;
}

namespace hurbex {

class HomeView final : public IHomeView, private Rml::EventListener {
public:
    explicit HomeView(Rml::ElementDocument& document);
    ~HomeView() override;
    HomeView(const HomeView&) = delete;
    HomeView& operator=(const HomeView&) = delete;

    void showAmbient(Rgb colour, float seconds) override;
    void showBackdrop(const std::string& bannerUtf8, float seconds) override;
    void revealSelected() override;
    void focusSearch(bool focus) override;
    void focusNewCollection() override;
    void placeMenu(float x, float y, bool atSelectedCard) override;
    void afterNextUpdate(std::function<void()> work) override { later_.push_back(std::move(work)); }
    void later(float seconds, std::function<void()> work) override;
    // To call last, just before the frame is drawn: when nothing moves the main loop sleeps, and
    // without this the work of later() would wait for the next move of the mouse.
    void requestTimedFrame();
    [[nodiscard]] int gridColumns() const override;
    void glideAfterDrop(std::function<void()> reorder, std::function<void()> settled) override;

    // To call after Rml::Context::Update(): the cards created by the data bindings
    // exist only from then on, so the scrolling asked by revealSelected() happens here.
    void afterUpdate();

    // Told how many friends fit in the column on the right each time it changes.
    void setOnFriendsRoom(std::function<void(int)> told) { friendsRoomTold_ = std::move(told); }

    // Told how many books fit on the shelf (Shelf.h) each time it changes.
    void setOnShelfRoom(std::function<void(int)> told) { shelfRoomTold_ = std::move(told); }

    // Where the pictures of the games are (UTF-8): those no longer used leave the memory once Home
    // is still (PictureMemory.h). Not told: they all stay.
    void setPicturesFolder(std::string folderUtf8) { picturesFolder_ = std::move(folderUtf8); }
    // Called then: the graphics driver keeps the freed memory for itself until it is asked for it.
    void setOnPicturesFreed(std::function<void()> freed) { picturesFreed_ = std::move(freed); }

    // Stops listening to the document. To call before Rml::Shutdown(), which destroys the
    // document: the destructor would otherwise touch it after it is gone (crash on exit).
    void detach();

private:
    Rml::ElementDocument& document_;
    bool attached_ = true;
    bool revealPending_ = false;
    bool focusCollectionPending_ = false;
    bool focusSearchPending_ = false;
    bool menuPending_ = false, menuAtSelected_ = false;
    float menuX_ = 0, menuY_ = 0;
    std::vector<std::function<void()>> later_;
    struct Timed {
        double at = 0; // RmlUi clock, in seconds
        std::function<void()> work;
    };
    std::vector<Timed> timed_; // kept in time order
    float cardsScale_ = 0;      // scale last given to the carousel (#cards)
    BackdropLayers backdrop_;   // which of #backdrop-0 / #backdrop-1 shows the banner (Backdrop.h)
    void settleBackdrop(int layer);
    // The game's colour and the vignette, or the banner's shade (home.rml): only what is seen.
    void showBehindBanner(bool banner, float seconds);
    std::uint64_t behindChanges_ = 0; // a later change cancels the end of an earlier one
    void freePicturesAtRest(); // a while after the last move; asked at each move
    void waitForRest(double seconds);
    void freePictures();
    std::string picturesFolder_;
    std::function<void()> picturesFreed_;
    double lastMove_ = 0;      // RmlUi clock
    bool restPending_ = false;
    void fitCarousel();
    void fitShelf(); // the same for the shelf
    int shelfRoom_ = 0;
    float shelfScale_ = 0; // scale last given to #books, 0 when the shelf is not shown
    std::function<void(int)> shelfRoomTold_;
    void fitFriends(); // the friends' column: as many as the height allows, none in a narrow window
    int friendsRoom_ = -1;
    std::function<void(int)> friendsRoomTold_;
    // Toolbar on one line: hides the dice's label and the counter when it would wrap.
    bool fitToolbar(); // true when it changed the toolbar
    bool tight_ = false;
    float tightWidth_ = 0, tightContent_ = 0; // toolbar width and left content when tightened

    // Cards leaning toward the mouse (HomeSheet.h, cardTilt), with "Full" animations only.
    void ProcessEvent(Rml::Event& event) override;
    void untilt();
    Rml::ObserverPtr<Rml::Element> tilted_; // card (.cv or .tile) leaning now

    // A card moved with the mouse (CardDrag.h): it follows the mouse while held, then every
    // card glides from its old place to its new one.
    void pickUp(Rml::Event& event);
    void follow(Rml::Event& event);
    void glide();
    Rml::ObserverPtr<Rml::Element> held_; // the card under the mouse button
    bool heldInCarousel_ = false;
    int heldPos_ = 0;                     // its place in the carousel when picked up
    Rml::String heldGame_;
    Rml::Vector2f dragStart_;             // mouse, in pixels
    Rml::Vector2f dragMove_;              // mouse move since, in dp (of the carousel or the grid)
    bool glidePending_ = false;
    std::function<void()> reorder_, settled_;
};

} // namespace hurbex
