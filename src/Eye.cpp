#include "Eye.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr double kRad = 3.14159265358979323846 / 180;
Vec3 sub(const Vec3 &a, const Vec3 &b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
double len(const Vec3 &v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }
double turnTo(double from, double to) { return std::remainder(to - from, 360.0); }
}

Pose lookAt(const Item &item, const Vec3 &seat) {
    Vec3 mid, lo = item.at[0], hi = item.at[0];
    for (const auto &a : item.at) {
        lo = {std::min(lo.x, a.x), std::min(lo.y, a.y), std::min(lo.z, a.z)};
        hi = {std::max(hi.x, a.x), std::max(hi.y, a.y), std::max(hi.z, a.z)};
    }
    mid = {(lo.x + hi.x) / 2, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2};

    Pose p;
    p.fov = item.fov > 0 ? item.fov : kEyeFov;
    Vec3 eye = item.eye;
    if (!item.hasEye) {
        // Straight in front of the panel, or on the line from the seat when the
        // checklist does not say which way it faces. Close enough to read the
        // label, far enough to have every control of the item in view.
        const Vec3 d = item.hasFace ? item.face : sub(seat, mid);
        const double full = std::max(len(d), 0.01);
        const double wide = (len(sub(hi, lo)) / 2 + std::max(0.0, item.ring - 0.02)) / std::tan(p.fov / 2 * kRad) * 2.3;
        const double away = item.hasFace ? std::max(0.42, wide) : std::min(full, std::max(0.42, wide));
        eye = {mid.x + d.x / full * away, mid.y + d.y / full * away, mid.z + d.z / full * away};
    }
    const Vec3 f = sub(mid, eye);
    const double n = std::max(len(f), 0.001);
    p.x = eye.x; p.y = eye.y; p.z = eye.z;
    p.psi = std::atan2(f.x, -f.z) / kRad;
    if (p.psi < 0) p.psi += 360;
    p.the = std::asin(std::clamp(f.y / n, -1.0, 1.0)) / kRad;
    return p;
}

Pose blend(const Pose &a, const Pose &b, double t) {
    t = std::clamp(t, 0.0, 1.0);
    t = t * t * (3 - 2 * t);
    Pose p;
    p.x = a.x + (b.x - a.x) * t;
    p.y = a.y + (b.y - a.y) * t;
    p.z = a.z + (b.z - a.z) * t;
    p.psi = std::fmod(a.psi + turnTo(a.psi, b.psi) * t + 720, 360);
    p.the = a.the + (b.the - a.the) * t;
    p.fov = a.fov + (b.fov - a.fov) * t;
    return p;
}

bool project(const Pose &p, const Vec3 &at, double w, double h, double &x, double &y, double &perMetre) {
    const Vec3 d = sub(at, {p.x, p.y, p.z});
    const double a = p.psi * kRad, b = p.the * kRad;
    const double right = d.x * std::cos(a) + d.z * std::sin(a);
    const double ahead = d.x * std::sin(a) - d.z * std::cos(a);
    const double up = d.y * std::cos(b) - ahead * std::sin(b);
    const double depth = d.y * std::sin(b) + ahead * std::cos(b);
    if (depth < 0.02) return false;
    perMetre = w / 2 / std::tan(p.fov / 2 * kRad) / depth;
    x = w / 2 + right * perMetre;
    y = h / 2 + up * perMetre;
    return true;
}

double apart(const Pose &a, const Pose &b) {
    return len(sub({a.x, a.y, a.z}, {b.x, b.y, b.z})) +
           (std::fabs(turnTo(a.psi, b.psi)) + std::fabs(a.the - b.the)) / 100;
}
