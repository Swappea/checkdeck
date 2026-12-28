// The checklist outside X-Plane. X-Plane 12.4.5 draws a browser window that is moved out as if it
// were as large as the sim: stretched, and most of it cut off. It draws a cockpit device right, so
// outside we are one.
#pragma once
#include "Settings.h"
#include "TwoWindows.h"

#include <XPLMDisplay.h>

#include <string>

class RealOutside final : public OutsideWindow {
public:
    RealOutside(Settings &settings, std::string (*address)()) : settings_(settings), address_(address) {}

    bool make() override;
    void show() override;
    void hide() override;
    bool shown() const override;
    bool movedIn() const override;
    bool closeAsked() override;
    void fit() override;
    void remember() override;
    void takeKeys() override;
    bool hasKeys() const override;

    void tell(const std::string &more);       // the page again, with what is new in its address
    void end();                               // everything of it

private:
    void tellSize();

    Settings &settings_;
    std::string (*address_)();
    XPLMAvionicsID device_ = nullptr;
    int left_ = 0, top_ = 0;                  // where show() puts it
    int madeWide_ = 0, madeHigh_ = 0;         // the device
    int wide_ = 0, high_ = 0;                 // the size its page was last told
};
