// A checklist file: read, changed line by line, and made out of one for Xchecklist. And what
// ticks itself by the conditions in it.
#include "Checklist.h"
#include "Edit.h"
#include "Import.h"
#include "Lines.h"
#include "Livery.h"
#include "check.h"

#include <algorithm>

namespace {

bool has(const std::string &text, const std::string &part) { return text.find(part) != std::string::npos; }

Profile read(const std::string &file) {
    Profile p;
    std::string error;
    CHECK(parseProfile(file, p, error));
    return p;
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

void theLinesOfAFile() {
    const std::vector<std::string> lines = {"checkdeck 1", "", "# about A", "[A]", "# mine", "a", "  at: 1 2 3", "", "-- H --", "b", "", "# the end"};
    const Doc d = readLines(lines);
    CHECK(d.lists.size() == 1 && d.top.size() == 2 && d.lists[0].head.size() == 2 && d.lists[0].parts.size() == 3 && d.lists[0].tail.size() == 2);
    CHECK(d.at == std::vector<int>({6, 10}) && d.lists[0].parts[0].isItem && !d.lists[0].parts[1].isItem);
    std::vector<std::string> again;
    for (const auto &l : writeLines(d)) again.push_back(l.text);
    CHECK(again == lines);
    size_t list = 9, part = 9;
    CHECK(findItem(d, 1, list, part) && list == 0 && part == 2 && !findItem(d, 2, list, part) && !findItem(d, -1, list, part));
    CHECK(isKey("Only For : x", "only for") && !isKey("group x", "group") && valueOf("a: b: c ") == "b: c" && !startsWith("na", "name"));
}

void aHeadingTakenOut() {
    Edited e;
    std::string error;
    CHECK(edit("checkdeck 1\n[A]\na\n-- H --\nb\n", "heading 1\n", e, error) && e.text == "checkdeck 1\n[A]\na\nb\n" && e.item == 1);
    CHECK(edit("checkdeck 1\n[A]\na\nb\n", "heading 1\n-- H", e, error) && e.text == "checkdeck 1\n[A]\na\n-- H --\nb\n");
}

// Only the first hundred are kept, but the next one counts as well.
void oneProblemMoreThanWeKeep() {
    std::string f = "checkdeck 1\n[A]\na\n";
    for (int i = 0; i < 120; ++i) f += "  nonsense\n";
    Edited e;
    std::string error;
    CHECK(edit(f + "b\n", "item 1\nB", e, error) && e.profile.problemCount == 120);
    CHECK(!edit(f + "b\n", "item 1\nB\nnonsense", e, error) && has(error, "expected when"));
    CHECK(!edit(f, "fly 1", e, error) && error == "CheckDeck does not know how to do that: fly");
}

// A checklist for Xchecklist, made up, with what real ones have in them.
void importing() {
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

void moreFromXchecklist() {
    Imported r;
    std::string error;
    CHECK(importXchecklist("sw_itemvoid:Lost\nsw_checklist::Menu\nsw_item:Oil:a/b:10|20\nsw_itemvoid:Fuel\nsw_item:Next:({c/d} ! 1)&&(e/f:2)\nsw_item:Moved:a/b:+>3\n", "N", "a.acf", r, error));
    CHECK(has(r.text, "\n[Menu]\nOil\n  when: a/b >= 10\n  when: a/b <= 20\n-- Fuel --\nNext\n  when: c/d != 1\n  when: e/f = 2\nMoved\n  # Xchecklist: a/b:+>3\n") && r.linked == 2 && r.left == 1);
}

void wordsInTheNamesOfLiveries() {
    using Some = std::set<std::string>;
    CHECK(alike({"ABC12D"}, {"ABC12D", "ABC"}).empty() && alike({"Jet2"}, {"Jet2", "Jet2 old"}) == (Some{"Jet2", "Jet2 old"}));
    CHECK(alike({"Red_EI-DCL"}, {"Red_EI-DCL", "Pan_EI-DCL"}) == Some{"Red_EI-DCL"});
    CHECK(alike({"Red By Somebody"}, {"Red By Somebody", "Pan By Somebody"}) == Some{"Red By Somebody"});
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

} // namespace

void testFiles() {
    aboutASectionOnlyAboveItsItems();
    aProblemIsShownWhereItBelongs();
    theLinesOfAFile();
    aHeadingTakenOut();
    oneProblemMoreThanWeKeep();
    importing();
    moreFromXchecklist();
    wordsInTheNamesOfLiveries();
    howLongItHasToBeTrue();
}
