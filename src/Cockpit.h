// What looking at a control and placing one need from X-Plane, and nothing more. The plugin gives
// them the real one (xplane/RealCockpit), the tests one of their own.
#pragma once
#include "Eye.h"

class Cockpit {
public:
    Cockpit() = default;
    Cockpit(const Cockpit &) = delete;
    Cockpit &operator=(const Cockpit &) = delete;
    virtual ~Cockpit() = default;

    virtual bool headset() const = 0;      // in VR the view is the pilot's own head: nothing of ours may move it
    virtual bool inside() const = 0;       // the view is that of the 3D cockpit
    virtual void goInside() = 0;           // ask for that view; it may take a moment
    virtual bool onGround() const = 0;

    virtual Pose pose() const = 0;         // the head now. In an outside view the angles are those of the camera out there
    virtual void moveTo(const Pose &p) = 0;               // the place and the zoom, not the angles
    virtual void turnTo(double psi, double the) = 0;      // only while inside
    virtual void zoomTo(double fov) = 0;

    virtual double now() const = 0;        // seconds, that go on while X-Plane is paused
    virtual int frame() const = 0;
    virtual void wake() = 0;               // something moves from now on: run with every frame
};
