// Looking at a control and back, and placing one, in a cockpit that is made up.
#include "Pick.h"
#include "check.h"

#include <cmath>

namespace {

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

bool alike(const Pose &a, const Pose &b) {
    return apart(a, b) < 1e-3 && std::fabs(a.fov - b.fov) < 1e-3 && std::fabs(a.the - b.the) < 1e-3;
}

// Everything that belongs together. Items 0 and 1 have a control to show, 2 has none.
struct Flight {
    MadeUpCockpit cockpit;
    Checklist list;
    Head head{cockpit};
    Look look{cockpit, head, list};
    Pick pick{cockpit, head, look};
    const Pose seat = cockpit.head;
    int lookBack = 5, news = 0;               // news: how often there was something to tell the page

    Flight() {
        Profile p;
        std::string error;
        CHECK(parseProfile("checkdeck 1\naircraft: a.acf\n[A]\nOne | ON\n  at: -0.5 0.7 -1.6\nTwo | ON\n  at: 0.3 0.9 -1.7\nThree | ON\n", p, error));
        list.load(p);
    }
    void frame(double seconds = 0.02) {
        cockpit.time += seconds;
        ++cockpit.frames;
        look.everyFrame(lookBack);
        news += pick.everyFrame();
    }
    // Without a wake-up the plugin sleeps on, and nothing moves in time.
    bool woke() { const bool w = cockpit.wakes > 0; cockpit.wakes = 0; return w; }
    void run(double seconds) { for (double t = 0; t < seconds; t += 0.02) frame(); }
    void lookAndArrive(int item) { look.lookAt(item); run(1); }
};

void looksAndComesBack() {
    Flight f;
    f.look.lookAt(2);
    CHECK(f.look.idle());                           // nothing to show
    f.look.lookAt(-1);
    f.look.lookAt(99);
    CHECK(f.look.idle());
    f.look.lookAt(0);
    CHECK(f.look.on() && f.look.onScreen() && f.look.item() == 0 && f.look.arriving() == 0 && f.woke());
    f.run(0.3);
    const Pose half = f.cockpit.head;
    f.run(1);
    const Pose there = f.cockpit.head;
    CHECK(!alike(half, f.seat) && !alike(half, there) && !alike(there, f.seat));       // on its way, not there at once
    CHECK(f.look.arriving() == 1 && there.fov < 70);
    f.look.goHome();
    CHECK(f.woke() && f.look.returning() && !f.look.on() && !f.look.onScreen());
    f.run(1);
    CHECK(f.look.idle() && alike(f.cockpit.head, f.seat));
}

void goesOnFromItemToItem() {
    Flight f;
    f.lookAndArrive(0);
    f.list.next();
    f.look.follow(false);
    CHECK(f.look.item() == 1);
    f.run(1);
    f.list.next();
    f.look.follow(false);                           // the third has nothing to show: home
    CHECK(f.look.returning());
    f.run(1);
    CHECK(alike(f.cockpit.head, f.seat));           // where it was before the first
    f.look.follow(false);
    CHECK(f.look.idle());                           // was not looking and nobody asked
    f.list.setCurrent(0);
    f.look.follow(true);
    CHECK(f.look.idle());                           // that one is ticked
    f.list.toggle(0);
    f.list.setCurrent(0);
    f.look.follow(true);
    CHECK(f.look.on() && f.look.item() == 0);
}

void comesBackByItselfInFlight() {
    Flight f;
    f.lookAndArrive(0);
    f.run(8);
    CHECK(f.look.on());                             // on the ground it stays
    f.cockpit.ground = false;
    f.frame();
    CHECK(f.look.returning());
    f.run(1);
    f.lookBack = 0;
    f.lookAndArrive(0);
    f.run(8);
    CHECK(f.look.on());                             // 0: until told
}

void leavesTheViewToThePilot() {
    Flight f;
    f.lookAndArrive(0);
    f.cockpit.head.x += 0.8;
    f.frame();
    CHECK(f.look.idle() && f.cockpit.head.fov == 70);          // only the zoom goes back
    f.cockpit.head = f.seat;
    f.lookAndArrive(0);
    f.cockpit.head.x += 0.8;
    f.cockpit.head.fov = 40;
    f.frame();
    CHECK(f.look.idle() && f.cockpit.head.fov == 40);          // the pilot's own
    // But when a flight begins, it is X-Plane that puts the view in the seat
    f.cockpit.head = f.seat;
    f.lookAndArrive(0);
    const Pose there = f.cockpit.head;
    f.look.flightBegan();
    f.cockpit.head = f.seat;
    f.run(1.5);
    CHECK(f.look.on() && alike(f.cockpit.head, there));
}

void sitsOutAStandstill() {
    Flight f;
    f.look.lookAt(0);
    f.frame(5);
    CHECK(f.look.arriving() < 0.5);                 // goes on from where it was, not over at once
    f.run(1);
    CHECK(f.look.arriving() == 1);
}

void startsOutside() {
    Flight f;
    f.frame();                                      // seen from inside once: the seat is known
    f.cockpit.in = false;
    f.look.lookAt(0);
    CHECK(f.cockpit.asked && f.look.on() && !f.look.onScreen() && f.woke());
    f.frame();
    f.cockpit.in = true;
    f.run(1);
    CHECK(f.look.onScreen() && !f.cockpit.turnedOutside);
    f.look.goHome();
    f.run(1);
    CHECK(alike(f.cockpit.head, f.seat));           // the seat's angles, not those of the camera outside

    Flight never;
    never.cockpit.in = false;
    never.look.lookAt(0);
    never.run(1.2);
    CHECK(never.look.idle());                       // the cockpit never came

    Flight atOnce;                                  // and where the seat was is not known
    atOnce.cockpit.in = false;
    atOnce.cockpit.opensAtOnce = true;
    atOnce.look.lookAt(0);
    CHECK(atOnce.look.onScreen() && atOnce.look.home() && atOnce.look.home()->pose.psi == 0 && atOnce.look.home()->pose.the == 0);
}

void leavesForOutside() {
    Flight f;
    f.lookAndArrive(0);
    f.cockpit.in = false;
    f.frame();
    CHECK(f.look.idle() && !f.cockpit.turnedOutside && f.cockpit.head.fov == 70 && f.cockpit.head.x == f.seat.x);
    Flight ends;
    ends.lookAndArrive(0);
    ends.look.endNow();
    CHECK(ends.look.idle() && alike(ends.cockpit.head, ends.seat));      // at once, for X-Plane's preferences
}

void neverMovesAHeadInVr() {
    Flight f;
    f.cockpit.inVr = true;
    f.look.lookAt(0);
    f.run(10);
    CHECK(f.look.on() && f.look.inVr() && !f.look.onScreen() && !f.look.home() && f.woke());
    f.cockpit.inVr = false;
    f.frame();
    CHECK(f.look.idle() && alike(f.cockpit.head, f.seat));
    f.cockpit.inVr = true;
    f.look.lookAt(0);
    f.look.goHome();
    CHECK(f.look.idle() && !f.look.inVr() && alike(f.cockpit.head, f.seat));
    CHECK(f.cockpit.moves == 0);                    // not once, not only in the end
}

// The sway is in every pitch that is read: a hundred looks later the view has to be where it was.
void doesNotCreepWithTheSway() {
    Flight f;
    f.cockpit.sway = 0.4;
    for (int i = 0; i < 100; ++i) {
        f.lookAndArrive(i % 2);
        f.look.goHome();
        f.run(1);
    }
    CHECK(alike(f.cockpit.head, f.seat));
}

// Clicks the place on the screen where the control is.
bool clickOn(Flight &f, const Vec3 &control) {
    double x = 0, y = 0, scale = 0;
    CHECK(project(f.cockpit.pose(), control, 1920, 1080, x, y, scale));
    return f.pick.click(x, y, 1920, 1080);
}

void placesAControl() {
    const Vec3 control{-0.2, 0.9, -1.7};
    Flight f;
    f.pick.start("Battery");
    CHECK(f.woke());
    f.run(0.2);
    CHECK(f.pick.state() == Pick::State::First && f.pick.name() == "Battery");
    CHECK(!clickOn(f, control) && f.pick.state() == Pick::State::Aside);
    CHECK(!f.pick.click(10, 10, 1920, 1080));       // still on its way: this one does not count
    f.run(0.2);
    CHECK(f.pick.state() == Pick::State::Aside && f.news == 0);
    f.run(1);
    CHECK(f.news == 1);                             // that it waits for the second click
    CHECK(f.pick.state() == Pick::State::Second && !alike(f.cockpit.head, f.seat));
    CHECK(clickOn(f, control) && f.pick.state() == Pick::State::Done);
    CHECK(f.pick.found() == "\"at\":\"-0.200 0.900 -1.700\",\"eye\":\"-0.300 1.200 -1.000\",\"zoom\":70");
    CHECK(alike(f.cockpit.head, f.seat));

    f.pick.start("Battery");                        // the second click somewhere else
    f.run(0.2);
    clickOn(f, control);
    f.run(1);
    CHECK(f.pick.click(1900, 1000, 1920, 1080) && f.pick.state() == Pick::State::Missed && f.pick.found().empty());
}

void placingEnds() {
    Flight f;
    f.lookAndArrive(0);
    f.pick.start("Battery");                        // from a look: its home is ours
    CHECK(f.look.idle() && f.pick.on());
    f.pick.end(true);
    CHECK(!f.pick.on() && alike(f.cockpit.head, f.seat));
    f.pick.start("Battery");
    f.cockpit.in = false;
    CHECK(f.pick.everyFrame() && f.pick.state() == Pick::State::Off);       // left the cockpit
    CHECK(!f.pick.everyFrame() && !f.cockpit.turnedOutside);
}

// After placing, the page shows the new place at once. Home is where the pilot was before it.
void looksAtWhatWasPlaced() {
    const Vec3 control{-0.2, 0.9, -1.7};
    Flight f;
    f.lookAndArrive(1);
    f.pick.start("One");
    f.run(0.2);
    clickOn(f, control);
    f.run(1);
    CHECK(clickOn(f, control) && !alike(f.cockpit.head, f.seat));
    CHECK(f.pick.found().find("\"at\":\"-0.200 0.900 -1.700\"") == 0);
    Profile p;
    std::string error;
    CHECK(parseProfile("checkdeck 1\naircraft: a.acf\n[A]\nOne | ON\n  at: -0.200 0.900 -1.700\n", p, error));       // as it was found
    f.list.replace(p, {0});
    f.lookAndArrive(0);
    double x = 0, y = 0, scale = 0;
    CHECK(project(f.cockpit.pose(), control, 1920, 1080, x, y, scale) && std::fabs(x - 960) < 1 && std::fabs(y - 540) < 60);
    f.look.goHome();
    f.run(1);
    CHECK(alike(f.cockpit.head, f.seat));
}

}

void testView() {
    looksAndComesBack();
    goesOnFromItemToItem();
    comesBackByItselfInFlight();
    leavesTheViewToThePilot();
    sitsOutAStandstill();
    startsOutside();
    leavesForOutside();
    neverMovesAHeadInVr();
    doesNotCreepWithTheSway();
    placesAControl();
    placingEnds();
    looksAtWhatWasPlaced();
}
