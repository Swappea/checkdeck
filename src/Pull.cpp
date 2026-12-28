#include "Pull.h"

#include <algorithm>
#include <cstdlib>

namespace {
constexpr int kStill = 4;       // the first few steps do not count, or a click on a button up there would move the window

// Never so far that there is nothing left to take hold of.
Box carried(const Box &o, int dx, int dy, const Box &screen) {
    const int left = screen.l + 140 - o.r, down = screen.b + 60 - o.t;
    return moved(o, std::clamp(dx, left, std::max(left, screen.r - 140 - o.l)), std::clamp(dy, down, std::max(down, screen.t - o.t)));
}
}

void Pull::start(int hold, int x, int y, const Box &window) {
    x_ = x;
    y_ = y;
    from_ = to_ = window;
    hold_ = hold;
    moved_ = false;
}

Pull::Step Pull::move(int x, int y, const Box &screen) {
    Step step;
    if (!hold_) return step;
    if (!moved_) {
        if (std::abs(x - x_) <= kStill && std::abs(y - y_) <= kStill) return step;
        moved_ = step.began = true;
    }
    if (hold_ > Drag) to_ = pulled(from_, hold_, x - x_, y - y_);
    else step.window = carried(from_, x - x_, y - y_, screen);
    return step;
}

std::optional<Box> Pull::drop(double now) {
    const bool resized = resizing() && !(to_ == from_);
    hold_ = Drop;
    if (!resized) return std::nullopt;
    since_ = now;
    fits_ = 0;
    return cover_ = to_;
}

void Pull::fits(double now) { if (covering() && !fits_) fits_ = now; }

void Pull::everyFrame(double now) {
    if (covering() && ((fits_ && now - fits_ > 0.1) || now - since_ > 0.7)) since_ = fits_ = 0;
}
