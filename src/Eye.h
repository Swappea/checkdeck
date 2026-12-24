// Where to put the pilot's head to see a control, and where that control is on
// the screen. Metres and degrees as in sim/graphics/view/pilots_head_*.
#pragma once
#include "Checklist.h"

struct Pose { double x = 0, y = 0, z = 0, psi = 0, the = 0, fov = 60; };

constexpr double kEyeFov = 55;

Pose lookAt(const Item &item, const Vec3 &seat);
Pose blend(const Pose &from, const Pose &to, double t);   // t 0..1, eased, short way round
bool project(const Pose &p, const Vec3 &at, double width, double height, double &x, double &y, double &perMetre);
Vec3 rayAt(const Pose &p, double x, double y, double width, double height);   // from the eye through that point of the screen
// Where two lines of sight cross, "miss" being how far they pass each other. False: nowhere in front.
bool meet(const Pose &a, const Vec3 &alongA, const Pose &b, const Vec3 &alongB, Vec3 &at, double &miss);
Pose aside(const Pose &p, const Vec3 &along);   // a little to the side, for a second look at what is there
double apart(const Pose &a, const Pose &b);
