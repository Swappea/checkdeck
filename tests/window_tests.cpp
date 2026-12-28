// The checklist's window: where it goes, what a hand does to it, and which of the two shows.
#include "ChecklistWindow.h"
#include "MadeUpCockpit.h"
#include "MadeUpWindows.h"
#include "Pull.h"
#include "WindowPlace.h"
#include "check.h"

namespace {

void words() {
    CHECK(windowWord("\"drag\"\n") == Drag);           // as X-Plane 12.4.5 sends it
    CHECK(windowWord("\"drag\"") == Drag && windowWord("\"drop\"\n") == Drop && windowWord("\"corner\"\n") == Corner);
    CHECK(windowWord("\"right\"\n") == Right && windowWord("\"bottom\"\n") == Bottom && windowWord("\"left\"\n") == Left && windowWord("\"fits\"\n") == Fits);
    CHECK(windowWord("") == -1 && windowWord("\n") == -1 && windowWord("null") == -1 && windowWord("\"dragged\"") == -1);
}

void placing() {
    const Box usual{60, 1350, 560, 550};                     // in a 2560 x 1440 X-Plane
    CHECK((placeOn(usual, 1440, 2560, 1440) == usual));
    CHECK((pulled(usual, Corner, 150, -60) == Box{60, 1350, 710, 490}));       // the upper left corner stays
    CHECK((pulled(usual, Right, 150, -60) == Box{60, 1350, 710, 550}));
    CHECK((pulled(usual, Bottom, 150, -60) == Box{60, 1350, 560, 490}));
    CHECK((pulled(usual, Left, -40, -60) == Box{20, 1350, 560, 550}));         // the right edge stays
    CHECK((pulled(usual, Corner, -900, 900) == Box{60, 1350, 460, 1030}));
    CHECK((pulled(usual, Corner, 9000, -9000) == Box{60, 1350, 1160, -250}));
    CHECK((pulled(usual, Left, 900, 0) == Box{160, 1350, 560, 550}));
    CHECK((pulled(usual, Drag, 90, 90) == usual));
    CHECK((placeOn(usual, 1440, 3840, 2160) == Box{60, 2070, 560, 1270}));      // as far from the top
    CHECK((placeOn(usual, 1440, 1280, 720) == Box{60, 630, 560, 10}));          // lower edge cut to fit
    CHECK((placeOn({1900, 700, 2500, 100}, 1440, 1920, 1080) == Box{1310, 490, 1910, 10}));
    for (int w : {640, 1280, 1920, 5120}) for (int h : {360, 720, 1080, 1440}) for (int x : {-400, 60, 2400}) for (int t : {90, 700, 1440}) {
        const Box o = placeOn({x, t, x + 700, t - 900}, 1440, w, h);
        CHECK(o.l >= 0 && o.r <= w && o.t <= h && o.b >= 0 && o.r - o.l >= 400 && o.t - o.b >= 320);
    }
}

// ---- its place inside X-Plane ----

bool keeps(const Settings &s, const Box &o, int wide, int high) {
    return s.left == o.l && s.top == o.t && s.right == o.r && s.bottom == o.b && s.screenWide == wide && s.screenHigh == high;
}

void openedWhereItWas() {
    Settings s;
    WindowPlace place;
    CHECK((place.open(s, 2560, 1440) == Box{60, 1350, 560, 550}) && place.mine() == Box({60, 1350, 560, 550}));      // the usual place
    CHECK((place.open(s, 1280, 720) == Box{60, 630, 560, 60}));
    s.left = 100; s.top = 900; s.right = 700; s.bottom = 200;
    CHECK((place.open(s, 2560, 1440) == Box{100, 900, 700, 200}));               // from before CheckDeck kept X-Plane's size
    s.screenWide = 2560; s.screenHigh = 1440;
    CHECK((place.open(s, 2560, 1440) == Box{100, 900, 700, 200}));
    CHECK((place.open(s, 2560, 2160) == Box{100, 1620, 700, 920}));              // as far from the top
    place.remember(s, place.mine(), 2560, 2160);
    CHECK(keeps(s, {100, 900, 700, 200}, 2560, 1440));                            // where the pilot had it, not where it had to go
    place.remember(s, {200, 1620, 800, 920}, 2560, 2160);
    CHECK(keeps(s, {200, 1620, 800, 920}, 2560, 2160));                           // now it was the pilot
    s.right = s.left + 399;
    CHECK((place.open(s, 2560, 1440) == Box{60, 1350, 560, 550}));               // too narrow to be true
    s.right = s.left + 400; s.bottom = s.top - 319;
    CHECK((place.open(s, 2560, 1440) == Box{60, 1350, 560, 550}));
}

void xplaneChangesItsSize() {
    Settings s;
    WindowPlace place;
    const Box usual = place.open(s, 2560, 1440), kept{60, 630, 560, -170};         // where X-Plane leaves it: as far from the top
    CHECK(!place.fit(usual, 2560, 1440, 10));
    CHECK(!place.fit(kept, 1280, 720, 11) && !place.fit(kept, 1280, 720, 11.3));   // somebody still drags its edge
    place.remember(s, kept, 1280, 720);
    CHECK(s.right == 0);                                                           // not a place anybody chose
    CHECK(!place.fit(usual, 2560, 1440, 11.35) && !place.fit(kept, 1280, 720, 11.5) && !place.fit(kept, 1280, 720, 11.8));      // back in between: it starts again
    const auto small = place.fit(kept, 1280, 720, 11.95);
    CHECK((small && *small == Box{60, 630, 560, 10}));
    CHECK(!place.fit(*small, 1280, 720, 13));
    place.remember(s, *small, 1280, 720);
    CHECK(keeps(s, usual, 2560, 1440));
    place.fit(*small, 2560, 1440, 20);
    CHECK((place.fit(moved(*small, 0, 720), 2560, 1440, 21) == usual));             // large again: where it was

    // Moved by the pilot in the small one: that place counts from then on.
    place.fit(usual, 1280, 720, 30);
    place.fit(usual, 1280, 720, 31);
    const Box pilots{300, 600, 800, 100};
    place.fit(moved(pilots, 0, 720), 2560, 1440, 40);
    CHECK((place.fit(moved(pilots, 0, 720), 2560, 1440, 41) == Box{300, 1320, 800, 820}));
    place.remember(s, place.mine(), 2560, 1440);
    CHECK(keeps(s, pilots, 1280, 720));
}

// ---- its place outside ----

void placedOutside() {
    const Box first{0, 1440, 2560, 0}, second{2560, 1080, 4480, 0};
    Settings s;
    CHECK((placeOutside(s, {{0, first}, {1, second}}, {{0, first}}, 1) == Box{2640, 1000, 3140, 200}));       // where X-Plane is not
    CHECK((placeOutside(s, {{0, first}}, {{0, first}}, 1) == Box{80, 1360, 580, 560}));
    CHECK((placeOutside(s, {}, {}, 1) == Box{80, 1000, 580, 200}));
    CHECK((placeOutside(s, {{0, first}}, {}, 1.5) == Box{80, 1360, 830, 160}));      // as large as in X-Plane, with its size of text
    CHECK((placeOutside(s, {{0, first}}, {}, 2) == Box{80, 1360, 1080, 80}));        // and no higher than the monitor
    s.left = 10; s.right = 710; s.top = 700; s.bottom = 100;
    CHECK((placeOutside(s, {{0, first}}, {}, 1) == Box{80, 1360, 780, 760}));
    s.outLeft = 3000; s.outTop = 900; s.outRight = 3600; s.outBottom = 300;
    CHECK((placeOutside(s, {{0, first}, {1, second}}, {{1, second}}, 1) == Box{3000, 900, 3600, 300}));      // where it was
    CHECK((placeOutside(s, {{0, first}}, {{0, first}}, 1) == Box{80, 1360, 780, 760}));                       // that monitor is gone
    CHECK((placeOutside(s, {{1, {2560, 0, 4480, 1080}}}, {}, 1) == Box{3000, 900, 3600, 300}));              // some count downwards
    s.outRight = 3199;
    CHECK((placeOutside(s, {{1, second}}, {}, 1) == Box{2640, 1000, 3340, 400}));
}

// ---- a hand on it ----

const Box kScreen{0, 1440, 2560, 0}, kWindow{100, 1000, 600, 200};

void carriedByItsTop() {
    Pull pull;
    CHECK(!pull.move(500, 500, kScreen).began && pull.hold() == Drop);
    pull.start(Drag, 300, 980, kWindow);
    Pull::Step step = pull.move(304, 976, kScreen);
    CHECK(!step.began && !step.window);                                            // a click is never quite still
    step = pull.move(305, 980, kScreen);
    CHECK(step.began && step.window && *step.window == moved(kWindow, 5, 0));
    step = pull.move(300, 980, kScreen);
    CHECK(!step.began && step.window && *step.window == kWindow);                   // back again counts too
    CHECK(!pull.resizing());
    const Box right = *pull.move(9000, 9000, kScreen).window, left = *pull.move(-9000, -9000, kScreen).window;
    CHECK(right.l == 2560 - 140 && right.t == 1440 && left.r == 140 && left.t == 60);       // something to take hold of stays
    CHECK(right.r - right.l == 500 && right.t - right.b == 800);
    CHECK(!pull.drop(5) && pull.hold() == Drop && !pull.covering());
    pull.start(Drag, 0, 0, {-400, 1700, 100, 900});                                 // it was further out than that
    CHECK((*pull.move(-50, 50, kScreen).window == Box{-360, 1440, 140, 640}));
}

void pulledByItsCorner() {
    Pull pull;
    pull.start(Corner, 600, 200, kWindow);
    CHECK(!pull.resizing() && !pull.move(603, 200, kScreen).window && !pull.drop(1) && !pull.covering());       // only a click
    pull.start(Corner, 600, 200, kWindow);
    Pull::Step step = pull.move(700, 150, kScreen);
    CHECK(step.began && !step.window && pull.resizing() && (pull.outline() == Box{100, 1000, 700, 150}));        // only the outline moves
    CHECK((pull.drop(10) == Box{100, 1000, 700, 150}) && !pull.resizing() && pull.covering() && (pull.outline() == Box{100, 1000, 700, 150}));
    pull.everyFrame(10.3);
    CHECK(pull.covering());
    pull.fits(10.35);
    pull.everyFrame(10.44);
    CHECK(pull.covering());
    pull.everyFrame(10.46);
    CHECK(!pull.covering());                                                        // the page has drawn itself
    pull.fits(11);
    pull.start(Left, 100, 500, kWindow);
    pull.move(50, 500, kScreen);
    pull.drop(20);
    pull.everyFrame(20.2);
    CHECK(pull.covering());                                                         // what fitted before does not count
    pull.fits(20.3);
    pull.fits(20.45);                                                               // said twice: the first time counts
    pull.everyFrame(20.42);
    CHECK(!pull.covering());
    pull.start(Right, 600, 500, kWindow);
    pull.move(650, 500, kScreen);
    pull.drop(30);
    pull.everyFrame(30.69);
    CHECK(pull.covering());
    pull.everyFrame(30.71);
    CHECK(!pull.covering());                                                        // a page that says nothing
    pull.start(Bottom, 300, 200, kWindow);
    pull.move(300, 100, kScreen);
    pull.move(300, 200, kScreen);
    CHECK(!pull.drop(40) && !pull.covering());                                      // the size it had
    pull.start(Bottom, 300, 200, kWindow);
    pull.move(300, 100, kScreen);
    pull.letGo();
    CHECK(!pull.resizing() && !pull.covering() && !pull.drop(41));
}

// ---- which of the two ----

int saves = 0, closings = 0;

struct Both {
    Both() { saves = closings = 0; one = this; }
    static void save() { ++saves; one->window.remember(); }
    void later(double seconds) { cockpit.time += seconds; window.everyFrame(); }

    static inline Both *one = nullptr;
    Settings settings;
    MadeUpCockpit cockpit;
    MadeUpInside inside;
    MadeUpOutside outside;
    ChecklistWindow window{inside, outside, cockpit, settings, {save, [] { ++closings; }}};
};

void shownAndHidden() {
    Both b;
    b.window.show(false);
    CHECK(!b.window.shown() && closings == 0 && saves == 0);
    b.window.show(true);
    CHECK(b.inside.shown() && b.inside.own && !b.inside.vr && !b.outside.shown());
    b.window.takeKeys(true);
    CHECK(b.inside.keys && b.window.hasKeys());
    b.window.show(true);
    CHECK(b.inside.windows == 1);
    b.window.show(false);
    CHECK(!b.window.shown() && b.inside.made && b.inside.given == 1 && saves == 1 && closings == 1);       // the place is kept before it goes
    b.window.show(true);
    b.window.show(false);
    CHECK(b.inside.windows == 1 && b.inside.given == 1);                             // it had no keys this time

    b.window.showSoon();
    b.later(1.9);
    CHECK(!b.window.shown());
    b.later(0.2);
    CHECK(b.window.shown());
    b.window.show(false);
    b.later(5);
    CHECK(!b.window.shown());                                                       // once
    b.window.showSoon();
    b.window.notSoon();
    b.later(5);
    CHECK(!b.window.shown() && b.inside.remembered == saves);                        // each time while it still showed, or its place would be lost

    b.inside.close();
    b.inside.works = false;                                                         // X-Plane could not make one
    b.window.show(true);
    b.window.takeKeys(true);
    b.later(1);
    CHECK(!b.window.shown() && !b.inside.keys);
    b.inside.works = true;
    b.window.show(true);
    CHECK(b.window.shown());
}

void outsideAndBack() {
    Both b;
    b.window.moveOutOrIn();
    CHECK(b.inside.shown() && !b.settings.outside);                                 // it was hidden: only shown
    b.window.takeKeys(true);
    b.outside.works = false;
    b.window.moveOutOrIn();
    CHECK(b.inside.shown() && b.inside.keys && !b.settings.outside);                // X-Plane could not: whoever typed goes on
    b.outside.works = true;
    saves = b.inside.remembered = 0;
    b.window.moveOutOrIn();
    CHECK(b.inside.remembered == 1);
    CHECK(b.inside.given == 1);                                                     // moved while somebody typed: X-Plane has its keys again
    CHECK(!b.inside.shown() && b.outside.shown() && b.settings.outside && saves == 1);
    b.outside.in = true;                                                            // X-Plane needs a moment to move it out
    b.window.remember();
    b.later(0.9);
    CHECK(b.outside.shown() && b.outside.remembered == 0 && b.outside.fits == 0);
    b.outside.in = false;
    b.later(0.2);
    b.window.remember();
    CHECK(b.outside.remembered == 1 && b.outside.fits == 1);
    b.window.takeKeys(true);
    CHECK(b.outside.keys && !b.inside.keys && b.window.hasKeys());
    b.outside.pressed = true;
    b.later(0.1);
    CHECK(!b.window.shown() && b.settings.outside && closings == 1 && b.inside.given == 2);      // closed there, and it opens there next time
    b.window.show(true);
    CHECK(b.outside.shown() && !b.inside.shown());
    b.later(2);
    b.outside.in = true;                                                            // with X-Plane's button
    b.later(0.1);
    CHECK(b.inside.shown() && !b.outside.shown() && !b.settings.outside);
    b.window.moveOutOrIn();
    b.outside.pressed = true;
    b.later(0.1);
    CHECK(!b.window.shown() && b.settings.outside);                                 // closed before it had settled
    b.window.show(true);
    b.window.takeKeys(true);
    b.inside.given = 0;
    b.window.moveOutOrIn();
    CHECK(b.inside.shown() && !b.outside.shown() && !b.settings.outside && b.inside.given == 1);

    b.later(2);
    b.inside.own = false;
    b.settings.ownFrame = 0;
    b.inside.out = true;                                                            // with the button in X-Plane's frame
    b.later(0.1);
    CHECK(!b.inside.out && !b.inside.shown() && b.outside.shown() && b.settings.outside);

    Both c;
    c.outside.works = false;
    c.settings.outside = 1;
    c.window.show(true);
    CHECK(c.inside.shown() && !c.settings.outside);                                 // better there than nowhere
}

void theFrameItShouldHave() {
    Both b;
    b.window.show(true);
    b.settings.ownFrame = 0;
    b.inside.drag = true;
    b.later(1);
    CHECK(b.inside.windows == 1 && b.inside.fits == 0);                              // not out of the pilot's hand
    b.inside.drag = false;
    b.later(1);
    CHECK(b.inside.windows == 2 && b.inside.shown() && !b.inside.own && saves == 1 && b.inside.fits == 1);
    b.later(1);
    CHECK(b.inside.windows == 2);
    b.window.show(false);
    b.settings.ownFrame = 1;
    b.later(1);
    CHECK(b.inside.windows == 2 && !b.inside.shown());                               // nobody sees it: no hurry
    b.window.show(true);
    b.later(1);
    CHECK(b.inside.windows == 3 && b.inside.own);
}

void withTheHeadset() {
    Both b;
    b.settings.outside = 1;
    b.window.show(true);
    b.later(2);
    b.window.moveOutOrIn();
    b.cockpit.inVr = true;
    b.window.moveOutOrIn();
    CHECK(b.inside.shown() && !b.outside.shown());                                  // in the moment it goes on
    saves = 0;
    b.later(1);
    CHECK(b.inside.windows == 2 && b.inside.shown() && b.inside.vr && !b.inside.own && saves == 1);        // its place on the screen is kept
    b.window.moveOutOrIn();
    CHECK(b.inside.shown() && !b.outside.shown());
    b.settings.outside = 1;
    b.window.show(false);
    b.window.show(true);
    CHECK(b.inside.shown() && !b.outside.shown());                                  // nothing outside can be seen in there
    b.cockpit.inVr = false;
    b.later(1);
    CHECK(b.inside.shown() && !b.inside.vr && b.inside.own && b.settings.outside);   // the headset is off: on the screen, where it can be seen
    b.window.moveOutOrIn();
    CHECK(b.outside.shown() && !b.inside.shown());                                  // and out with the first press
    b.later(2);
    b.window.moveOutOrIn();
    b.cockpit.inVr = true;
    b.later(1);
    b.window.show(false);
    saves = 0;
    b.cockpit.inVr = false;
    b.later(1);
    CHECK(!b.inside.made && saves == 0);                                            // hidden: it stays hidden
}

} // namespace

void testWindow() {
    words();
    placing();
    openedWhereItWas();
    xplaneChangesItsSize();
    placedOutside();
    carriedByItsTop();
    pulledByItsCorner();
    shownAndHidden();
    outsideAndBack();
    theFrameItShouldHave();
    withTheHeadset();
}
