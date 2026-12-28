// The pilot's head, read and moved without the sway X-Plane puts on it. No X-Plane in here.
#pragma once
#include "Cockpit.h"

// Where the view has to come back to. steady: its pitch is without the sway.
struct Home { Pose pose; bool steady = false; };

class Head : OnlyOne {
public:
    explicit Head(Cockpit &cockpit) : cockpit_(cockpit) {}
    Pose read() const { return cockpit_.pose(); }
    void write(const Pose &p);
    // Takes the sway out of a home that was read, once: only in the frames right after a write can it be told.
    void steady(Home &home) const;
    void forget() { gaveAt_ = kLongAgo; }      // what was written last says nothing about the next home

private:
    static constexpr int kLongAgo = -9;
    Cockpit &cockpit_;
    double gave_ = 0;              // the pitch it was last given, and in which frame
    int gaveAt_ = kLongAgo;
};
