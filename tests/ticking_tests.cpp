// Ticking, by hand and by itself, and going on from item to item.
#include "Checklist.h"
#include "samples.h"

#include <map>

namespace {

// kSample in an aircraft with two switches
struct Aircraft {
    Aircraft() { l.load(::read(kSample)); }
    void run() { for (int i = 0; i < 4; ++i) l.update(read, 0.2); }
    void quiet() { for (int i = 0; i < 4; ++i) l.update(read, 0.2, false); }          // told not to tick by itself

    std::map<std::string, double> sim{{"x/batt", 0}, {"x/flap", 0}};
    bool present = true;
    Reader read = [this](const Side &s, double &v) { if (!present || !sim.count(s.name)) return false; v = sim[s.name]; return true; };
    Checklist l;
};

// The next four are one flight: each goes on where the one before it stopped.
void ticksItself(Aircraft &a) {
    a.run();
    CHECK(a.l.current() == 0 && a.l.ticks()[0] == 0 && a.l.met()[0] == 0);
    CHECK(a.l.ticks()[2] == Checklist::ByItself);           // already right in this section
    CHECK(a.l.ticks()[5] == 0 && a.l.met()[5] == 1);        // same switch, later section: not before its time
    a.sim["x/batt"] = 1;
    a.l.update(a.read, 0.2);
    CHECK(a.l.ticks()[0] == 0);                             // passing through does not count
    a.run();
    CHECK(a.l.ticks()[0] == Checklist::ByItself && a.l.current() == 1);
    a.sim["x/batt"] = 0; a.run();
    CHECK(a.l.ticks()[0] == 0);                             // set back: open again
}

void byHandAndOnward(Aircraft &a) {
    a.sim["x/batt"] = 1; a.run();
    a.l.next(true);                                         // "Talk", by hand, the last open one
    CHECK(a.l.ticks()[1] == Checklist::ByHand && a.l.current() == 3);
    a.l.back();
    CHECK(a.l.current() == 1 && a.l.ticks()[1] == 0);
    a.l.setChoice(1);
    a.l.next(true);
    CHECK(a.l.current() == 4);                              // VOR picked: ILS is not in the way
    a.l.setChoice(0);
    CHECK(a.l.current() == 3);
    a.l.next(true);
    CHECK(a.l.current() == 5);
    a.run();
    CHECK(a.l.ticks()[5] == Checklist::ByItself && a.l.current() == 5);
    a.l.toggle(5); a.run();
    CHECK(a.l.ticks()[5] == 0);                             // unticked by hand stays so...
    a.sim["x/flap"] = 1; a.run(); a.sim["x/flap"] = 0; a.run();
    CHECK(a.l.ticks()[5] == Checklist::ByItself);           // ...until the switch moves
    a.l.next(true);
    CHECK(a.l.current() == 5);                              // the end: never on into an emergency
    a.l.toggle(6);
    CHECK(a.l.ticks()[6] == 1 && a.l.current() == 7 && a.l.sectionDone(4) == false);
    a.l.setCurrent(99); a.l.toggle(-5); a.l.resetSection(77); a.l.setChoice(9);
    CHECK(a.l.current() == 7);
}

void goingAbout(Aircraft &a) {
    a.l.setCurrent(5); a.l.moveSection(-1);
    CHECK(a.l.sectionOf(a.l.current()) == 1);
    a.l.moveSection(-1); a.l.moveSection(-1);
    CHECK(a.l.sectionOf(a.l.current()) == 0);
    a.run();
    CHECK(a.l.current() == 0);                              // looking at a finished item again: it stays
    a.l.step(1);
    CHECK(a.l.current() == 1 && a.l.ticks()[0] == Checklist::ByItself);
    a.l.setCurrent(2); a.l.step(1);
    CHECK(a.l.current() == 3);
    a.l.step(1);
    CHECK(a.l.current() == 5);                              // past the approach that is not picked
    a.l.step(1);
    CHECK(a.l.current() == 5);                              // and not into an emergency
    a.l.setSection(4);
    CHECK(a.l.current() == 7 && a.l.ticked(4) == 1);        // the first open one
    a.l.step(-1); a.l.step(-1);
    CHECK(a.l.current() == 6);
    a.l.setSection(0); a.l.setSection(99);
    CHECK(a.l.sectionOf(a.l.current()) == 0);
}

void toldNotTo(Aircraft &a) {
    a.l.restart();
    for (int i = 0; i < 4; ++i) a.l.update(a.read, 0.2, false);
    CHECK(a.l.ticks()[0] == 0 && a.l.met()[0] == 1);        // told not to tick by itself
    a.run();
    CHECK(a.l.ticks()[0] == Checklist::ByItself);
    a.l.toggle(0);                                          // refused; then the switch moves while told not to tick
    a.sim["x/batt"] = 0; a.quiet(); a.sim["x/batt"] = 1; a.quiet();
    CHECK(a.l.ticks()[0] == 0);
    a.run();
    CHECK(a.l.ticks()[0] == Checklist::ByItself);
    a.sim["x/batt"] = 0; a.quiet();
    CHECK(a.l.ticks()[0] == Checklist::ByItself);           // and unticks nothing either
    a.present = false; a.run();
    CHECK(a.l.met()[0] == -1 && a.l.ticks()[0] == Checklist::ByItself);  // no such dataref any more: what was done stays done
    a.l.restart();
    CHECK(a.l.current() == 0 && a.l.ticks()[1] == 0);
}

// What could not be read may have been a condition: such an item leaves the ticking to the pilot
void unsureItems() {
    const Profile p = read("checkdeck 2\n[A]\na\n  note: new\n  when: a/b = 1\nb\n  when: a/b = 1");
    Checklist l;
    l.load(p);
    const Reader yes = [](const Side &, double &v) { v = 1; return true; };
    for (int i = 0; i < 9; ++i) l.update(yes, 0.5);
    CHECK(l.met()[0] == -2 && !l.ticks()[0] && l.met()[1] == 1 && l.ticks()[1] == Checklist::ByItself);
    l.toggle(0);
    l.update(yes, 0.5);
    CHECK(l.ticks()[0] == Checklist::ByHand);
}

// An update of the aircraft took a dataref away: that item says so, the others go on
void aDatarefGoesAway() {
    Profile p = read("checkdeck 1\n[A]\na\n  note: new\n");      // its problem has to go with it
    std::string err;
    CHECK(parseProfile("checkdeck 1\n[A]\ngone\n  when: x/old = 0\n  when: x/new = 1\nthere\n  when: x/new = 1\nhand\n", p, err) && !p.problemCount);
    bool old = false;
    const Reader some = [&](const Side &s, double &v) { v = s.name == "x/new"; return s.name == "x/new" || old; };
    Checklist l;
    l.load(p);
    for (int i = 0; i < 20; ++i) l.update(some, 0.5);
    CHECK(l.met()[0] == -1 && !l.ticks()[0] && l.ticks()[1] == Checklist::ByItself);      // it may only be late
    for (int i = 0; i < 20; ++i) l.update(some, 0.5);
    CHECK(l.met()[0] == -2 && !l.ticks()[0] && l.met()[1] == 1 && l.met()[2] == -1);
    l.setCurrent(0);
    l.next();
    CHECK(l.ticks()[0] == Checklist::ByHand && l.current() == 2);
    l.next();
    CHECK(l.sectionDone(0));
    l.restart();
    old = true;                                        // it comes late, and then goes away in flight
    for (int i = 0; i < 4; ++i) l.update(some, 0.5);
    CHECK(l.met()[0] == 1 && l.ticks()[0] == Checklist::ByItself);
    old = false;
    for (int i = 0; i < 40; ++i) l.update(some, 0.5);
    CHECK(l.met()[0] == -2 && l.ticks()[0] == Checklist::ByItself);       // done is done
}

// A section that is done stays on show: the next press goes on, or, when asked to, the last tick does
void aFinishedSection() {
    Profile p;
    std::string err;
    CHECK(parseProfile("checkdeck 1\n[A]\na1\na2\n[B]\nb1\nb2\n[C]\nc1\n[E]\ngroup: X\ne1\n", p, err));
    Checklist k;
    k.load(p);
    k.next(); k.next();
    CHECK(k.current() == 1 && k.sectionDone(0));
    k.back();                                        // and "back" takes the last tick, not the one before it
    CHECK(k.current() == 1 && !k.ticks()[1] && k.ticks()[0] == Checklist::ByHand);
    k.next(); k.next();
    CHECK(k.current() == 2 && !k.ticks()[2]);        // on, ticking nothing there
    k.back();
    CHECK(k.current() == 1 && !k.ticks()[1]);        // from the top of the next one, back into this one
    k.toggle(1);
    CHECK(k.current() == 1 && k.ticks()[1]);         // its circle does the same as the button
    k.setSection(1); k.toggle(3); k.next();          // the last one first: to the one that was skipped, then stay
    CHECK(k.current() == 2 && k.sectionDone(1));
    k.back();
    CHECK(k.current() == 2 && !k.ticks()[2] && k.ticks()[3]);
    k.next(true);
    CHECK(k.current() == 4);
    k.next(); k.next();
    CHECK(k.current() == 4 && k.sectionDone(2));     // the end: never on into an emergency
    k.setSection(3); k.next(true); k.next();
    CHECK(k.current() == 5);                         // nor out of one
    k.restart(); k.next(); k.toggle(1, true);
    CHECK(k.current() == 2);
}

void howLongItHasToBeTrue() {
    Checklist l;
    l.load(read("checkdeck 1\n[A]\na\n  when: x/y = 1\nb\n"));
    const Reader yes = [](const Side &, double &v) { v = 1; return true; }, gone = [](const Side &, double &) { return false; };
    l.update(yes, 0.4375);
    CHECK(!l.ticks()[0] && l.met()[0] == 1 && l.current() == 0);
    l.update(yes, 0.0625);
    CHECK(l.ticks()[0] == Checklist::ByItself && l.current() == 1);
    // Away for a moment, twice: not the same as gone.
    l.update(gone, 10);
    l.update(yes, 0.25);
    l.update(gone, 14.5);
    CHECK(l.met()[0] == -1 && l.ticks()[0] == Checklist::ByItself);
    l.update(gone, 0.5);
    CHECK(l.met()[0] == -2);
}

// Nothing that is part of every flight: it still opens somewhere.
void onlyEmergencies() {
    Profile p;
    std::string err;
    Checklist l;
    l.load(read(kSample));
    l.toggle(0); l.setCurrent(3);
    CHECK(parseProfile("checkdeck 1\n[Fire]\ngroup: Emergencies\na\n", p, err));
    l.load(p);
    CHECK(l.current() == 0 && l.sectionOf(l.current()) == 0);
}

void nothingLoaded() {
    Checklist empty;
    empty.next(); empty.back(); empty.moveSection(1); empty.update([](const Side &, double &) { return false; }, 1); empty.toggle(0);
    CHECK(empty.current() == -1);
}

} // namespace

void testTicking() {
    Aircraft a;
    ticksItself(a);
    byHandAndOnward(a);
    goingAbout(a);
    toldNotTo(a);
    unsureItems();
    aDatarefGoesAway();
    aFinishedSection();
    howLongItHasToBeTrue();
    onlyEmergencies();
    nothingLoaded();
}
