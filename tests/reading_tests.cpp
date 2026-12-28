// Reading a checklist file: what is in it, and what one bad line costs.
#include "Link.h"
#include "samples.h"

#include <clocale>

namespace {

void conditions() {
    Condition c;
    CHECK(parseCondition("sim/a/b[3] >= 1.5", c) && c.a.name == "sim/a/b" && c.a.index == 3 && c.op == 'g' && c.b.number == 1.5);
    CHECK(parseCondition("a/b=c/d", c) && c.b.name == "c/d");
    CHECK(parseCondition("a/b != -1", c) && c.op == '!' && c.b.number == -1);
    CHECK(!parseCondition("a/b", c));
    CHECK(!parseCondition("ab = 1", c));
    CHECK(!parseCondition("a/b[x] = 1", c));
    CHECK(!parseCondition("a/b = ", c));
}

void aWholeFile() {
    Profile p;
    std::string err;
    CHECK(parseProfile(kSample, p, err));
    CHECK(p.name == "T\xC3\xA9st \"x\"" && p.items.size() == 8 && p.sections.size() == 5 && p.sections[4].group == "Emergencies");
    CHECK(p.items[0].action == "ON" && p.items[0].panel == "Left console" && p.items[0].line == 8 && p.items[1].text == "Talk: to them" && p.items[2].heading == "Then" && p.items[3].heading.empty());
    CHECK(isFor(p, "T.ACF") && isFor(p, "u.acf") && !isFor(p, "v.acf") && isFor(Profile(), "v.acf"));
    CHECK(quoted("a\"\\\n") == "\"a\\\"\\\\\\u000a\"");
    CHECK(toJson(p).find("{\"text\":\"Batt\",\"action\":\"ON\",\"panel\":\"Left console\",\"heading\":\"\",\"line\":8,\"view\":true,\"lines\":[\"at: 0 0 -1\",\"when: x/batt[1] = 1\"]}") != std::string::npos);
}

void whatIsNoChecklist() {
    Profile p = read(kSample);
    std::string err;
    auto refuses = [&](const std::string &f, const char *why) { err.clear(); return !parseProfile(f, p, err) && err.find(why) != std::string::npos; };
    CHECK(refuses("", "empty"));
    CHECK(refuses("sw_checklist:Before start", "line 1: a checklist file starts with"));
    CHECK(refuses("checkdeck 1\n", "no items"));
    CHECK(refuses("checkdeck one\n[A]\na", "starts with") && refuses("checkdeck 1 x\n[A]\na", "starts with") && refuses("checkdeck 0\n[A]\na", "starts with"));
}

// One bad line costs that line, and says so: the rest of the checklist is there.
void oneBadLine() {
    Profile p = read(kSample);          // none of it may be left after the next file
    std::string err;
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
}

void madeForANewerOne() {
    Profile p = read(kSample);
    std::string err;
    CHECK(parseProfile("checkdeck 2\n[A]\na\n  note: new\n  when: a/b = 1\nb\n  when: a/b = 1", p, err) && p.problemCount == 2);
    CHECK(toJson(p).find("\"lines\":[\"note: new\",\"when: a/b = 1\"],\"problem\":\"line 4: expected when") != std::string::npos && toJson(p).find("],\"problems\":[\"line 1: this checklist is made for a newer CheckDeck") != std::string::npos);
}

void nothingIsLeftOfTheFileBefore() {
    const std::string before = "checkdeck 2\nname: Old\naircraft: old.acf\nchoices: X | Y\nseat: 1 2 3\nwhile looking: a/b = 0\n[Old]\nonly for: X\nold\n  note: new\n";
    for (const std::string &next : {std::string(kSample), std::string("checkdeck 1\n[A]\na\n"), file("", "  nonsense")}) {
        Profile p = read(before);
        CHECK(p.problemCount == 2 && p.hasSeat && p.looking.size() == 1 && isFor(p, "old.acf"));
        const Profile fresh = read(next);
        std::string err;
        CHECK(parseProfile(next, p, err) && toJson(p) == toJson(fresh) && p.problemCount == fresh.problemCount);
        CHECK(!p.hasSeat && p.looking.empty() && isFor(p, "other.acf") == isFor(fresh, "other.acf") && !isFor(p, "old.acf") == !isFor(fresh, "old.acf"));
    }
}

void aboutASectionOnlyAboveItsItems() {
    const Profile p = read("checkdeck 1\nchoices: ILS\n[A]\n-- First --\nonly for: ILS\na\nonly for: ILS\ngroup: G | ON\n");
    CHECK(p.sections[0].choice == "ILS" && p.sections[0].group.empty() && p.items.size() == 3);
    CHECK(p.items[0].heading == "First" && p.items[1].heading.empty() && p.items[1].text == "only for: ILS" && p.items[2].text == "group: G");
}

void aProblemIsShownWhereItBelongs() {
    CHECK(toJson(read("checkdeck 1\nseat: 1\n[A]\na\n  at: 1\n")) == "{\"name\":\"\",\"choices\":[],\"sections\":[{\"name\":\"A\",\"choice\":\"\",\"group\":\"\",\"items\":["
        "{\"text\":\"a\",\"action\":\"\",\"panel\":\"\",\"heading\":\"\",\"line\":4,\"view\":false,\"lines\":[\"at: 1\"],\"problem\":\"line 5: at needs three numbers\"}]}],"
        "\"problems\":[\"line 2: seat needs three numbers\"]}");
}

void whereThePilotSits() {
    Profile st;
    std::string err;
    CHECK(parseProfile(file("seat: -0.34 0.795 -4.652"), st, err) && st.hasSeat && st.seat.y == 0.795);
    CHECK(parseProfile(file("seat: 1 2"), st, err) && !st.hasSeat && st.problemCount == 1);
}

void whatChangesWhileLooking() {
    Profile st = read(file("seat: 1 2"));
    std::string err;
    CHECK(parseProfile(file("while looking: a/b = 0"), st, err) && st.looking.size() == 1);
    CHECK(parseProfile(file("while looking: a/b > 0"), st, err) && st.looking.empty() && st.problemCount == 1);
}

// From somebody who means no good, or whose editor broke it.
void hostileNumbers() {
    Condition c;
    CHECK(!parseCondition("a/b = nan", c) && !parseCondition("a/b = inf", c) && !parseCondition("a/b = 1e999", c) && !parseCondition("a/b[-1] = 1", c));
    CHECK(!parseCondition("a/b[99999999999] = 1", c) && parseCondition("a/b[7] >= -.5e1", c) && c.b.number == -5);
}

void hostileFiles() {
    Profile p;
    std::string err;
    for (const char *bad : {"  at: nan 0 0", "  ring: inf", "  zoom: 1e999"}) {
        CHECK(parseProfile(file("", bad), p, err) && p.problemCount == 1);
        for (const auto &i : p.items) CHECK(i.ring == 0 && i.fov == 0 && i.at.size() < 2);
    }
    CHECK(parseProfile(file("while looking: sim/operation/failures/rel_engfai0 = 6"), p, err) && p.looking.empty() && p.problems[0].text.find("sim/graphics/") != std::string::npos);
    CHECK(parseProfile(file("while looking: checkdeck/reset_section = 0"), p, err) && p.looking.empty() && p.problemCount == 1);      // would untick
    CHECK(parseProfile(file("while looking: sim/graphicsx = 1"), p, err) && p.looking.empty() && parseProfile(file("while looking: sim/graphics/view/hide_yoke = 1"), p, err) && p.looking.size() == 1 && !p.problemCount);
    CHECK(parseProfile(file("") + [] { std::string s; for (int i = 0; i < 5000; ++i) s += "  nonsense\n"; return s; }(), p, err) && p.problems.size() == 100 && p.problemCount == 5000);
    CHECK(!parseProfile(file("") + std::string(3 << 20, '#'), p, err) && err.find("too large") != std::string::npos);
}

// Another plugin may switch the program to a comma.
void anotherPluginsComma() {
    Condition c;
    for (const char *german : {"de_DE.UTF-8", "de-DE", "German"}) if (std::setlocale(LC_ALL, german)) break;
    CHECK(conditionFor("a/b", 29.91, 29.92) == "a/b > 29.915" && conditionFor("a/b", 1013.2, 1012.9) == "a/b < 1013");
    CHECK(parseCondition("a/b > 0.5", c) && c.b.number == 0.5 && conditionFor("a/b", 0, 0.5) == "a/b > 0.25");
    std::setlocale(LC_ALL, "C");
}

} // namespace

void testReading() {
    conditions();
    aWholeFile();
    whatIsNoChecklist();
    oneBadLine();
    madeForANewerOne();
    nothingIsLeftOfTheFileBefore();
    aboutASectionOnlyAboveItsItems();
    aProblemIsShownWhereItBelongs();
    whereThePilotSits();
    whatChangesWhileLooking();
    hostileNumbers();
    hostileFiles();
    anotherPluginsComma();
}
