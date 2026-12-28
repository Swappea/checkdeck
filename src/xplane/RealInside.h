// The checklist's window in X-Plane: a browser with our page in it.
#pragma once
#include "Outline.h"
#include "WindowPlace.h"
#include "Pull.h"
#include "TwoWindows.h"

#include <XPLMDisplay.h>

#include <optional>
#include <string>

class RealInside final : public InsideWindow {
public:
    struct Hooks { void (*save)(), (*wake)(); std::string (*address)(); };       // address: what the page gets in its own, see forPage in plugin.cpp
    RealInside(Settings &settings, const Hooks &hooks) : settings_(settings), hooks_(hooks) {}

    void open(bool ownFrame, bool headset) override;
    void hide() override;
    void close() override;
    bool there() const override { return window_; }
    bool shown() const override;
    bool ownFrame() const override { return own_; }
    bool forHeadset() const override { return headset_; }
    bool inVr() const override;
    bool movedOut() const override;
    void takeBack() override;
    bool dragged() const override { return pull_.hold() != Drop; }
    void fit() override;
    void remember() override;
    void takeKeys() override;
    void giveKeysBack() override;
    bool hasKeys() const override;

    std::optional<Box> box() const;           // on X-Plane's screen, while it is there
    void tell(const std::string &more);       // the page again, with what is new in its address
    void drag(int hold);                      // see Hold; what the page asks
    int hold() const { return pull_.hold(); }
    bool movable() const;                     // without X-Plane's frame, so we do that
    bool busy() const { return dragged() || pull_.covering(); }
    void everyFrame();                        // follow the mouse
    void end();                               // everything of it

private:
    bool ours() const;                        // on the screen, where its place counts
    void put(const Box &place);
    void dress();                             // what a new window needs besides
    void onFrame(const char *word);

    Settings &settings_;
    Hooks hooks_;
    XPLMWindowID window_ = nullptr;
    bool own_ = false, headset_ = false;      // how it was made
    WindowPlace place_;
    Pull pull_;
    Outline outline_{pull_};
};
