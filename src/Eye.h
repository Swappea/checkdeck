// Where to put the pilot's head to see a control, and where that control is on
// the screen. Metres and degrees as in sim/graphics/view/pilots_head_*.
#pragma once
#include "Checklist.h"

struct Pose { double x = 0, y = 0, z = 0, psi = 0, the = 0, fov = 60; };

constexpr double kEyeFov = 55;

Pose lookAt(const Item &item, const Vec3 &seat);
Pose blend(const Pose &from, const Pose &to, double t);   // t 0..1, eased, short way round
bool project(const Pose &p, const Vec3 &at, double width, double height, double &x, double &y, double &perMetre);
double apart(const Pose &a, const Pose &b);
