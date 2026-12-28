// The window that takes the pilot's clicks while a control is being placed, so that they do not
// move a switch.
#pragma once
#include "Banner.h"
#include "Pick.h"

#include <XPLMDisplay.h>

class PickWindow : OnlyOne {
public:
    PickWindow(const Pick &pick, const Banner &banner, void (*clicked)(double x, double y, double width, double height))
        : pick_(pick), banner_(banner), clicked_(clicked) {}
    void show();                    // or take it away, whichever is right now

private:
    void draw(XPLMWindowID w) const;
    void click(XPLMWindowID w, int x, int y) const;

    const Pick &pick_;
    const Banner &banner_;
    void (*clicked_)(double x, double y, double width, double height);
    XPLMWindowID window_ = nullptr;
};
