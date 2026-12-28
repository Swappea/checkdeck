// Where the checklist's window goes, inside X-Plane and outside. No X-Plane in here.
#pragma once
#include "Box.h"
#include "Settings.h"

#include <map>
#include <optional>

// Inside: the pilot's place for the window and the size X-Plane had then; and where the window is
// now, if that place did not fit. In a larger X-Plane it goes back there. All of it is counted
// from X-Plane's lower left corner.
class WindowPlace {
public:
    Box open(const Settings &settings, int wide, int high);                  // for a new window: where it was last time, or the usual place
    // X-Plane was made smaller or larger: the whole window has to stay in reach. Nothing: leave it where it is.
    std::optional<Box> fit(const Box &now, int wide, int high, double clock);
    void remember(Settings &settings, const Box &now, int wide, int high) const;
    const Box &mine() const { return got_; }                                 // where we put it last

private:
    Box want_{}, got_{};
    int wantWide_ = 0, wantHigh_ = 0, wide_ = 0, high_ = 0;
    double changed_ = 0;       // when X-Plane's size did
};

// Outside, in pixels. Where it was, if there still is a monitor there. Otherwise a monitor
// X-Plane is not on, if there is one: over the sim it would be gone behind it at the first click.
using Monitors = std::map<int, Box>;
Box placeOutside(const Settings &settings, const Monitors &all, const Monitors &xplanes, double pixels);      // pixels: to one of X-Plane's units
constexpr int kLeastOutside = 200;        // less is no window but what is left of one
