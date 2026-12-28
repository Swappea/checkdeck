// Changes to a checklist file, line by line: what they do, and what stays as it was.
#include "Checklist.h"
#include "Edit.h"
#include "Lines.h"
#include "samples.h"

namespace {

const std::string kFile = "checkdeck 1\n# mine\nname: N\nchoices: ILS | VOR\n\n# first list\n[A]\n# about a\na | ON | P\n  at: 1 2 3\n  # why\n  when: x/y = 1\nb\n-- H --\nc\n\n[I]\nonly for: ILS\ni\n\n[F]\ngroup: G\nf\n";

// A change to kFile, and what is in it then
struct Changed {
    Edited e;
    std::string err;
    std::string after(const std::string &change) { err.clear(); return edit(kFile, change, e, err) ? shape(e.profile) : "refused"; }
    std::string was() const { std::string o; for (int i : e.was) o += std::to_string(i) + " "; return o; }
};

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

void changedItems() {
    Changed c;
    CHECK(c.after("item 0\na | ON | P\n  at: 1 2 3\n  when: x/y = 1") == "[A]a.b.-H-c.[I?ILS]i.[F/G]f.");
    CHECK(c.e.item == 0 && c.e.section == 0 && c.was() == "0 1 2 3 4 ");
    CHECK(c.e.text.find("# mine\n") != std::string::npos && c.e.text.find("  # why\n") != std::string::npos && c.e.text.find("# about a\na | ON") != std::string::npos);
    CHECK(c.after("item 1\nb2 | OFF\nring: 0.05\n") == "[A]a.b2.-H-c.[I?ILS]i.[F/G]f." && c.e.profile.items[1].ring == 0.05 && c.e.item == 1);
    CHECK(c.e.text.size() == kFile.size() + std::string("2 | OFF  ring: 0.05\n").size());       // and nothing else
    CHECK(c.after("item 0\na") == "[A]a.b.-H-c.[I?ILS]i.[F/G]f." && c.e.profile.items[0].at.empty() && c.e.text.find("# why") != std::string::npos);
    CHECK(c.after("item 1\n | ON") == "refused" && c.err == "Give it a name.");
    CHECK(c.after("item 1\n[x]") == "refused" && c.after("item 1\n#x") == "refused" && c.after("item 1\n--x") == "refused" && c.after("item 9\nx") == "refused");
    CHECK(c.after("item 0\ngroup: x") == "refused" && c.after("item 1\na | b | c | d") == "refused" && c.after("item 0\na\nat: 1 2") == "refused");
    CHECK(c.after("heading 2\nNew") == "[A]a.b.-New-c.[I?ILS]i.[F/G]f." && c.after("heading 2\n") == "[A]a.b.c.[I?ILS]i.[F/G]f.");
    CHECK(c.after("heading 1\nK") == "[A]a.-K-b.-H-c.[I?ILS]i.[F/G]f." && c.e.item == 1);
    CHECK(c.after("add 0 0\nn") == "[A]a.n.b.-H-c.[I?ILS]i.[F/G]f." && c.e.item == 1 && c.was() == "0 -1 1 2 3 4 ");
    CHECK(c.after("add 1 -1\nn | X") == "[A]a.b.-H-c.[I?ILS]i.n.[F/G]f." && c.e.item == 4 && c.e.section == 1);
    CHECK(c.e.text.find("i\nn | X\n\n[F]") != std::string::npos);
    CHECK(c.after("add 1 0\nn") == "refused" && c.after("add 7 -1\nn") == "refused");
    CHECK(c.after("remove 1") == "[A]a.-H-c.[I?ILS]i.[F/G]f." && c.was() == "0 2 3 4 " && c.e.item == -1 && c.e.section == 0);
    CHECK(c.after("remove 2") == "[A]a.b.[I?ILS]i.[F/G]f." && c.e.text.find("-- H --") == std::string::npos);
    CHECK(c.after("remove 0") == "[A]b.-H-c.[I?ILS]i.[F/G]f." && c.e.text.find("why") == std::string::npos && c.e.text.find("about a") == std::string::npos);
    CHECK(c.after("move 0 1") == "[A]b.a.-H-c.[I?ILS]i.[F/G]f." && c.e.item == 1 && c.was() == "1 0 2 3 4 " && c.e.profile.items[1].at.size() == 1);
    CHECK(c.after("move 1 1") == "[A]a.-H-b.c.[I?ILS]i.[F/G]f." && c.after("move 2 -2") == "[A]a.c.b.[I?ILS]i.[F/G]f.");
    CHECK(c.after("move 0 99") == "[A]b.-H-c.a.[I?ILS]i.[F/G]f." && c.after("move 2 -99") == "[A]c.a.b.[I?ILS]i.[F/G]f.");
}

void changedSections() {
    Changed c;
    CHECK(c.after("list 0\nA2\nonly for: VOR") == "[A2?VOR]a.b.-H-c.[I?ILS]i.[F/G]f." && c.after("list 1\nI") == "[A]a.b.-H-c.[I]i.[F/G]f.");
    CHECK(c.after("list 0\nA\nonly for: XX") == "refused" && c.after("list 0\n") == "refused");
    CHECK(c.after("add_list 0\nB") == "[A]a.b.-H-c.[B][I?ILS]i.[F/G]f." && c.e.section == 1 && c.e.item == -1 && c.e.text.find("c\n\n[B]\n\n[I]") != std::string::npos);
    CHECK(c.after("add_list -1\nB\ngroup: G") == "[A]a.b.-H-c.[I?ILS]i.[F/G]f.[B/G]" && c.e.text.find("f\n\n[B]\ngroup: G\n") != std::string::npos);
    CHECK(c.after("remove_list 0") == "[I?ILS]i.[F/G]f." && c.was() == "3 4 " && c.e.text.find("first list") == std::string::npos && c.e.section == 0);
    CHECK(c.after("move_list 0 1") == "[I?ILS]i.[A]a.b.-H-c.[F/G]f." && c.e.section == 1 && c.after("move_list 2 -9") == "[F/G]f.[A]a.b.-H-c.[I?ILS]i.");
    CHECK(c.e.text.find("f\n\n# first list\n[A]") != std::string::npos);
    CHECK(c.after("about\nname: M\nchoices: RNAV | VOR | X") == "refused" && c.err.find("only for \"ILS\"") != std::string::npos);
    CHECK(c.after("about\nname: M\nchoices: RNAV | VOR") == "[A]a.b.-H-c.[I?RNAV]i.[F/G]f." && c.e.profile.name == "M");
    CHECK(c.after("about\nchoices: ILS | VOR | X") != "refused" && c.e.profile.choices.size() == 3 && c.after("about\nchoices: ILS | ILS") == "refused");
    CHECK(c.after("dance") == "refused" && edit("nonsense", "move 0 1", c.e, c.err) == false);
    CHECK(c.after("about\naircraft: a.acf, b.acf") != "refused" && isFor(c.e.profile, "B.acf") && !isFor(c.e.profile, "c.acf") && c.e.profile.name == "N");
}

void nothingIsLeftOfTheChangeBefore() {
    for (const char *next : {"list 0\nA2", "move 0 1", "remove 1", "add_list 0\nB"}) {
        Changed fresh, c;
        const std::string before = c.after("move 2 -99"), now = c.after(next);
        CHECK(before == "[A]c.a.b.[I?ILS]i.[F/G]f." && now == fresh.after(next) && c.was() == fresh.was());
        CHECK(c.e.text == fresh.e.text && c.e.item == fresh.e.item && c.e.section == fresh.e.section);
    }
}

void otherFiles() {
    Edited e;
    std::string err;
    CHECK(edit(kFile, "remove 1", e, err));              // the next result replaces this one
    const std::string win = "checkdeck 1\r\n[A]\r\na\r\nb\r\n";
    CHECK(edit(win, "move 0 1", e, err) && e.text == "checkdeck 1\r\n[A]\r\nb\r\na\r\n");
    CHECK(edit("checkdeck 1\n[A]\na", "about\nname: Z\nchoices: q", e, err) && e.text == "checkdeck 1\nname: Z\nchoices: q\n[A]\na\n");
    CHECK(!edit("checkdeck 1\n[A]\na", "remove 0", e, err) && err.find("one item at least") != std::string::npos);
    CHECK(edit(newFile("My jet", "jet.acf"), "item 0\nBattery | ON", e, err) && isFor(e.profile, "jet.acf") && !isFor(e.profile, "x.acf") && e.profile.name == "My jet");
}

void ticksStay() {
    Edited e;
    std::string err;
    // Editing keeps what is ticked, and where one was
    Checklist l;
    Profile p;
    CHECK(parseProfile(kFile, p, err));
    l.load(p);
    l.setChoice(1); l.toggle(0); l.setCurrent(2);
    CHECK(edit(kFile, "move 0 1", e, err));
    l.replace(e.profile, e.was);
    CHECK(l.ticks()[1] == 1 && l.ticks()[0] == 0 && l.current() == 2 && l.choice() == 1);
    CHECK(edit(e.text, "remove 2", e, err));
    l.replace(e.profile, e.was);
    CHECK(l.current() == 1 && l.ticks()[1] == 1 && l.ticks().size() == 4);
}

void aHeadingTakenOut() {
    Edited e;
    std::string error;
    CHECK(edit("checkdeck 1\n[A]\na\n-- H --\nb\n", "heading 1\n", e, error) && e.text == "checkdeck 1\n[A]\na\nb\n" && e.item == 1);
    CHECK(edit("checkdeck 1\n[A]\na\nb\n", "heading 1\n-- H", e, error) && e.text == "checkdeck 1\n[A]\na\n-- H --\nb\n");
}

// The editor leaves an old mistake where it is, and makes no new one
void oldMistakesStay() {
    std::string err;
    Edited e;
    const std::string f = "checkdeck 1\n[A]\na\n  wehn: a/b = 1\nb\n";
    CHECK(edit(f, "item 1\nB", e, err) && e.text == "checkdeck 1\n[A]\na\n  wehn: a/b = 1\nB\n");
    CHECK(edit(f, "item 0\nA\nwehn: a/b = 1", e, err) && edit(f, "item 0\nA", e, err) && !e.profile.problemCount);
    CHECK(!edit(f, "item 1\nb\nwehn: a/b = 1", e, err) && err.find("line 6: expected when") == 0);
    CHECK(!edit(f, "item 1\nb\nwhen: nonsense", e, err) && err.find("line 6: cannot read") == 0);
    CHECK(edit("checkdeck 1\n[A]\n| x\nb\n", "item 1\nB", e, err) && e.text == "checkdeck 1\n[A]\n| x\nB\n");
}

void oneProblemMoreThanWeKeep() {
    std::string f = "checkdeck 1\n[A]\na\n";
    for (int i = 0; i < 120; ++i) f += "  nonsense\n";
    Edited e;
    std::string error;
    CHECK(edit(f + "b\n", "item 1\nB", e, error) && e.profile.problemCount == 120);
    CHECK(!edit(f + "b\n", "item 1\nB\nnonsense", e, error) && has(error, "expected when"));
    CHECK(!edit(f, "fly 1", e, error) && error == "CheckDeck does not know how to do that: fly");
}

// They have to mean the same item by the same number, or the wrong line goes.
void theReaderAndTheEditorAgree() {
    Edited e;
    std::string err;
    const std::string f = "checkdeck 1\nchoices: ILS\n[Approach]\n-- Electrical --\n# why\nonly for: ILS\nBattery\nBeacon\n";
    CHECK(edit(f, "remove 0", e, err) && e.profile.items.size() == 1 && e.profile.items[0].text == "Beacon" && e.profile.sections[0].choice == "ILS" && e.was == std::vector<int>{1});
    CHECK(edit(f, "item 1\nStrobe", e, err) && e.profile.items[0].text == "Battery" && e.profile.items[1].text == "Strobe" && e.text.find("# why") != std::string::npos);
    CHECK(edit(f, "list 0\nLanding\ngroup: Later", e, err) && e.profile.sections[0].group == "Later" && e.profile.sections[0].choice.empty() && e.text.find("only for") == std::string::npos);
    CHECK(edit(f, "remove 0", e, err) && edit(e.text, "remove 0\n", e, err) == false);               // a file needs one item
    CHECK(!edit("checkdeck 1\n[A]\n\r\r\na\nb\n", "remove 0", e, err) && err.find("text editor") != std::string::npos);      // the reader sees an item there, the editor a blank line
}

void whatTheAircraftSaid() {
    Edited e;
    std::string err;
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
}

void hostileChanges() {
    std::string err;
    Edited e;
    const std::string f = file("");
    for (const char *bad : {"", "item", "item x\nz", "remove -5", "remove 99999999999999", "add 99 0\nx", "add 0 1073741824\nx", "list -1\nx", "remove_list 7", "nonsense 1", "move_list -3 1"})
        CHECK(!edit(f, bad, e, err) && !err.empty());
    CHECK(edit(f, "move 0 2147483647", e, err) && edit(f, "move 0 -2147483648", e, err) && edit(f, "move_list 0 99999999999", e, err));
}

} // namespace

void testChanges() {
    theLinesOfAFile();
    changedItems();
    changedSections();
    nothingIsLeftOfTheChangeBefore();
    otherFiles();
    ticksStay();
    aHeadingTakenOut();
    oldMistakesStay();
    oneProblemMoreThanWeKeep();
    theReaderAndTheEditorAgree();
    whatTheAircraftSaid();
    hostileChanges();
}
