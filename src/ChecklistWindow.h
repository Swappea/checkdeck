// The checklist's window for all the rest: shown or not, inside X-Plane or outside, and with the
// frame it should have. No X-Plane in here.
#pragma once
#include "Cockpit.h"
#include "Settings.h"
#include "TwoWindows.h"

class ChecklistWindow : OnlyOne {
public:
    struct Hooks { void (*save)(), (*closing)(); };          // the settings; and what ends with the window
    ChecklistWindow(InsideWindow &inside, OutsideWindow &outside, const Cockpit &cockpit, Settings &settings, const Hooks &hooks)
        : inside_(inside), outside_(outside), cockpit_(cockpit), settings_(settings), hooks_(hooks) {}

    bool shown() const { return inside_.shown() || outside_.shown(); }
    bool isOutside() const { return outside_.shown(); }
    void show(bool want);
    void showSoon() { openAt_ = cockpit_.now() + 2; }        // for the aircraft that was just loaded
    void notSoon() { openAt_ = 0; }
    void moveOutOrIn();
    void everyFrame();

    // In our own frame the page says where the pilot takes hold of it, see Hold in Box.h.
    bool movable() const { return inside_.movable(); }
    int hold() const { return inside_.hold(); }
    void drag(int hold) { inside_.drag(hold); }

    void takeKeys(bool on);
    bool hasKeys() const { return inside_.hasKeys() || outside_.hasKeys(); }
    void remember();                       // its place, for the settings

private:
    bool ownFrame() const { return settings_.ownFrame && !cockpit_.headset(); }       // in VR X-Plane's frame is what one takes hold of
    void openInside() { inside_.open(ownFrame(), cockpit_.headset()); }
    void letKeysGo();
    void goOut();
    void goIn();
    void watchInside();

    InsideWindow &inside_;
    OutsideWindow &outside_;
    const Cockpit &cockpit_;
    Settings &settings_;
    Hooks hooks_;
    double openAt_ = 0;
    double settled_ = 0;                   // just moved out: until then its place means nothing
};
