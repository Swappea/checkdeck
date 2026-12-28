// Where a window is, and the sums about it. No X-Plane in here.
#pragma once
#include <string>

struct Box {
    int l, t, r, b;                 // up is more
    bool operator==(const Box &o) const { return l == o.l && t == o.t && r == o.r && b == o.b; }
};
Box moved(const Box &from, int dx, int dy);          // to the right, and up
// Where a window goes when X-Plane is wide x high now and was wasHigh then: as far from the top
// left corner as it was, but all of it on the screen, smaller if it has to be.
Box placeOn(const Box &was, int wasHigh, int wide, int high);
// What the page asks of its window; -1 is anything else. X-Plane hands the word over as JSON,
// with a line break after it.
enum Hold { Drop, Drag, Corner, Right, Bottom, Left, Fits };
int windowWord(const std::string &json);
// The window pulled by its corner or an edge, dx to the right and dy up.
constexpr int kLeastWide = 400, kLeastHigh = 320, kMostWide = 1100, kMostHigh = 1600;
Box pulled(const Box &from, int hold, int dx, int dy);
