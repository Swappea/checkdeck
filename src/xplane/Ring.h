// The ring around the control we look at: drawn over the picture, and in VR, where nothing can be
// drawn over it, as an object in the cockpit.
#pragma once
#include "Banner.h"
#include "Look.h"

#include <XPLMDisplay.h>
#include <XPLMInstance.h>
#include <XPLMScenery.h>

#include <vector>

// Its window covers the screen but takes no clicks, and is only there while there is a ring in it.
class RingWindow : OnlyOne {
public:
    RingWindow(const Cockpit &cockpit, const Look &look, const Checklist &list, const Banner &banner)
        : cockpit_(cockpit), look_(look), list_(list), banner_(banner) {}
    void show(bool want);           // or take it away

private:
    void draw(XPLMWindowID w) const;

    const Cockpit &cockpit_;
    const Look &look_;
    const Checklist &list_;
    const Banner &banner_;
    XPLMWindowID window_ = nullptr;
};

class RingInVr : OnlyOne {
public:
    RingInVr(const Cockpit &cockpit, const Look &look, const Checklist &list) : cockpit_(cockpit), look_(look), list_(list) {}
    void show();
    void drop();                    // the rings
    void unload();                  // and what they are made of
    bool shown() const { return !rings_.empty(); }

private:
    bool load();
    void make(const Item &item);

    const Cockpit &cockpit_;
    const Look &look_;
    const Checklist &list_;
    XPLMObjectRef object_ = nullptr;
    bool tried_ = false;
    std::vector<XPLMInstanceRef> rings_;
    int of_ = -1;                   // the item they are for
};
