#include "Checklist.h"
#include "Eye.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>

static int bad = 0, all = 0;
#define CHECK(x) do { ++all; if (!(x)) { ++bad; std::printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

static const char *kSample = R"({"checkdeck":1,"name":"T\u00e9st \"x\"","aircraft":["t.acf"],"choices":["ILS","VOR"],"sections":[
 {"id":"a","name":"A","items":[{"id":"a.0","do":"Batt","set":"ON","at":[[0,0,-1]],"when":["x/batt[1] = 1"]},{"id":"a.1","do":"Talk"},{"id":"a.2","do":"Flaps","when":["x/flap = 0"]}]},
 {"id":"i","name":"ILS","choice":"ILS","items":[{"id":"i.0","do":"ils"}]},
 {"id":"v","name":"VOR","choice":"VOR","items":[{"id":"v.0","do":"vor"}]},
 {"id":"z","name":"Z","items":[{"id":"z.0","do":"Flaps","when":["x/flap = 0"]}]},
 {"id":"e","name":"Fire","extra":true,"items":[{"id":"e.0","do":"one"},{"id":"e.1","do":"two"}]}]})";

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
    CHECK(p.name == "T\xC3\xA9st \"x\"" && p.items.size() == 8 && p.sections.size() == 5);
    CHECK(!parseProfile("{\"checkdeck\":1,\n\"name\":}", p, err) && err.find("line 2") != std::string::npos);
    CHECK(!parseProfile("{}", p, err));
    CHECK(!parseProfile(std::string(1000, '['), p, err));
    CHECK(!parseProfile(R"({"checkdeck":1,"sections":[{"items":[{"id":"q","when":["nonsense"]}]}]})", p, err) && err.find("q") != std::string::npos);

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
    present = false; run();
    CHECK(l.met()[0] == -1 && l.ticks()[0] == 0);        // no such dataref: we do not guess
    l.restart();
    CHECK(l.current() == 0 && l.ticks()[1] == 0);
    Checklist empty;
    empty.next(); empty.back(); empty.moveSection(1); empty.update(read, 1); empty.toggle(0);
    CHECK(empty.current() == -1);

    // Where the pilot sits, when the checklist says so
    Profile st;
    CHECK(parseProfile(R"({"checkdeck":1,"name":"S","aircraft":["s.acf"],"seat":[-0.34,0.795,-4.652],"sections":[{"id":"a","name":"A","items":[{"id":"a.0","do":"x"}]}]})", st, err) && st.hasSeat && st.seat.y == 0.795);
    CHECK(!parseProfile(R"({"checkdeck":1,"name":"S","aircraft":["s.acf"],"seat":[1,2],"sections":[{"id":"a","name":"A","items":[{"id":"a.0","do":"x"}]}]})", st, err));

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
    CHECK(parseProfile(R"({"checkdeck":1,"name":"S","aircraft":["s.acf"],"while_looking":["a/b = 0"],"sections":[{"id":"a","name":"A","items":[{"id":"a.0","do":"x"}]}]})", st, err) && st.looking.size() == 1);
    CHECK(!parseProfile(R"({"checkdeck":1,"name":"S","aircraft":["s.acf"],"while_looking":["a/b > 0"],"sections":[{"id":"a","name":"A","items":[{"id":"a.0","do":"x"}]}]})", st, err));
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
            const Pose v = lookAt(j, seat);
            for (const auto &t : j.at)
                if (!project(v, t, 1920, 1080, x, y, s) || x < 60 || x > 1860 || y < 60 || y > 1020) { ++bad; std::printf("%s is off the screen: %.0f %.0f\n", j.id.c_str(), x, y); }
        }
        std::printf("%s: %zu items, %d with a place to look at, %d can tick themselves\n", argv[i], q.items.size(), look, self);
    }
    std::printf("%d checks, %d failed\n", all, bad);
    return bad != 0;
}
