// A cockpit for the tests, with a head that can sway.
#pragma once
#include "Cockpit.h"

class MadeUpCockpit final : public Cockpit {
public:
    bool headset() const override { return inVr; }
    bool inside() const override { return in; }
    void goInside() override { asked = true; if (opensAtOnce) in = true; }
    bool onGround() const override { return ground; }
    Pose pose() const override {
        Pose p = head;
        if (in) p.the += frames > turnedAt ? sway : 0; else { p.psi = 222; p.the = 33; }        // the camera out there
        return p;
    }
    void moveTo(const Pose &p) override { ++moves; head.x = p.x; head.y = p.y; head.z = p.z; head.fov = p.fov; }
    void turnTo(double psi, double the) override { ++moves; turnedOutside |= !in; head.psi = psi; head.the = the; turnedAt = frames; }
    void zoomTo(double fov) override { ++moves; head.fov = fov; }
    double now() const override { return time; }
    int frame() const override { return frames; }
    void wake() override { ++wakes; }

    Pose head{-0.3, 1.2, -1, 0, -5, 70};
    double time = 100, sway = 0;              // the sway shows from the frame after a write on, as in X-Plane
    int frames = 100, turnedAt = 0, moves = 0, wakes = 0;
    bool in = true, inVr = false, ground = true, opensAtOnce = false, asked = false, turnedOutside = false;
};
