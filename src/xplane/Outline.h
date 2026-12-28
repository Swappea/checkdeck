// What shows of a pull: the outline of the window's new size, and the panel over the page until it
// has drawn itself in that size.
#pragma once
#include "OnlyOne.h"
#include "Pull.h"

#include <XPLMDisplay.h>

class Outline : OnlyOne {
public:
    explicit Outline(const Pull &pull) : pull_(pull) {}
    void show();                    // or take it away, whichever is right now
    void drop();

private:
    void draw() const;

    const Pull &pull_;
    XPLMWindowID window_ = nullptr;
};
