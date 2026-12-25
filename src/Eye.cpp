#include "Eye.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace {
constexpr double kRad = 3.14159265358979323846 / 180;
Vec3 sub(const Vec3 &a, const Vec3 &b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
double len(const Vec3 &v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }
double turnTo(double from, double to) { return std::remainder(to - from, 360.0); }
void turn(double &a, double &b, double degrees) {
    const double c = std::cos(degrees * kRad), s = std::sin(degrees * kRad), was = a;
    a = was * c - b * s;
    b = was * s + b * c;
}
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

Pose aimed(const Pose &p) {
    // The middle of the picture, seen from the head. Then the head's angles that bring it there.
    const double r = p.right * kRad, u = p.up * kRad, up = std::sin(u), right = std::cos(u) * std::sin(r), depth = std::cos(u) * std::cos(r);
    const double the = std::asin(std::clamp(std::sin(p.the * kRad) / std::max(std::hypot(up, depth), 0.001), -1.0, 1.0)) - std::atan2(up, depth);
    Pose q = p;
    q.the = std::clamp(the / kRad, -89.0, 89.0);
    q.psi = std::fmod(p.psi - std::atan2(right, depth * std::cos(the) - up * std::sin(the)) / kRad + 720, 360);
    return q;
}

double unswayed(double read, double given, double shown) {
    const double sway = shown - given;
    return std::fabs(sway) < 3 ? read - sway : read;       // about half a degree for each g. More, or not a number, is something else
}

Pose blend(const Pose &a, const Pose &b, double t) {
    t = std::clamp(t, 0.0, 1.0);
    t = t * t * (3 - 2 * t);
    Pose p = a;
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
    double right = d.x * std::cos(a) + d.z * std::sin(a);
    const double ahead = d.x * std::sin(a) - d.z * std::cos(a);
    double up = d.y * std::cos(b) - ahead * std::sin(b);
    double depth = d.y * std::sin(b) + ahead * std::cos(b);
    turn(right, depth, p.right);
    turn(up, depth, p.up);
    turn(right, up, p.roll);
    if (depth < 0.02) return false;
    perMetre = w / 2 / std::tan(p.fov / 2 * kRad) / depth;
    x = w / 2 + right * perMetre;
    y = h / 2 + up * perMetre;
    return true;
}

Vec3 rayAt(const Pose &p, double x, double y, double w, double h) {
    const double a = p.psi * kRad, b = p.the * kRad, f = w / 2 / std::tan(p.fov / 2 * kRad);
    double right = (x - w / 2) / f, up = (y - h / 2) / f, depth = 1;
    turn(right, up, -p.roll);
    turn(up, depth, -p.up);
    turn(right, depth, -p.right);
    const double ahead = depth * std::cos(b) - up * std::sin(b);
    const Vec3 d{right * std::cos(a) + ahead * std::sin(a), up * std::cos(b) + depth * std::sin(b), right * std::sin(a) - ahead * std::cos(a)};
    const double n = len(d);
    return {d.x / n, d.y / n, d.z / n};
}

bool meet(const Pose &a, const Vec3 &u, const Pose &b, const Vec3 &v, Vec3 &at, double &miss) {
    const Vec3 w{a.x - b.x, a.y - b.y, a.z - b.z};
    auto dot = [](const Vec3 &p, const Vec3 &q) { return p.x * q.x + p.y * q.y + p.z * q.z; };
    const double uv = dot(u, v), uw = dot(u, w), vw = dot(v, w), d = 1 - uv * uv;
    if (d < 1e-5) return false;                 // looking the same way: they could cross anywhere
    const double s = (uv * vw - uw) / d, t = (vw - uv * uw) / d;
    if (s < 0.05 || t < 0.05 || s > 5) return false;
    const Vec3 p{a.x + u.x * s, a.y + u.y * s, a.z + u.z * s}, q{b.x + v.x * t, b.y + v.y * t, b.z + v.z * t};
    at = {(p.x + q.x) / 2, (p.y + q.y) / 2, (p.z + q.z) / 2};
    miss = len(sub(p, q));
    return true;
}

// Towards the middle of the aircraft, where there is room, and turned so that what is
// about half a metre along that line stays in view.
Pose aside(const Pose &p, const Vec3 &along) {
    const double a = p.psi * kRad, step = p.x * std::cos(a) > 0 ? -0.16 : 0.16;
    Pose q = p;
    q.x += std::cos(a) * step;
    q.z += std::sin(a) * step;
    const Vec3 to = sub({p.x + along.x * 0.6, p.y + along.y * 0.6, p.z + along.z * 0.6}, {q.x, q.y, q.z});
    const bool ahead = std::hypot(to.x, to.z) > 0.15;
    if (ahead) q.psi = std::fmod(std::atan2(to.x, -to.z) / kRad + 360, 360);
    q.the = std::asin(std::clamp(to.y / std::max(len(to), 0.001), -1.0, 1.0)) / kRad;
    q = aimed(q);
    if (!ahead) q.psi = p.psi;
    return q;
}

double apart(const Pose &a, const Pose &b) {
    return len(sub({a.x, a.y, a.z}, {b.x, b.y, b.z})) +
           (std::fabs(turnTo(a.psi, b.psi)) + std::fabs(a.the - b.the)) / 100;
}

int ringShape(double radius, bool good) {
    const int sizes = int(std::size(kRings));
    int k = 0;
    while (k + 1 < sizes && kRings[k] < radius * 0.95) ++k;
    return k + (good ? sizes : 0);
}

Pose ringAt(const Vec3 &at, const Vec3 &eye, double radius) {
    const Vec3 f = sub(at, eye);
    const double n = std::max(len(f), 0.001), before = std::min(0.006 + radius * 0.55, n / 2);        // or the panel it leans over hides half of it
    Pose p;
    p.x = at.x - f.x / n * before; p.y = at.y - f.y / n * before; p.z = at.z - f.z / n * before;
    p.psi = std::atan2(f.x, -f.z) / kRad;
    p.the = std::asin(std::clamp(f.y / n, -1.0, 1.0)) / kRad;
    return p;
}
