#include "Checklist.h"
#include "Eye.h"
#include "Settings.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>

static int bad = 0, all = 0;
#define CHECK(x) do { ++all; if (!(x)) { ++bad; std::printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

static const char *kSample = "\xEF\xBB\xBF# made up\r\n" R"(checkdeck 1
name: Tést "x"
aircraft: t.acf, U.acf
choices: ILS | VOR

[A]
Batt | ON | Left console
  at: 0 0 -1
  when: x/batt[1] = 1
Talk: to them
-- Then --
Flaps | 0
	when: x/flap = 0

[ILS]
only for: ILS
ils
[VOR]
only for: VOR
vor
[Z]
Flaps
  when: x/flap = 0
[Fire]
group: Emergencies
one
two
)";

// A file with one item, and this in it: at the top, in the checklist, or under the item.
static std::string file(const std::string &top, const std::string &under = "") {
    return "checkdeck 1\n" + top + "\n[A]\nx\n" + under + "\n";
}

int main(int argc, char **argv) {
    Condition c;
    CHECK(parseCondition("sim/a/b[3] >= 1.5", c) && c.a.name == "sim/a/b" && c.a.index == 3 && c.op == 'g' && c.b.number == 1.5);
    CHECK(parseCondition("a/b=c/d", c) && c.b.name == "c/d");
    CHECK(parseCondition("a/b != -1", c) && c.op == '!' && c.b.number == -1);
    CHECK(!parseCondition("a/b", c));
    CHECK(!parseCondition("ab = 1", c));
    CHECK(!parseCondition("a/b[x] = 1", c));
    CHECK(!parseCondition("a/b = ", c));

    Profile p;
    std::string err;
    CHECK(parseProfile(kSample, p, err));
    CHECK(p.name == "T\xC3\xA9st \"x\"" && p.items.size() == 8 && p.sections.size() == 5 && p.sections[4].group == "Emergencies");
    CHECK(p.items[0].action == "ON" && p.items[0].panel == "Left console" && p.items[0].line == 8 && p.items[1].text == "Talk: to them" && p.items[2].heading == "Then" && p.items[3].heading.empty());
    CHECK(isFor(p, "T.ACF") && isFor(p, "u.acf") && !isFor(p, "v.acf") && isFor(Profile(), "v.acf"));
    CHECK(quoted("a\"\\\n") == "\"a\\\"\\\\\\u000a\"");
    CHECK(toJson(p).find("{\"text\":\"Batt\",\"action\":\"ON\",\"panel\":\"Left console\",\"heading\":\"\",\"line\":8,\"view\":true}") != std::string::npos);
    auto refuses = [&](const std::string &f, const char *why) { err.clear(); return !parseProfile(f, p, err) && err.find(why) != std::string::npos; };
    CHECK(refuses("", "empty"));
    CHECK(refuses("sw_checklist:Before start", "line 1: a checklist file starts with"));
    CHECK(refuses("checkdeck 1\n", "no items"));
    CHECK(refuses("checkdeck 1\n[A]\n  when: a/b = 1", "line 3"));
    CHECK(refuses("checkdeck 1\nBatt | ON", "line 2"));
    CHECK(refuses("checkdeck 1\n[A]\nonly for: ILS\nx", "not one of the choices"));
    CHECK(refuses("checkdeck 1\n[A]\na | b | c | d", "three parts"));
    CHECK(refuses("checkdeck 1\n[A]\n| b", "needs a name"));
    CHECK(refuses(file("", "  when: nonsense"), "line 5: cannot read"));
    CHECK(refuses(file("", "  at: 1 2"), "three numbers"));
    CHECK(refuses(file("", "  at: 1 2 3 4"), "three numbers"));
    CHECK(refuses(file("", "  ring: big"), "ring needs"));
    CHECK(refuses(file("", "  wehn: a/b = 1"), "expected when"));

    std::map<std::string, double> sim{{"x/batt", 0}, {"x/flap", 0}};
    bool present = true;
    Reader read = [&](const Side &s, double &v) { if (!present || !sim.count(s.name)) return false; v = sim[s.name]; return true; };
    CHECK(parseProfile(kSample, p, err));
    Checklist l;
    l.load(p);
    auto run = [&] { for (int i = 0; i < 4; ++i) l.update(read, 0.2); };
    run();
    CHECK(l.current() == 0 && l.ticks()[0] == 0 && l.met()[0] == 0);
    CHECK(l.ticks()[2] == Checklist::ByItself);          // already right in this section
    CHECK(l.ticks()[5] == 0 && l.met()[5] == 1);         // same switch, later section: not before its time
    sim["x/batt"] = 1;
    l.update(read, 0.2);
    CHECK(l.ticks()[0] == 0);                            // passing through does not count
    run();
    CHECK(l.ticks()[0] == Checklist::ByItself && l.current() == 1);
    sim["x/batt"] = 0; run();
    CHECK(l.ticks()[0] == 0);                            // set back: open again
    sim["x/batt"] = 1; run();
    l.next();                                            // "Talk", by hand, the last open one
    CHECK(l.ticks()[1] == Checklist::ByHand && l.current() == 3);
    l.back();
    CHECK(l.current() == 1 && l.ticks()[1] == 0);
    l.setChoice(1);
    l.next();
    CHECK(l.current() == 4);                             // VOR picked: ILS is not in the way
    l.setChoice(0);
    CHECK(l.current() == 3);
    l.next();
    CHECK(l.current() == 5);
    run();
    CHECK(l.ticks()[5] == Checklist::ByItself && l.current() == 5);
    l.toggle(5); run();
    CHECK(l.ticks()[5] == 0);                            // unticked by hand stays so...
    sim["x/flap"] = 1; run(); sim["x/flap"] = 0; run();
    CHECK(l.ticks()[5] == Checklist::ByItself);          // ...until the switch moves
    l.next();
    CHECK(l.current() == 5);                             // the end: never on into an emergency
    l.toggle(6);
    CHECK(l.ticks()[6] == 1 && l.current() == 7 && l.sectionDone(4) == false);
    l.setCurrent(99); l.toggle(-5); l.resetSection(77); l.setChoice(9);
    CHECK(l.current() == 7);
    l.setCurrent(5); l.moveSection(-1);
    CHECK(l.sectionOf(l.current()) == 1);
    l.moveSection(-1); l.moveSection(-1);
    CHECK(l.sectionOf(l.current()) == 0);
    run();
    CHECK(l.current() == 0);                             // looking at a finished item again: it stays
    l.step(1);
    CHECK(l.current() == 1 && l.ticks()[0] == Checklist::ByItself);
    l.setCurrent(2); l.step(1);
    CHECK(l.current() == 3);
    l.step(1);
    CHECK(l.current() == 5);                             // past the approach that is not picked
    l.step(1);
    CHECK(l.current() == 5);                             // and not into an emergency
    l.setSection(4);
    CHECK(l.current() == 7 && l.ticked(4) == 1);         // the first open one
    l.step(-1); l.step(-1);
    CHECK(l.current() == 6);
    l.setSection(0); l.setSection(99);
    CHECK(l.sectionOf(l.current()) == 0);
    l.restart();
    for (int i = 0; i < 4; ++i) l.update(read, 0.2, false);
    CHECK(l.ticks()[0] == 0 && l.met()[0] == 1);         // told not to tick by itself
    run();
    CHECK(l.ticks()[0] == Checklist::ByItself);
    l.toggle(0);                                         // refused; then the switch moves while told not to tick
    auto quiet = [&] { for (int i = 0; i < 4; ++i) l.update(read, 0.2, false); };
    sim["x/batt"] = 0; quiet(); sim["x/batt"] = 1; quiet();
    CHECK(l.ticks()[0] == 0);
    run();
    CHECK(l.ticks()[0] == Checklist::ByItself);
    sim["x/batt"] = 0; quiet();
    CHECK(l.ticks()[0] == Checklist::ByItself);          // and unticks nothing either
    present = false; run();
    CHECK(l.met()[0] == -1 && l.ticks()[0] == 0);        // no such dataref: we do not guess
    l.restart();
    CHECK(l.current() == 0 && l.ticks()[1] == 0);
    Checklist empty;
    empty.next(); empty.back(); empty.moveSection(1); empty.update(read, 1); empty.toggle(0);
    CHECK(empty.current() == -1);

    // Where the pilot sits, when the checklist says so
    Profile st;
    CHECK(parseProfile(file("seat: -0.34 0.795 -4.652"), st, err) && st.hasSeat && st.seat.y == 0.795);
    CHECK(refuses(file("seat: 1 2"), "seat"));

    Settings o, o2;
    o.lookBack = 0; o.left = -1920; o.textSize = 2; o.selfTick = 1;
    o2.read(o.text() + "\nnonsense\ntext_size 9\nself_tick\n");
    CHECK(Settings().selfTick == 0);                     // ticking by itself is asked for, not given
    CHECK(o2 == o && o2.textSize == 2 && o2.selfTick == 1 && !(o == Settings()));

    // The eye: every control of an item must land on the screen, the middle in its middle.
    Item it;
    it.at = {{-0.654, 0.158, -5.057}, {-0.577, 0.152, -5.057}};
    const Vec3 seat{-0.34, 0.795, -4.652};
    const Pose e = lookAt(it, seat);
    double x, y, s;
    CHECK(project(e, {-0.6155, 0.155, -5.057}, 1920, 1080, x, y, s) && std::fabs(x - 960) < 1 && std::fabs(y - 540) < 1);
    for (const auto &a : it.at) CHECK(project(e, a, 1920, 1080, x, y, s) && x > 200 && x < 1720 && y > 200 && y < 880);
    // Straight in front of its panel, wherever the seat is: from above, and from the right
    Item up = it, side = it;
    up.hasFace = side.hasFace = true;
    up.face = {0, 1, 0.12}; side.face = {1, 0, 0};
    const Pose u1 = lookAt(up, seat), u2 = lookAt(up, {1, 2, 3}), sd = lookAt(side, seat);
    CHECK(u1.the < -80 && std::fabs(std::remainder(u1.psi, 360)) < 1e-6 && u1.y > 0.5 && u1.x == u2.x && u1.z == u2.z);
    CHECK(std::fabs(sd.psi - 270) < 1e-6 && std::fabs(sd.the) < 1e-6);
    CHECK(project(u1, it.at[0], 1920, 1080, x, y, s) && x < 960);
    CHECK(parseProfile(file("while looking: a/b = 0"), st, err) && st.looking.size() == 1);
    CHECK(refuses(file("while looking: a/b > 0"), "while looking"));
    CHECK(!project(e, {-0.34, 1.6, -4.0}, 1920, 1080, x, y, s));  // behind us
    Pose a, b; a.psi = 350; b.psi = 10;
    CHECK(std::fabs(std::remainder(blend(a, b, 0.5).psi, 360)) < 1e-6);
    CHECK(std::fabs(blend(a, b, 0).psi - 350) < 1e-6 && std::fabs(blend(a, b, 1).psi - 10) < 1e-6);

    for (int i = 1; i < argc; ++i) {                     // real checklists named on the command line
        std::ifstream f(argv[i], std::ios::binary);
        std::ostringstream o; o << f.rdbuf();
        Profile q;
        CHECK(parseProfile(o.str(), q, err));
        if (q.items.empty()) { std::printf("%s: %s\n", argv[i], err.c_str()); continue; }
        int look = 0, self = 0;
        for (const auto &j : q.items) {
            look += !j.at.empty(); self += !j.when.empty();
            if (j.at.empty()) continue;
            const Pose v = lookAt(j, q.hasSeat ? q.seat : seat);
            for (const auto &t : j.at)
                if (!project(v, t, 1920, 1080, x, y, s) || x < 60 || x > 1860 || y < 60 || y > 1020) { ++bad; std::printf("line %d: %s is off the screen: %.0f %.0f\n", j.line, j.text.c_str(), x, y); }
        }
        std::printf("%s: %zu items, %d with a place to look at, %d can tick themselves\n", argv[i], q.items.size(), look, self);
    }
    std::printf("%d checks, %d failed\n", all, bad);
    return bad != 0;
}
