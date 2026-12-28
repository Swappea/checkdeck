// Checklists made out of some for Xchecklist.
#include "Import.h"
#include "samples.h"

#include <chrono>

namespace {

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

void numbersAndRulers() {
    std::string err;
    Imported r;
    CHECK(importXchecklist("sw_item:Trim|-2\nsw_item:Speed|<=100\nsw_item:QNH|.5\nsw_item:- 3 -|...4\nsw_item:Flaps|--5--\nsw_item:Power|>10%", "N", "a", r, err));
    CHECK(r.text.find("Trim | -2\n") != std::string::npos && r.text.find("Speed | <=100\n") != std::string::npos && r.text.find("QNH | .5\n") != std::string::npos);
    CHECK(r.text.find("3 | 4\n") != std::string::npos && r.text.find("Flaps | 5\n") != std::string::npos && r.text.find("Power | >10%\n") != std::string::npos);
}

// It must not take long to refuse them.
void manyBrackets() {
    Imported r;
    std::string err;
    CHECK(importXchecklist("sw_item:a|b:c/d:1", "N", "a", r, err) && r.linked == 1);         // which must not count for the next
    const auto began = std::chrono::steady_clock::now();
    CHECK(importXchecklist("sw_item:x|y:" + std::string(100000, '(') + "a/b:1" + std::string(100000, ')'), "N", "a", r, err) && r.linked == 0);
    CHECK(std::chrono::steady_clock::now() - began < std::chrono::seconds(1));
}

} // namespace

void testImport() {
    importing();
    moreFromXchecklist();
    numbersAndRulers();
    manyBrackets();
}
