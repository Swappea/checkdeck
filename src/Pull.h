// Moving the window by its top, and pulling it larger by its corner or an edge. Without X-Plane's
// frame nothing does that for us: from the page's "drag" to its "drop" the window follows the
// mouse. No X-Plane in here.
//
// X-Plane stretches the last picture of a page to a new size until the page has drawn itself
// again, some frames later. So a pull only moves an outline. The window gets its size once, and a
// plain panel covers it until the page says that it fits.
#pragma once
#include "Box.h"

#include <optional>

class Pull {
public:
    void start(int hold, int x, int y, const Box &window);
    struct Step { bool began = false; std::optional<Box> window; };          // it is no click any more; and where the window goes
    Step move(int x, int y, const Box &screen);
    std::optional<Box> drop(double now);          // the window's new size, if it was pulled to one
    void letGo() { hold_ = Drop; }                // and nothing comes of it

    void fits(double now);                        // the page has drawn itself in the new size
    void everyFrame(double now);                  // the cover goes, also when the page never said so

    int hold() const { return hold_; }
    bool resizing() const { return hold_ > Drag && moved_; }
    bool covering() const { return since_ != 0; }
    const Box &outline() const { return resizing() ? to_ : cover_; }

private:
    int hold_ = Drop, x_ = 0, y_ = 0;
    bool moved_ = false;
    Box from_{}, to_{}, cover_{};
    double since_ = 0, fits_ = 0;                 // since 0: no cover
};
