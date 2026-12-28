// The cockpit as X-Plane has it: its datarefs for the view.
#pragma once
#include "Cockpit.h"

#include <XPLMDataAccess.h>

class RealCockpit final : public Cockpit {
public:
    explicit RealCockpit(void (*wake)()) : wake_(wake) {}
    void find();                    // the datarefs, once X-Plane has started us

    bool headset() const override;
    bool inside() const override;
    void goInside() override;
    bool onGround() const override;
    Pose pose() const override;
    void moveTo(const Pose &p) override;
    void turnTo(double psi, double the) override;
    void zoomTo(double fov) override;
    double now() const override;
    int frame() const override;
    void wake() override { wake_(); }

private:
    void (*wake_)();
    XPLMDataRef x_{}, y_{}, z_{}, psi_{}, the_{}, fov_{}, right_{}, up_{}, roll_{}, type_{}, ground_{}, vr_{};
};
