// Which checklist is open, changing it, and making new ones.
#include "MadeUpHangar.h"
#include "check.h"

namespace {

void whichFileCounts() {
    Sim s;
    CHECK(s.begin().empty() && s.session.note() == "No checklist for a.acf" && !s.list.loaded() && s.session.json().empty());
    s.hangar.put(kShipped + "any.txt", checklist("Any", "b.acf, a.acf"));
    CHECK(s.begin() == kShipped + "any.txt" && s.session.note().empty() && s.list.loaded());
    s.hangar.put(kShipped + "a.txt", checklist("Shipped", ""));          // its name says whose it is
    CHECK(s.begin() == kShipped + "a.txt");
    s.hangar.put(kOwn + "nobody.txt", checklist("Nobody's", ""));        // and this one's does not
    s.hangar.put(kOwn + "b.txt", checklist("Another's", "b.acf"));
    CHECK(s.begin() == kShipped + "a.txt");
    s.hangar.put(kOwn + "a.txt", checklist("Own"));
    CHECK(s.begin() == kOwn + "a.txt");
    s.hangar.put(kFolder + "for checkdeck.txt", checklist("Third"));
    CHECK(s.begin() == kFolder + "for checkdeck.txt");
    s.hangar.put(kFolder + "checkdeck.txt", checklist("Second"));
    CHECK(s.begin() == kFolder + "checkdeck.txt");
    s.hangar.put(kFolder + "a_checkdeck.txt", checklist("First"));
    CHECK(s.begin() == kFolder + "a_checkdeck.txt");
    s.settings.aircraftFolderFirst = 0;
    s.settings.used["a.acf"] = kFolder + "checkdeck.txt";
    CHECK(s.begin() == kFolder + "checkdeck.txt");                       // the pilot's own choice wins over the order
    s.session.otherFolderFirst();
    CHECK(s.session.file() == kOwn + "a.txt" && s.settings.used.empty() && s.hangar.saves == 1);
    s.hangar.acf.clear();
    CHECK(s.begin().empty() && s.session.note() == "No aircraft yet");
}

void mistakesInFiles() {
    Sim s;
    s.hangar.put(kOwn + "a.txt", checklist("Own"));
    s.hangar.put(kFolder + "for checkdeck.txt", "nothing of ours");      // may be anybody's: the log says so, and the next one counts
    CHECK(s.begin() == kOwn + "a.txt" && s.hangar.said.find("for checkdeck.txt, ") != std::string::npos);
    s.hangar.put(kFolder + "checkdeck.txt", "nothing of ours");          // that one is theirs: say it, do not hide it
    CHECK(s.begin().empty() && s.session.note().find(kFolder + "checkdeck.txt, ") == 0 && !s.list.loaded());
    CHECK(s.session.change("remove 0").error == "There is no checklist to change.");
    s.hangar.put(kFolder + "checkdeck.txt", checklist("Mine") + "  when: rubbish\n");
    CHECK(s.begin() == kFolder + "checkdeck.txt" && s.hangar.said.find("left out, line 11") != std::string::npos);
    s.settings.used["a.acf"] = kFolder + "for checkdeck.txt";            // picked by the pilot: now it is no longer anybody's
    CHECK(s.begin().empty() && s.session.note().find(kFolder + "for checkdeck.txt, ") == 0);
}

void changingAndTakingBack() {
    Sim s;
    const std::string file = kFolder + "checkdeck.txt", before = checklist("Mine");
    s.hangar.put(file, before);
    s.begin();
    s.list.toggle(1);
    const int revision = s.session.revision();
    Answer a = s.session.change("add 0 0\nNew | ON");
    CHECK(a.error.empty() && a.item == 1 && s.session.revision() == revision + 1 && s.session.steps() == 1 && s.hangar.edited == 1);
    CHECK(s.hangar.get(file).find("# mine") != std::string::npos && s.hangar.get(file).find("New | ON") != std::string::npos);
    CHECK(s.hangar.get(file + ".bak") == before && s.session.json().find("\"New\"") != std::string::npos);
    CHECK(s.list.ticks() == std::vector<int>({0, 0, 1, 0}));             // the tick went along with its item
    a = s.session.change("remove 0");
    CHECK(a.error.empty() && s.hangar.get(file + ".bak") == before);     // still as it was before all of it
    CHECK(!s.session.change("item 77\nx").error.empty() && s.session.steps() == 2);
    CHECK(s.session.takeBack().error.empty() && s.session.takeBack().error.empty() && s.session.steps() == 0);
    CHECK(s.hangar.get(file) == before && s.list.ticks() == std::vector<int>({0, 1, 0}));
    CHECK(s.session.takeBack().error.empty() && s.hangar.get(file) == before);

    s.session.change("remove 0");
    s.hangar.put(file, checklist("Changed outside"));
    CHECK(!s.session.change("remove 0").error.empty() && s.hangar.get(file) == checklist("Changed outside"));
    CHECK(s.list.profile().name == "Changed outside" && s.session.steps() == 0);        // read again, and nothing to take back in it

    s.session.change("remove 0");
    s.hangar.put(file, checklist("Once more"));
    CHECK(!s.session.takeBack().error.empty() && s.hangar.get(file) == checklist("Once more"));
    for (int i = 0; i < 105; ++i) s.session.change("item 0\nName " + std::to_string(i));
    CHECK(s.session.steps() == 100);
    const int turn = s.session.turn();
    s.session.readAgain();
    CHECK(s.session.steps() == 0 && s.session.turn() != turn);           // the editor hears that there is nothing to take back any more
}

void notWritable() {
    Sim s;
    const std::string file = kFolder + "checkdeck.txt";
    s.hangar.put(file, checklist("Mine"));
    s.begin();
    const fs::path p = s.hangar.root() / fs::u8path(file);
    fs::permissions(p, fs::perms::owner_write, fs::perm_options::remove);
    const Answer a = s.session.change("remove 0");
    CHECK(a.error == "X-Plane may not write in Aircraft/F." && s.session.steps() == 0 && s.list.profile().items.size() == 3);
    CHECK(s.hangar.get(file) == checklist("Mine") && !s.hangar.there(file + ".checkdeck-new") && s.hangar.said.find("could not write " + file) != std::string::npos);
    fs::permissions(p, fs::perms::owner_write, fs::perm_options::add);
    fs::permissions(p.parent_path() / "checkdeck.txt.bak", fs::perms::owner_write, fs::perm_options::add);
}

// What came with CheckDeck is never written: a change makes the pilot's own copy.
void changingTheShippedOne() {
    Sim s;
    const std::string shipped = kShipped + "a.txt", copy = kOwn + "a.txt";
    s.hangar.put(shipped, checklist("Shipped"));
    s.begin();
    CHECK(s.session.link(shipped, "=Air One\n=Not there", true).error.empty() && s.linkOfLivery("Air One") == shipped && s.settings.links.size() == 1);
    CHECK(s.settings.used["a.acf"] == shipped);                          // settled with the first link
    CHECK(s.session.change("remove 0").error.empty());
    CHECK(s.hangar.get(shipped) == checklist("Shipped") && !s.hangar.there(shipped + ".bak") && s.session.file() == copy && s.hangar.there(copy));
    CHECK(s.linkOfLivery("Air One") == copy && s.settings.used["a.acf"] == copy && s.session.linkSteps() == 0);
    CHECK(s.session.change("remove 0").error.empty() && !s.hangar.there(copy + ".bak") && s.session.takeBack().error.empty());      // new itself: nothing to keep
    CHECK(s.session.takeBack().error.empty() && s.hangar.get(copy) == checklist("Shipped") && s.session.file() == copy);
}

void makingNewOnes() {
    Sim s;
    s.hangar.put(kFolder + "clist.txt", "sw_checklist:A:A\nsw_item:Battery|ON:(c/d:1)\nsw_item:Fuel|ON:(a/b:1)||(c/d:2)\n");
    s.begin();
    CHECK(s.session.create(readOrder("checkdeck copy", "")).error == "There is no checklist to copy.");
    CHECK(s.session.create(readOrder("checkdeck Aircraft/F/a.acf", "x")).error == "That Xchecklist file is not there any more." && !s.hangar.there(kOwn + "a.txt"));
    Answer a = s.session.create(readOrder("checkdeck Aircraft/F/clist.txt", ""));
    CHECK(a.error.empty() && a.section == 0 && s.session.file() == kOwn + "a.txt" && s.list.profile().name == "The Aircraft");
    CHECK(s.session.made().items == 2 && s.session.made().linked == 1 && s.session.made().left == 1);
    CHECK(s.session.create(readOrder("aircraft", "Beside")).error.empty() && s.session.file() == kFolder + "checkdeck.txt" && s.list.profile().name == "Beside");
    s.hangar.put(kFolder + "checkdeck.txt", checklist("Beside") + "# kept\nFour | ON\nFive | ON\n");
    s.session.readAgain();
    CHECK(s.session.create(readOrder("aircraft copy", "Once\tmore")).error.empty() && s.session.file() == kFolder + "a_checkdeck.txt" && s.list.profile().name == "Once more");
    CHECK(s.hangar.get(kFolder + "a_checkdeck.txt").find("# kept") != std::string::npos && s.list.profile().items.size() == 5);
    CHECK(s.settings.used["a.acf"] == kFolder + "a_checkdeck.txt" && s.settings.links.empty());
    s.paint("Blue");
    CHECK(s.session.create(readOrder("checkdeck copy", "For Blue\nlivery")).error.empty() && s.session.file() == kOwn + "a_2.txt");
    CHECK(s.linkOfLivery("Blue") == kOwn + "a_2.txt" && s.settings.used["a.acf"] == kFolder + "a_checkdeck.txt" && s.paint("") == kFolder + "a_checkdeck.txt");
    s.hangar.acf.clear();
    CHECK(s.session.create(readOrder("checkdeck", "x")).error == "Load an aircraft first.");
}

void turnedOffAndOn() {
    Sim s;
    s.hangar.put(kFolder + "checkdeck.txt", checklist("Mine"));
    s.hangar.put(kShipped + "one.txt", checklist("Air One"));
    s.begin();
    s.session.link(kShipped + "one.txt", "=Air One", true);
    s.session.change("remove 0");
    s.list.toggle(0);
    s.paint("Air One");
    s.session.newLivery();
    CHECK(s.session.steps() == 1 && s.session.linkSteps() == 1 && s.session.liveryWaits() && s.session.offer() == "Air One");
    const int gone = s.hangar.gone;
    s.session.turnedOn();
    CHECK(s.session.steps() == 0 && s.session.linkSteps() == 0 && !s.session.liveryWaits() && s.session.offer().empty());
    CHECK(s.session.file() == kShipped + "one.txt" && s.hangar.gone == gone + 1);
}

// An eye that is on goes home when its checklist goes or is edited. One that is on its way gets there.
void theViewAndTheChecklist() {
    Sim s;
    s.hangar.put(kFolder + "checkdeck.txt", checklist("Mine"));
    s.begin();
    s.look.lookAt(0);
    CHECK(s.look.on());
    s.session.change("remove 2");
    CHECK(s.look.returning());
    s.begin();
    CHECK(s.look.returning());
    s.look.endNow();
    s.look.lookAt(0);
    s.begin();
    CHECK(s.look.idle());                                                // the seat of another aircraft is no place to go home to
    s.look.lookAt(0);
    s.session.newFlight();
    CHECK(s.look.on());                                                  // the flight of that new aircraft: whoever pressed it still wants to look
    s.session.newFlight();
    CHECK(s.look.idle());
}

} // namespace

void testSession() {
    whichFileCounts();
    mistakesInFiles();
    changingAndTakingBack();
    notWritable();
    changingTheShippedOne();
    makingNewOnes();
    turnedOffAndOn();
    theViewAndTheChecklist();
}
