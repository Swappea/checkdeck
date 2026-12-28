// Where the camera goes, what is on the screen then, and where the ring lands.
#include "Eye.h"
#include "check.h"

#include <cmath>

namespace {

const Vec3 kSeat{-0.34, 0.795, -4.652};

Item twoControls() {
    Item it;
    it.at = {{-0.654, 0.158, -5.057}, {-0.577, 0.152, -5.057}};
    return it;
}

// Every control of an item must land on the screen, the middle in its middle.
void onTheScreen() {
    const Item it = twoControls();
    const Pose e = lookAt(it, kSeat);
    double x, y, s;
    CHECK(project(e, {-0.6155, 0.155, -5.057}, 1920, 1080, x, y, s) && std::fabs(x - 960) < 1 && std::fabs(y - 540) < 1);
    for (const auto &a : it.at) CHECK(project(e, a, 1920, 1080, x, y, s) && x > 200 && x < 1720 && y > 200 && y < 880);
    CHECK(!project(e, {-0.34, 1.6, -4.0}, 1920, 1080, x, y, s));  // behind us
}

// Straight in front of its panel, wherever the seat is: from above, and from the right
void straightInFront() {
    const Item it = twoControls();
    double x, y, s;
    Item up = it, side = it;
    up.hasFace = side.hasFace = true;
    up.face = {0, 1, 0.12}; side.face = {1, 0, 0};
    const Pose u1 = lookAt(up, kSeat), u2 = lookAt(up, {1, 2, 3}), sd = lookAt(side, kSeat);
    CHECK(u1.the < -80 && std::fabs(std::remainder(u1.psi, 360)) < 1e-6 && u1.y > 0.5 && u1.x == u2.x && u1.z == u2.z);
    CHECK(std::fabs(sd.psi - 270) < 1e-6 && std::fabs(sd.the) < 1e-6);
    CHECK(project(u1, it.at[0], 1920, 1080, x, y, s) && x < 960);
}

void betweenTwoViews() {
    Pose a, b; a.psi = 350; b.psi = 10;
    CHECK(std::fabs(std::remainder(blend(a, b, 0.5).psi, 360)) < 1e-6);
    CHECK(std::fabs(blend(a, b, 0).psi - 350) < 1e-6 && std::fabs(blend(a, b, 1).psi - 10) < 1e-6);
}

void noCreepWithTheSway() {
    // X-Plane shows the pitch it was given plus the sway: after many looks it has to be where it was
    double rest = -3;
    for (int i = 0; i < 100; ++i) { const double sway = i % 2 ? 0.058 : -1.5, shown = rest + sway; rest = unswayed(shown, shown, shown + sway); }
    CHECK(std::fabs(rest + 3) < 1e-6 && unswayed(5, 2, 2) == 5 && unswayed(5, 2, 8) == 5 && unswayed(5, 2, 90) == 5 && unswayed(5, 2, NAN) == 5);
}

void capturing() {
    // Two looks at the same point find it again, from any seat
    const Vec3 spots[] = {{-0.65, 0.158, -5.057}, {0.3, 0.9, -5.2}, {-0.34, 1.3, -4.7}, {0.05, 0.2, -5}};
    const double offsets[][3] = {{0, 0, 0}, {20, 0, 0}, {0, -12, 0}, {0, 0, 15}, {-35, 10, 5}};
    for (const Vec3 &v : spots) for (const auto &o : offsets) {
        Pose a{-0.34, 0.795, -4.652, 0, 0, 60, o[0], o[1], o[2]}, b;
        Item i; i.at = {v}; i.hasEye = true; i.eye = {a.x, a.y, a.z};
        a.the = lookAt(i, {}).the; a.psi = lookAt(i, {}).psi;
        const bool overhead = std::fabs(a.the) > 50 && (o[0] != 0 || o[1] != 0);      // the head cannot tip back far enough for that
        a = aimed(a);
        double mx, my, ms;         // whatever the offsets, a look has the control in the middle
        CHECK(project(a, v, 2560, 1440, mx, my, ms) && (overhead || std::fabs(mx - 1280) + std::fabs(my - 720) < 0.01));
        a.the += 4; a.psi += 5;
        double x, y, s, miss = 1;
        CHECK(project(a, v, 2560, 1440, x, y, s));
        const Vec3 u = rayAt(a, x, y, 2560, 1440);
        b = aside(a, u);
        CHECK(std::fabs(b.x) <= std::fabs(a.x) + 0.02 && apart(a, b) > 0.1);
        CHECK(project(b, v, 2560, 1440, x, y, s) && (overhead || (x > 200 && x < 2360 && y > 100 && y < 1340)));
        Vec3 at;
        CHECK(meet(a, u, b, rayAt(b, x, y, 2560, 1440), at, miss) && miss < 1e-6 && std::fabs(at.x - v.x) + std::fabs(at.y - v.y) + std::fabs(at.z - v.z) < 1e-6);
        CHECK(!meet(a, u, b, rayAt(b, x + 900, y, 2560, 1440), at, miss) || miss < 9);      // no crash, whatever is clicked
        CHECK(!meet(a, u, a, u, at, miss));
    }
}

void ringing() {
    CHECK(ringShape(0.021, false) == 0 && ringShape(0.03, false) == 1 && ringShape(9, false) == 3 && ringShape(0.06, true) == 6);
    const Pose ahead = ringAt({0, 0, -2}, {0, 0, -1}, 0.02), below = ringAt({0, -1, 0}, {0, 0, 0}, 0.02), right = ringAt({1, 0, 0}, {0, 0, 0}, 0.02);
    CHECK(std::fabs(ahead.z + 1.983) < 1e-9 && std::fabs(ahead.psi) < 1e-9 && std::fabs(ahead.the) < 1e-9);
    CHECK(std::fabs(below.the + 90) < 1e-9 && std::fabs(right.psi - 90) < 1e-9 && right.x < 1);
    const Pose same = ringAt({1, 1, 1}, {1, 1, 1}, 0.02);
    CHECK(std::isfinite(same.x) && std::isfinite(same.psi) && std::isfinite(same.the));
}

} // namespace

void testEye() {
    onTheScreen();
    straightInFront();
    betweenTwoViews();
    noCreepWithTheSway();
    capturing();
    ringing();
}
