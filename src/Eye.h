// Where to put the pilot's head to see a control, and where that control is on
// the screen. Metres and degrees as in sim/graphics/view/pilots_head_*.
#pragma once
#include "Checklist.h"

struct Pose {
    double x = 0, y = 0, z = 0, psi = 0, the = 0, fov = 60;
    // X-Plane's offsets for a monitor beside, above or tilted against the pilot's line of sight:
    // the picture is turned by these against the head.
    double right = 0, up = 0, roll = 0;
};

constexpr double kEyeFov = 55;

Pose lookAt(const Item &item, const Vec3 &seat);
Pose aimed(const Pose &p);        // the head for which the middle of the picture is where p looks, offsets and all
Pose blend(const Pose &from, const Pose &to, double t);   // t 0..1, eased, short way round
bool project(const Pose &p, const Vec3 &at, double width, double height, double &x, double &y, double &perMetre);
Vec3 rayAt(const Pose &p, double x, double y, double width, double height);   // from the eye through that point of the screen
// Where two lines of sight cross, "miss" being how far they pass each other. False: nowhere in front.
bool meet(const Pose &a, const Vec3 &alongA, const Pose &b, const Vec3 &alongB, Vec3 &at, double &miss);
Pose aside(const Pose &p, const Vec3 &along);   // a little to the side, for a second look at what is there
double apart(const Pose &a, const Pose &b);
double unswayed(double read, double given, double shown);     // a pitch that was read, without the sway between one that was given and what it became

// The ring as a thing in the cockpit, for VR: ring/ring.obj has it in these sizes, first all
// "not set", then all "set". It hangs a little in front of the control and faces the eye.
constexpr double kRings[] = {0.021, 0.035, 0.06, 0.11};
int ringShape(double radius, bool good);
Pose ringAt(const Vec3 &at, const Vec3 &eye, double radius);
