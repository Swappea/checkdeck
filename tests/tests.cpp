#include "Checklist.h"
#include "Edit.h"
#include "Eye.h"
#include "Import.h"
#include "Phone.h"
#include "Link.h"
#include "Livery.h"
#include "Settings.h"

#ifdef _WIN32
#include <winsock2.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include <clocale>
#include <chrono>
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

// Every item, heading and checklist of a file, on one line.
static std::string shape(const Profile &p) {
    std::string o;
    for (const auto &s : p.sections) {
        o += "[" + s.name + (s.group.empty() ? "" : "/" + s.group) + (s.choice.empty() ? "" : "?" + s.choice) + "]";
        for (int i = s.first; i < s.first + s.count; ++i)
            o += (p.items[i].heading.empty() ? "" : "-" + p.items[i].heading + "-") + p.items[i].text + ".";
    }
    return o;
}

static void editing() {
    const std::string f = "checkdeck 1\n# mine\nname: N\nchoices: ILS | VOR\n\n# first list\n[A]\n# about a\na | ON | P\n  at: 1 2 3\n  # why\n  when: x/y = 1\nb\n-- H --\nc\n\n[I]\nonly for: ILS\ni\n\n[F]\ngroup: G\nf\n";
    Edited e;
    std::string err;
    auto after = [&](const std::string &change) { err.clear(); return edit(f, change, e, err) ? shape(e.profile) : "refused"; };
    auto was = [&] { std::string o; for (int i : e.was) o += std::to_string(i) + " "; return o; };

    CHECK(after("item 0\na | ON | P\n  at: 1 2 3\n  when: x/y = 1") == "[A]a.b.-H-c.[I?ILS]i.[F/G]f.");
    CHECK(e.item == 0 && e.section == 0 && was() == "0 1 2 3 4 ");
    CHECK(e.text.find("# mine\n") != std::string::npos && e.text.find("  # why\n") != std::string::npos && e.text.find("# about a\na | ON") != std::string::npos);
    CHECK(after("item 1\nb2 | OFF\nring: 0.05\n") == "[A]a.b2.-H-c.[I?ILS]i.[F/G]f." && e.profile.items[1].ring == 0.05 && e.item == 1);
    CHECK(e.text.size() == f.size() + std::string("2 | OFF  ring: 0.05\n").size());       // and nothing else
    CHECK(after("item 0\na") == "[A]a.b.-H-c.[I?ILS]i.[F/G]f." && e.profile.items[0].at.empty() && e.text.find("# why") != std::string::npos);
    CHECK(after("item 1\n | ON") == "refused" && err == "Give it a name.");
    CHECK(after("item 1\n[x]") == "refused" && after("item 1\n#x") == "refused" && after("item 1\n--x") == "refused" && after("item 9\nx") == "refused");
    CHECK(after("item 0\ngroup: x") == "refused" && after("item 1\na | b | c | d") == "refused" && after("item 0\na\nat: 1 2") == "refused");
    CHECK(after("heading 2\nNew") == "[A]a.b.-New-c.[I?ILS]i.[F/G]f." && after("heading 2\n") == "[A]a.b.c.[I?ILS]i.[F/G]f.");
    CHECK(after("heading 1\nK") == "[A]a.-K-b.-H-c.[I?ILS]i.[F/G]f." && e.item == 1);
    CHECK(after("add 0 0\nn") == "[A]a.n.b.-H-c.[I?ILS]i.[F/G]f." && e.item == 1 && was() == "0 -1 1 2 3 4 ");
    CHECK(after("add 1 -1\nn | X") == "[A]a.b.-H-c.[I?ILS]i.n.[F/G]f." && e.item == 4 && e.section == 1);
    CHECK(e.text.find("i\nn | X\n\n[F]") != std::string::npos);
    CHECK(after("add 1 0\nn") == "refused" && after("add 7 -1\nn") == "refused");
    CHECK(after("remove 1") == "[A]a.-H-c.[I?ILS]i.[F/G]f." && was() == "0 2 3 4 " && e.item == -1 && e.section == 0);
    CHECK(after("remove 2") == "[A]a.b.[I?ILS]i.[F/G]f." && e.text.find("-- H --") == std::string::npos);
    CHECK(after("remove 0") == "[A]b.-H-c.[I?ILS]i.[F/G]f." && e.text.find("why") == std::string::npos && e.text.find("about a") == std::string::npos);
    CHECK(after("move 0 1") == "[A]b.a.-H-c.[I?ILS]i.[F/G]f." && e.item == 1 && was() == "1 0 2 3 4 " && e.profile.items[1].at.size() == 1);
    CHECK(after("move 1 1") == "[A]a.-H-b.c.[I?ILS]i.[F/G]f." && after("move 2 -2") == "[A]a.c.b.[I?ILS]i.[F/G]f.");
    CHECK(after("move 0 99") == "[A]b.-H-c.a.[I?ILS]i.[F/G]f." && after("move 2 -99") == "[A]c.a.b.[I?ILS]i.[F/G]f.");
    CHECK(after("list 0\nA2\nonly for: VOR") == "[A2?VOR]a.b.-H-c.[I?ILS]i.[F/G]f." && after("list 1\nI") == "[A]a.b.-H-c.[I]i.[F/G]f.");
    CHECK(after("list 0\nA\nonly for: XX") == "refused" && after("list 0\n") == "refused");
    CHECK(after("add_list 0\nB") == "[A]a.b.-H-c.[B][I?ILS]i.[F/G]f." && e.section == 1 && e.item == -1 && e.text.find("c\n\n[B]\n\n[I]") != std::string::npos);
    CHECK(after("add_list -1\nB\ngroup: G") == "[A]a.b.-H-c.[I?ILS]i.[F/G]f.[B/G]" && e.text.find("f\n\n[B]\ngroup: G\n") != std::string::npos);
    CHECK(after("remove_list 0") == "[I?ILS]i.[F/G]f." && was() == "3 4 " && e.text.find("first list") == std::string::npos && e.section == 0);
    CHECK(after("move_list 0 1") == "[I?ILS]i.[A]a.b.-H-c.[F/G]f." && e.section == 1 && after("move_list 2 -9") == "[F/G]f.[A]a.b.-H-c.[I?ILS]i.");
    CHECK(e.text.find("f\n\n# first list\n[A]") != std::string::npos);
    CHECK(after("about\nname: M\nchoices: RNAV | VOR | X") == "refused" && err.find("only for \"ILS\"") != std::string::npos);
    CHECK(after("about\nname: M\nchoices: RNAV | VOR") == "[A]a.b.-H-c.[I?RNAV]i.[F/G]f." && e.profile.name == "M");
    CHECK(after("about\nchoices: ILS | VOR | X") != "refused" && e.profile.choices.size() == 3 && after("about\nchoices: ILS | ILS") == "refused");
    CHECK(after("dance") == "refused" && edit("nonsense", "move 0 1", e, err) == false);
    CHECK(after("about\naircraft: a.acf, b.acf") != "refused" && isFor(e.profile, "B.acf") && !isFor(e.profile, "c.acf") && e.profile.name == "N");
    const std::string win = "checkdeck 1\r\n[A]\r\na\r\nb\r\n";
    CHECK(edit(win, "move 0 1", e, err) && e.text == "checkdeck 1\r\n[A]\r\nb\r\na\r\n");
    CHECK(edit("checkdeck 1\n[A]\na", "about\nname: Z\nchoices: q", e, err) && e.text == "checkdeck 1\nname: Z\nchoices: q\n[A]\na\n");
    CHECK(!edit("checkdeck 1\n[A]\na", "remove 0", e, err) && err.find("one item at least") != std::string::npos);
    CHECK(edit(newFile("My jet", "jet.acf"), "item 0\nBattery | ON", e, err) && isFor(e.profile, "jet.acf") && !isFor(e.profile, "x.acf") && e.profile.name == "My jet");

    // Editing keeps what is ticked, and where one was
    Checklist l;
    Profile p;
    CHECK(parseProfile(f, p, err));
    l.load(p);
    l.setChoice(1); l.toggle(0); l.setCurrent(2);
    CHECK(edit(f, "move 0 1", e, err));
    l.replace(e.profile, e.was);
    CHECK(l.ticks()[1] == 1 && l.ticks()[0] == 0 && l.current() == 2 && l.choice() == 1);
    CHECK(edit(e.text, "remove 2", e, err));
    l.replace(e.profile, e.was);
    CHECK(l.current() == 1 && l.ticks()[1] == 1 && l.ticks().size() == 4);
}

static void capturing() {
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

    CHECK(conditionFor("a/b[0]", 0, 1) == "a/b[0] = 1" && conditionFor("a/b", 1, 0) == "a/b = 0" && conditionFor("a/b", 0, 0.8) == "a/b > 0.4" && conditionFor("a/b", 0.8, 0.2) == "a/b < 0.5");
    CHECK(same(1, 1.004) && !same(0, 0.01));
    CHECK(likely("air/electrical/sw_batt1", "Batteries OFF", 1, 0) > likely("air/anim/light_x", "Batteries OFF", 1, 0));
    CHECK(likely("sim/cockpit2/switches/beacon_on", "Beacon ON", 0, 1) > likely("sim/cockpit2/electrical/bus_volts[0]", "Beacon ON", 27.9, 27.6));
    CHECK(worthWatching("a/b") && worthWatching("sim/cockpit2/x") && !worthWatching("sim/time/x") && !worthWatching("checkdeck/current"));
}

// Files and changes from somebody who means no good, or whose editor broke them.
static void hostile() {
    Profile p;
    std::string err;
    Condition c;
    CHECK(!parseCondition("a/b = nan", c) && !parseCondition("a/b = inf", c) && !parseCondition("a/b = 1e999", c) && !parseCondition("a/b[-1] = 1", c));
    CHECK(!parseCondition("a/b[99999999999] = 1", c) && parseCondition("a/b[7] >= -.5e1", c) && c.b.number == -5);
    for (const char *bad : {"  at: nan 0 0", "  ring: inf", "  zoom: 1e999"}) {
        CHECK(parseProfile(file("", bad), p, err) && p.problemCount == 1);
        for (const auto &i : p.items) CHECK(i.ring == 0 && i.fov == 0 && i.at.size() < 2);
    }
    CHECK(parseProfile(file("while looking: sim/operation/failures/rel_engfai0 = 6"), p, err) && p.looking.empty() && p.problems[0].text.find("sim/graphics/") != std::string::npos);
    CHECK(parseProfile(file("while looking: checkdeck/reset_section = 0"), p, err) && p.looking.empty() && p.problemCount == 1);      // would untick
    CHECK(parseProfile(file("while looking: sim/graphicsx = 1"), p, err) && p.looking.empty() && parseProfile(file("while looking: sim/graphics/view/hide_yoke = 1"), p, err) && p.looking.size() == 1 && !p.problemCount);
    CHECK(parseProfile(file("") + [] { std::string s; for (int i = 0; i < 5000; ++i) s += "  nonsense\n"; return s; }(), p, err) && p.problems.size() == 100 && p.problemCount == 5000);
    CHECK(!parseProfile(file("") + std::string(3 << 20, '#'), p, err) && err.find("too large") != std::string::npos);

    Edited e;
    const std::string f = file("");
    for (const char *bad : {"", "item", "item x\nz", "remove -5", "remove 99999999999999", "add 99 0\nx", "add 0 1073741824\nx", "list -1\nx", "remove_list 7", "nonsense 1", "move_list -3 1"})
        CHECK(!edit(f, bad, e, err) && !err.empty());
    CHECK(edit(f, "move 0 2147483647", e, err) && edit(f, "move 0 -2147483648", e, err) && edit(f, "move_list 0 99999999999", e, err));

    // Another plugin may switch the program to a comma.
    for (const char *german : {"de_DE.UTF-8", "de-DE", "German"}) if (std::setlocale(LC_ALL, german)) break;
    CHECK(conditionFor("a/b", 29.91, 29.92) == "a/b > 29.915" && conditionFor("a/b", 1013.2, 1012.9) == "a/b < 1013");
    CHECK(parseCondition("a/b > 0.5", c) && c.b.number == 0.5 && conditionFor("a/b", 0, 0.5) == "a/b > 0.25");
    std::setlocale(LC_ALL, "C");
}

// A checklist for Xchecklist, made up, with what real ones have in them.
static void importing() {
    const std::string f = "\xEF\xBB\xBF" R"(# mine
sw_define_colour:red:1.0,0.0,0.0
sw_checklist:<<< BEFORE START >>>:Menu name
sw_rcolsize:110
sw_itemvoid:
sw_itemvoid_c:\red\::::: OVERHEAD :::::
sw_item:Battery|ON:sim/a/battery_on[0]:1
@sw_item_c:\red\Oil/fuel (2)|\green\CHECK:(x/oil:>0.5)&&((x/fuel:10|20)&&(x/pump:!0))
sw_iteminfo:Speed:sim/a/speed:<={x/limit}
sw_item:Lights|ON:(x/a:1)||(x/b:1)
sw_item:Moved|YES:x/a:><0
sw_item:New|OK::({x/a} == 1) && ({x/b} >= 2)
sw_item:Sum|OK:x/a:{x/b}+1
sw_item:Doors: CLOSED
sw_item:Only a name
sw_remark:DONE
sw_continue:TAXI
sw_checklist:EMERGENCY DESCENT
sw_item:group: masks|ON
sw_checklist:Nothing here
)";
    Imported r;
    Profile p;
    std::string err;
    CHECK(importXchecklist(f, "N", "my.acf", r, err) && r.items == 10 && r.linked == 4 && r.left == 3);
    CHECK(parseProfile(r.text, p, err) && p.name == "N" && isFor(p, "MY.acf") && p.sections.size() == 2 && p.items.size() == 10);
    if (p.items.size() != 10 || p.sections.size() != 2) return;
    CHECK(p.sections[0].name == "BEFORE START" && p.sections[1].group == "Emergencies" && p.sections[1].count == 1);
    CHECK(p.items[0].text == "Battery" && p.items[0].action == "ON" && p.items[0].heading == "OVERHEAD" && p.items[0].when.size() == 1 && p.items[0].when[0].a.index == 0);
    CHECK(p.items[1].text == "Oil/fuel (2)" && p.items[1].action == "CHECK" && p.items[1].when.size() == 4 && p.items[1].when[3].op == '!');
    CHECK(p.items[2].text == "Speed" && p.items[2].when.size() == 1 && p.items[2].when[0].b.name == "x/limit" && p.items[2].when[0].op == 'l');
    CHECK(p.items[3].when.empty() && p.items[4].when.empty() && p.items[6].when.empty() && p.items[5].when.size() == 2);
    CHECK(r.text.find("# Xchecklist: (x/a:1)||(x/b:1)\n") != std::string::npos);
    CHECK(p.items[7].text == "Doors" && p.items[7].action == "CLOSED" && p.items[8].text == "Only a name" && p.items[9].action == "ON");
    CHECK(!importXchecklist("", "N", "a", r, err) && !importXchecklist("sw_checklist:A\nsw_item:\nsw_item:|:\n", "N", "a", r, err) && !err.empty());
    CHECK(!importXchecklist("sw_item:) (\nsw_item:%(:a/b:1", "N", "a", r, err));
    CHECK(!importXchecklist("sw_item:x|y:" + std::string(100000, '(') + "a/b:1", "N", "a", r, err) || r.linked == 0);
}

static void placing() {
    const Box usual{60, 1350, 560, 550};                     // in a 2560 x 1440 X-Plane
    CHECK((placeOn(usual, 1440, 2560, 1440) == usual));
    CHECK(windowWord("\"drag\"\n") == Drag);           // as X-Plane 12.4.5 sends it
    CHECK(windowWord("\"drag\"") == Drag && windowWord("\"drop\"\n") == Drop && windowWord("\"corner\"\n") == Corner);
    CHECK(windowWord("\"right\"\n") == Right && windowWord("\"bottom\"\n") == Bottom && windowWord("\"left\"\n") == Left && windowWord("\"fits\"\n") == Fits);
    CHECK(windowWord("") == -1 && windowWord("\n") == -1 && windowWord("null") == -1 && windowWord("\"dragged\"") == -1);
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

static void ringing() {
    CHECK(ringShape(0.021, false) == 0 && ringShape(0.03, false) == 1 && ringShape(9, false) == 3 && ringShape(0.06, true) == 6);
    const Pose ahead = ringAt({0, 0, -2}, {0, 0, -1}, 0.02), below = ringAt({0, -1, 0}, {0, 0, 0}, 0.02), right = ringAt({1, 0, 0}, {0, 0, 0}, 0.02);
    CHECK(std::fabs(ahead.z + 1.983) < 1e-9 && std::fabs(ahead.psi) < 1e-9 && std::fabs(ahead.the) < 1e-9);
    CHECK(std::fabs(below.the + 90) < 1e-9 && std::fabs(right.psi - 90) < 1e-9 && right.x < 1);
    const Pose same = ringAt({1, 1, 1}, {1, 1, 1}, 0.02);
    CHECK(std::isfinite(same.x) && std::isfinite(same.psi) && std::isfinite(same.the));
}

// ---- the phone ----

#ifdef _WIN32
using Wire = SOCKET;
static void hangUp(Wire s) { closesocket(s); }
#else
using Wire = int;
static void hangUp(Wire s) { close(s); }
#endif
// Says it to a running server and gives what comes back: all of it, or until "enough" is in it.
static std::string talk(const std::string &address, const std::string &words, const std::string &enough = "") {
    sockaddr_in at{};
    at.sin_family = AF_INET;
    at.sin_port = htons(uint16_t(std::stoi(address.substr(address.find(':') + 1))));
    at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    const Wire s = socket(AF_INET, SOCK_STREAM, 0);
    std::string back;
    if (connect(s, reinterpret_cast<sockaddr *>(&at), sizeof at) == 0) {
        send(s, words.data(), int(words.size()), 0);
        char some[2048];
        while (enough.empty() || back.find(enough) == std::string::npos) {
            const auto n = recv(s, some, sizeof some, 0);
            if (n <= 0) break;
            back.append(some, size_t(n));
        }
    }
    hangUp(s);
    return back;
}

static void phoning() {
    Asked a;
    size_t used = 0;
    CHECK(readAsked("POST /do HTTP/1.1\r\nHost: 1.2.3.4\r\nX-A:  b c \r\nContent-Length: 4\r\n\r\nnextGET", a, used) == Reading::Done);
    CHECK(a.method == "POST" && a.path == "/do" && a.headers["x-a"] == "b c" && a.body == "next" && used == 71);
    CHECK(readAsked("GET / HTTP/1.1\r\nHost: x\r\n", a, used) == Reading::More && readAsked("POST / HTTP/1.1\r\nContent-Length: 4\r\n\r\nne", a, used) == Reading::More);
    for (const char *bad : {"GET / HTTP/1.0\r\n\r\n", "GET\r\n\r\n", "\r\n\r\n", "GET / HTTP/1.1\r\nno colon\r\n\r\n", "GET / HTTP/1.1\r\n: x\r\n\r\n",
        "GET / HTTP/1.1\r\nHost: a\r\nhost: b\r\n\r\n", "POST / HTTP/1.1\r\nContent-Length: 65\r\n\r\n", "POST / HTTP/1.1\r\nContent-Length: -1\r\n\r\n",
        "POST / HTTP/1.1\r\nContent-Length: 99999999999\r\n\r\n", "POST / HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n"})
        CHECK(readAsked(bad, a, used) == Reading::Bad);
    CHECK(readAsked(std::string(9000, 'a'), a, used) == Reading::Bad);

    Pressed p;
    CHECK(readPressed("toggle 12", p) && p.number && p.value == 12 && readPressed("look_at -1", p) && p.value == -1 && readPressed("next_and_look", p) && !p.number && readPressed("section/next", p) && readPressed("checklist/reset", p) && readPressed("settings/auto_next 1", p));
    for (const char *no : {"", " ", "edit", "edit 1", "window_open 0", "window/hide", "window/toggle", "checklist/auto_next", "window/pop_out", "checklist/reload", "checklist/self_tick", "section/", "/next", "toggle", "next 1", "toggle x", "toggle 1 2", "toggle -", "toggle 99999999", "settings/aircraft_folder_first 1", "phone 2"})
        CHECK(!readPressed(no, p));
    CHECK(isHome(0xC0A80105) && isHome(0x7F000001) && isHome(0x0A000001) && isHome(0xAC1F0001) && !isHome(0xAC200001) && !isHome(0x08080808));
    const std::string code = newCode();
    CHECK(code.size() == 9 && code[4] == '-' && code != newCode() && sameCode(code, code) && !sameCode("", code) && !sameCode("", "") && !sameCode(code.substr(0, 8), code));
    CHECK(sameCode("ab cd-ef23", "ABCD-EF23") && !sameCode("ABCD-EF24", "ABCD-EF23"));

    Phone phone;
    Page page;
    page["/"] = {"text/html", "hello"};
    CHECK(phone.start(false, "ABCD-EF23", page) && phone.on() && phone.address().compare(0, 10, "127.0.0.1:") == 0);
    if (!phone.on()) return;
    const std::string at = phone.address(), host = "Host: " + at + "\r\n", mine = host + "X-CheckDeck-Code: abcdef23\r\n";
    const auto starts = [](const std::string &s, const char *with) { return s.compare(0, std::string(with).size(), with) == 0; };
    std::string got = talk(at, "GET / HTTP/1.1\r\n" + host + "\r\n");
    CHECK(starts(got, "HTTP/1.1 200") && got.find("\r\n\r\nhello") != std::string::npos && got.find("Content-Security-Policy") != std::string::npos && got.find("Access-Control") == std::string::npos);
    CHECK(starts(talk(at, "GET /../CheckDeck.key HTTP/1.1\r\n" + mine + "\r\n"), "HTTP/1.1 404"));
    CHECK(starts(talk(at, "GET / HTTP/1.1\r\nHost: evil.example\r\n\r\n"), "HTTP/1.1 403") && starts(talk(at, "GET / HTTP/1.1\r\n\r\n"), "HTTP/1.1 403"));
    CHECK(starts(talk(at, "POST /do HTTP/1.1\r\n" + mine + "Origin: http://evil.example\r\nContent-Length: 4\r\n\r\nnext"), "HTTP/1.1 403"));
    CHECK(starts(talk(at, "GET /live HTTP/1.1\r\n" + host + "\r\n"), "HTTP/1.1 401") && starts(talk(at, "OPTIONS /do HTTP/1.1\r\n" + host + "\r\n"), "HTTP/1.1 404"));
    CHECK(starts(talk(at, "rubbish\r\n\r\n"), "HTTP/1.1 400"));
    CHECK(phone.pressed().empty());
    const std::string of = "X-CheckDeck-Revision: 7\r\n";
    CHECK(starts(talk(at, "POST /do HTTP/1.1\r\n" + mine + of + "Origin: http://" + at + "\r\nContent-Length: 8\r\n\r\ntoggle 3"), "HTTP/1.1 200"));
    CHECK(starts(talk(at, "POST /do HTTP/1.1\r\n" + mine + of + "Content-Length: 6\r\n\r\nreload"), "HTTP/1.1 400"));
    for (const char *no : {"", "X-CheckDeck-Revision: \r\n", "X-CheckDeck-Revision: -7\r\n", "X-CheckDeck-Revision: 9999999999\r\n"})       // pressed in which checklist?
        CHECK(starts(talk(at, "POST /do HTTP/1.1\r\n" + mine + no + "Content-Length: 8\r\n\r\ntoggle 4"), "HTTP/1.1 400"));
    const auto heard = phone.pressed();
    CHECK(heard.size() == 1 && heard[0].name == "toggle" && heard[0].value == 3 && heard[0].of == 7 && phone.pressed().empty());
    phone.tell("state", "{\"a\":1}");
    phone.tell("list", "null");
    CHECK(talk(at, "GET /live HTTP/1.1\r\n" + mine + "\r\n", "\"a\":1}}\n").find("{\"list\":null}\n{\"state\":{\"a\":1}}\n") != std::string::npos);
    std::string last;
    for (int i = 0; i < 11; ++i) last = talk(at, "GET /live HTTP/1.1\r\n" + host + "X-CheckDeck-Code: AAAA-AAA" + char('A' + i) + "\r\n\r\n");
    CHECK(starts(last, "HTTP/1.1 429") && starts(talk(at, "GET /live HTTP/1.1\r\n" + mine + "\r\n"), "HTTP/1.1 429"));
    phone.stop();
    CHECK(!phone.on() && phone.address().empty() && talk(at, "GET / HTTP/1.1\r\n" + host + "\r\n").empty());
    CHECK(phone.start(false, "ABCD-EF23", page));          // and again, on the same port
}

// The editor and the reader have to mean the same item by the same number, or the wrong line goes.
void agreeing() {
    Edited e;
    std::string err;
    const std::string f = "checkdeck 1\nchoices: ILS\n[Approach]\n-- Electrical --\n# why\nonly for: ILS\nBattery\nBeacon\n";
    CHECK(edit(f, "remove 0", e, err) && e.profile.items.size() == 1 && e.profile.items[0].text == "Beacon" && e.profile.sections[0].choice == "ILS" && e.was == std::vector<int>{1});
    CHECK(edit(f, "item 1\nStrobe", e, err) && e.profile.items[0].text == "Battery" && e.profile.items[1].text == "Strobe" && e.text.find("# why") != std::string::npos);
    CHECK(edit(f, "list 0\nLanding\ngroup: Later", e, err) && e.profile.sections[0].group == "Later" && e.profile.sections[0].choice.empty() && e.text.find("only for") == std::string::npos);
    CHECK(edit(f, "remove 0", e, err) && edit(e.text, "remove 0\n", e, err) == false);               // a file needs one item
    CHECK(!edit("checkdeck 1\n[A]\n\r\r\na\nb\n", "remove 0", e, err) && err.find("text editor") != std::string::npos);      // the reader sees an item there, the editor a blank line

    // What the aircraft said about an item goes with its condition.
    Profile p;
    Checklist l;
    const auto yes = [](const Side &, double &v) { v = 1; return true; };
    const std::string linked = "checkdeck 1\n[A]\na\n  when: x/y = 1\nb\n";
    CHECK(parseProfile(linked, p, err));
    l.load(p);
    l.update(yes, 1, false);
    CHECK(l.met()[0] == 1 && edit(linked, "item 0\na", e, err));
    l.replace(e.profile, e.was);
    l.update(yes, 1, true);
    CHECK(l.met()[0] == -1 && !l.ticks()[0]);
    l.load(p);
    l.update(yes, 1, false);
    CHECK(edit(linked, "item 0\na | ON\nwhen: x/y = 1", e, err));
    l.replace(e.profile, e.was);
    CHECK(l.met()[0] == 1);

    // Nothing that is part of every flight: it still opens somewhere.
    CHECK(parseProfile("checkdeck 1\n[Fire]\ngroup: Emergencies\na\n", p, err));
    l.load(p);
    CHECK(l.current() == 0 && l.sectionOf(l.current()) == 0);

    Imported r;
    CHECK(importXchecklist("sw_item:Trim|-2\nsw_item:Speed|<=100\nsw_item:QNH|.5\nsw_item:- 3 -|...4\nsw_item:Flaps|--5--\nsw_item:Power|>10%", "N", "a", r, err));
    CHECK(r.text.find("Trim | -2\n") != std::string::npos && r.text.find("Speed | <=100\n") != std::string::npos && r.text.find("QNH | .5\n") != std::string::npos);
    CHECK(r.text.find("3 | 4\n") != std::string::npos && r.text.find("Flaps | 5\n") != std::string::npos && r.text.find("Power | >10%\n") != std::string::npos);
    const auto began = std::chrono::steady_clock::now();
    CHECK(importXchecklist("sw_item:x|y:" + std::string(100000, '(') + "a/b:1" + std::string(100000, ')'), "N", "a", r, err) && r.linked == 0);
    CHECK(std::chrono::steady_clock::now() - began < std::chrono::seconds(1));
}

int main(int argc, char **argv) {
    editing();
    agreeing();
    capturing();
    hostile();
    importing();
    phoning();
    ringing();
    placing();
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
    CHECK(toJson(p).find("{\"text\":\"Batt\",\"action\":\"ON\",\"panel\":\"Left console\",\"heading\":\"\",\"line\":8,\"view\":true,\"lines\":[\"at: 0 0 -1\",\"when: x/batt[1] = 1\"]}") != std::string::npos);
    auto refuses = [&](const std::string &f, const char *why) { err.clear(); return !parseProfile(f, p, err) && err.find(why) != std::string::npos; };
    CHECK(refuses("", "empty"));
    CHECK(refuses("sw_checklist:Before start", "line 1: a checklist file starts with"));
    CHECK(refuses("checkdeck 1\n", "no items"));
    CHECK(refuses("checkdeck one\n[A]\na", "starts with") && refuses("checkdeck 1 x\n[A]\na", "starts with") && refuses("checkdeck 0\n[A]\na", "starts with"));
    // One bad line costs that line, and says so: the rest of the checklist is there.
    auto leavesOut = [&](const std::string &f, int line, const char *why, int item, size_t items) {
        return parseProfile(f, p, err) && p.items.size() == items && p.problemCount == 1 && p.problems[0].line == line && p.problems[0].item == item &&
            p.problems[0].text.find(why) != std::string::npos && (item < 0 || p.items[size_t(item)].problem.find(why) != std::string::npos);
    };
    CHECK(leavesOut("checkdeck 1\n[A]\n  when: a/b = 1\na", 3, "belongs to an item", -1, 1) && p.items[0].when.empty());
    CHECK(leavesOut("checkdeck 1\nBatt | ON\n[A]\na", 2, "expected name", -1, 1));
    CHECK(leavesOut("checkdeck 1\nseat: 1 2\n[A]\na", 2, "three numbers", -1, 1) && !p.hasSeat);
    CHECK(leavesOut("checkdeck 1\n[A]\nonly for: ILS\nx", 3, "not one of the choices", -1, 1) && p.sections[0].choice.empty());
    CHECK(leavesOut("checkdeck 1\n[A]\na\n[B\nb", 4, "goes in [ ]", -1, 2) && p.sections.size() == 2 && p.sections[1].name == "B" && p.sections[1].count == 1);
    CHECK(leavesOut("checkdeck 1\n[]\na", 2, "goes in [ ]", -1, 1) && p.sections[0].name == "?");
    CHECK(leavesOut("checkdeck 1\n[A]\na | b | c | d\ne", 3, "three parts", 0, 2) && p.items[0].panel == "c");
    CHECK(leavesOut("checkdeck 1\n[A]\na\n| b\n  at: 1 2 3", 4, "needs a name", 1, 2) && p.items[0].at.empty() && p.items[1].action == "b");
    CHECK(leavesOut("checkdeck 1\n[A]\na\n  when: nonsense\n  when: c/d = 1\nb", 4, "cannot read", 0, 2) && p.items[0].unsure && !p.items[1].unsure);
    CHECK(leavesOut("checkdeck 1\n[A]\na\n  at: 1 2 3 4\n  at: 1 2 3", 4, "three numbers", 0, 1) && p.items[0].at.size() == 1 && !p.items[0].unsure);
    CHECK(leavesOut("checkdeck 1\n[A]\na\n  ring: big", 4, "ring needs", 0, 1) && leavesOut("checkdeck 1\n[A]\na\n  face: 0 0 0", 4, "face needs", 0, 1) && !p.items[0].hasFace);
    CHECK(leavesOut("checkdeck 1\n[A]\na\n  wehn: a/b = 1", 4, "expected when", 0, 1) && p.items[0].unsure);
    CHECK(leavesOut("checkdeck 2\n[A]\na", 1, "newer CheckDeck", -1, 1));
    CHECK(parseProfile("checkdeck 2\n[A]\na\n  note: new\n  when: a/b = 1\nb\n  when: a/b = 1", p, err) && p.problemCount == 2);
    CHECK(toJson(p).find("\"lines\":[\"note: new\",\"when: a/b = 1\"],\"problem\":\"line 4: expected when") != std::string::npos && toJson(p).find("],\"problems\":[\"line 1: this checklist is made for a newer CheckDeck") != std::string::npos);
    {   // What could not be read may have been a condition: such an item leaves the ticking to the pilot
        Checklist l;
        l.load(p);
        const Reader yes = [](const Side &, double &v) { v = 1; return true; };
        for (int i = 0; i < 9; ++i) l.update(yes, 0.5);
        CHECK(l.met()[0] == -2 && !l.ticks()[0] && l.met()[1] == 1 && l.ticks()[1] == Checklist::ByItself);
        l.toggle(0);
        l.update(yes, 0.5);
        CHECK(l.ticks()[0] == Checklist::ByHand);
    }
    {   // The editor leaves an old mistake where it is, and makes no new one
        Edited e;
        const std::string f = "checkdeck 1\n[A]\na\n  wehn: a/b = 1\nb\n";
        CHECK(edit(f, "item 1\nB", e, err) && e.text == "checkdeck 1\n[A]\na\n  wehn: a/b = 1\nB\n");
        CHECK(edit(f, "item 0\nA\nwehn: a/b = 1", e, err) && edit(f, "item 0\nA", e, err) && !e.profile.problemCount);
        CHECK(!edit(f, "item 1\nb\nwehn: a/b = 1", e, err) && err.find("line 6: expected when") == 0);
        CHECK(!edit(f, "item 1\nb\nwhen: nonsense", e, err) && err.find("line 6: cannot read") == 0);
        CHECK(edit("checkdeck 1\n[A]\n| x\nb\n", "item 1\nB", e, err) && e.text == "checkdeck 1\n[A]\n| x\nB\n");
    }
    {   // An update of the aircraft took a dataref away: that item says so, the others go on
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
    l.next(true);                                            // "Talk", by hand, the last open one
    CHECK(l.ticks()[1] == Checklist::ByHand && l.current() == 3);
    l.back();
    CHECK(l.current() == 1 && l.ticks()[1] == 0);
    l.setChoice(1);
    l.next(true);
    CHECK(l.current() == 4);                             // VOR picked: ILS is not in the way
    l.setChoice(0);
    CHECK(l.current() == 3);
    l.next(true);
    CHECK(l.current() == 5);
    run();
    CHECK(l.ticks()[5] == Checklist::ByItself && l.current() == 5);
    l.toggle(5); run();
    CHECK(l.ticks()[5] == 0);                            // unticked by hand stays so...
    sim["x/flap"] = 1; run(); sim["x/flap"] = 0; run();
    CHECK(l.ticks()[5] == Checklist::ByItself);          // ...until the switch moves
    l.next(true);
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
    CHECK(l.met()[0] == -1 && l.ticks()[0] == Checklist::ByItself);      // no such dataref any more: what was done stays done
    l.restart();
    CHECK(l.current() == 0 && l.ticks()[1] == 0);
    {   // A section that is done stays on show: the next press goes on, or, when asked to, the last tick does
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
    Checklist empty;
    empty.next(); empty.back(); empty.moveSection(1); empty.update(read, 1); empty.toggle(0);
    CHECK(empty.current() == -1);

    // Where the pilot sits, when the checklist says so
    Profile st;
    CHECK(parseProfile(file("seat: -0.34 0.795 -4.652"), st, err) && st.hasSeat && st.seat.y == 0.795);
    CHECK(parseProfile(file("seat: 1 2"), st, err) && !st.hasSeat && st.problemCount == 1);

    Settings o, o2;
    o.lookBack = 0; o.left = -1920; o.textSize = 2; o.selfTick = 1;
    o2.read(o.text() + "\nnonsense\ntext_size 9\nself_tick\n");
    CHECK(Settings().autoNext == 0 && Settings().ownFrame == 1);
    CHECK(std::string(kSettings[6].name) == "auto_next" && kSettings[0].value == &Settings::selfTick);      // the commands go by number
    CHECK(Settings().selfTick == 0);                     // ticking by itself is asked for, not given
    Settings mine, again;
    mine.used["my jet.acf"] = "Aircraft/My Jet/my jet_checkdeck_2.txt";
    again.read(mine.text() + "use\t\tx\nuse\ty\n");
    CHECK(again.used == mine.used && again.used.size() == 1);

    // A checklist for some liveries. An empty name is the aircraft's own paint
    Links &ls = mine.links;
    const std::vector<std::string> cfm = {"a321.acf", "a321_iae.acf"}, iae = {"a321_iae.acf", "a321.acf"};
    const std::set<std::string> there = {"Output/a.txt", "Output/b.txt"}, forIae = {"Output/b.txt"};
    for (const char *l : {"RYR winglets", "Ryanair EI-DHZ", ""}) link(ls, cfm, l, "Output/a.txt", there);
    CHECK(ls.size() == 3 && linkOf(ls, cfm, "RYR winglets", there) == "Output/a.txt" && linkOf(ls, cfm, "", there) == "Output/a.txt");
    CHECK(linkOf(ls, cfm, "Delta", there).empty() && linkOf(ls, {"other.acf"}, "RYR winglets", there).empty() && linkOf(ls, {}, "", there).empty());
    CHECK(linkOf(ls, iae, "RYR winglets", there) == "Output/a.txt");                            // liveries are shared, so are their links
    CHECK(linkOf(ls, cfm, "RYR winglets", forIae).empty());                                     // that checklist is gone
    again = Settings();
    again.read(mine.text() + "livery\t\tx\ty\nlivery\ta.acf\tx\t\nlivery\ta.acf\tx\nlivery\t\nlivery 1\n");
    CHECK(again.links == ls && again == mine);
    link(ls, iae, "RYR winglets", "Output/b.txt", there);                                       // changed from the other aircraft: for both
    CHECK(ls.size() == 3 && linkOf(ls, cfm, "RYR winglets", there) == "Output/b.txt");
    link(ls, cfm, "RYR winglets", "", there);
    CHECK(ls.size() == 2 && linkOf(ls, iae, "RYR winglets", there).empty());
    link(ls, iae, "", "Output/b.txt", forIae);                                                  // a.txt is not for this one, and stays with the other
    CHECK(linkOf(ls, cfm, "", there) == "Output/a.txt" && linkOf(ls, iae, "", there) == "Output/b.txt");
    link(ls, {}, "x", "Output/a.txt", there);
    CHECK(ls.size() == 3);

    // Names that belong together, whoever painted them
    using Names = std::vector<std::string>;
    using Some = std::set<std::string>;
    const Names some = {"Ryanair", "ryanair_2019_HD", "RYR winglets EI-DCL", "AXP Ryanair EI-GJK 737-8AS", "AXP Delta N3737C", "AXP KLM PH-BXW 737-800", "Delta", "KLM", "AXP Copa HP-1821CMP 737-800", "AXP Tuifly D-ATUK 737-800"};
    CHECK(alike({"737 Ryanair"}, some) == (Some{"Ryanair", "ryanair_2019_HD", "AXP Ryanair EI-GJK 737-8AS"}));
    CHECK(alike({"AXP Delta N3737C"}, some) == (Some{"AXP Delta N3737C", "Delta"}));             // most have AXP: it says nothing
    CHECK(alike({"RYR winglets EI-DCL"}, some) == (Some{"RYR winglets EI-DCL"}) && alike({"Boeing 737-800"}, some).empty() && alike({}, some).empty() && alike({"x"}, {}).empty());
    const Names a321 = {"(IAE) Spirit (N657NK)", "(IAE) Spirit (N658NK)", "Bamboo (CFM56 - clean version - VN-A227) 4K", "Bamboo Airways (LEAP - VN-A589) 8K", "IndiGo (VT-ILN) [NEO - LEAP)", "IndiGo (VT-IUA) [NEO - PW]",
        "Jet2 (Krakow - LEAP - G-SUNO) 4K", "Jet2 Holidays plain blue (LEAP - G-SUNx) 8K", "[IAE] Air Astana EI-KDA by alikhan (ulquiorra443)", "(PW+NEO) Air Astana (EI-KDD)", "[IAE] Other EI-KDX by alikhan (ulquiorra443)", "Durantula_jetBlue - N2016J", "JetBlue Balloons N957JB"};
    CHECK(alike({a321[0]}, a321) == (Some{a321[0], a321[1]}) && alike({a321[2]}, a321) == (Some{a321[2], a321[3]}) && alike({a321[4]}, a321) == (Some{a321[4], a321[5]}));
    CHECK(alike({a321[6]}, a321) == (Some{a321[6], a321[7]}) && alike({a321[8]}, a321) == (Some{a321[8], a321[9]}) && alike({a321[11]}, a321) == (Some{a321[11], a321[12]}));
    CHECK(alike({"(open", "[]", "- -", "\xc3\x9c", "()"}, {"(open", "[]", "- -", "\xc3\x9c", "()"}) == Some{"(open"});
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
    CHECK(parseProfile(file("while looking: a/b > 0"), st, err) && st.looking.empty() && st.problemCount == 1);
    CHECK(!project(e, {-0.34, 1.6, -4.0}, 1920, 1080, x, y, s));  // behind us
    Pose a, b; a.psi = 350; b.psi = 10;
    CHECK(std::fabs(std::remainder(blend(a, b, 0.5).psi, 360)) < 1e-6);
    CHECK(std::fabs(blend(a, b, 0).psi - 350) < 1e-6 && std::fabs(blend(a, b, 1).psi - 10) < 1e-6);
    // X-Plane shows the pitch it was given plus the sway: after many looks it has to be where it was
    double rest = -3;
    for (int i = 0; i < 100; ++i) { const double sway = i % 2 ? 0.058 : -1.5, shown = rest + sway; rest = unswayed(shown, shown, shown + sway); }
    CHECK(std::fabs(rest + 3) < 1e-6 && unswayed(5, 2, 2) == 5 && unswayed(5, 2, 8) == 5 && unswayed(5, 2, 90) == 5 && unswayed(5, 2, NAN) == 5);

    for (int i = 1; i < argc; ++i) {                     // real checklists named on the command line
        std::ifstream f(argv[i], std::ios::binary);
        std::ostringstream o; o << f.rdbuf();
        Profile q;
        CHECK(parseProfile(o.str(), q, err) && !q.problemCount);
        for (const auto &x : q.problems) std::printf("%s, line %d: %s\n", argv[i], x.line, x.text.c_str());
        if (q.items.empty()) { std::printf("%s: %s\n", argv[i], err.c_str()); continue; }
        int look = 0, self = 0;
        for (const auto &j : q.items) {
            look += !j.at.empty(); self += !j.when.empty();
            if (j.at.empty()) continue;
            const Pose v = lookAt(j, q.hasSeat ? q.seat : seat);
            for (const auto &t : j.at)
                if (!project(v, t, 1920, 1080, x, y, s) || x < 60 || x > 1860 || y < 60 || y > 1020) { ++bad; std::printf("line %d: %s is off the screen: %.0f %.0f\n", j.line, j.text.c_str(), x, y); }
        }
        // Every item written back as it is: not a letter of the file may change.
        std::string same = o.str();
        Edited w;
        if (!same.empty() && same.back() != '\n') same += '\n';
        for (size_t n = 0; n < q.items.size(); n += 7) {
            const Item &j = q.items[n];
            std::string ask = "item " + std::to_string(n) + "\n" + j.text + (j.action.empty() && j.panel.empty() ? "" : " | " + j.action) + (j.panel.empty() ? "" : " | " + j.panel);
            for (const auto &l : j.lines) ask += "\n" + l;
            CHECK(edit(same, ask, w, err) && w.text == same);
        }
        std::printf("%s: %zu items, %d with a place to look at, %d can tick themselves\n", argv[i], q.items.size(), look, self);
    }
    std::printf("%d checks, %d failed\n", all, bad);
    return bad != 0;
}
