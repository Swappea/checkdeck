// Which checklist is open, changing it, and which livery gets which one: with real files, in a
// folder made for it that has the shape of X-Plane's.
#include "Files.h"
#include "MadeUpCockpit.h"
#include "Session.h"
#include "check.h"

#include <chrono>
#include <fstream>
#include <map>

namespace fs = std::filesystem;

namespace {

const std::string kShipped = "Resources/plugins/CheckDeck/checklists/", kOwn = "Output/CheckDeck/", kFolder = "Aircraft/F/";

class MadeUpHangar final : public Hangar {
public:
    MadeUpHangar() {
        const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
        root_ = fs::temp_directory_path() / ("checkdeck tests " + std::to_string(now)) / "";
        for (const auto &f : {kShipped, kFolder + "liveries/Air One", kFolder + "liveries/Air One EI-KDG", kFolder + "liveries/Blue"}) fs::create_directories(root_ / fs::u8path(f));
        put(kFolder + "a.acf", "");
    }
    ~MadeUpHangar() override {
        std::error_code ec;
        fs::remove_all(root_, ec);
    }
    Aircraft aircraft() const override { return {acf, root_ / fs::u8path(kFolder)}; }
    std::string title() const override { return "The Aircraft"; }
    std::string livery() const override { return painted; }
    fs::path root() const override { return root_; }
    fs::path shipped() const override { return root_ / fs::u8path(kShipped); }
    double now() const override { return time; }
    void log(const std::string &line) const override { said += line + "\n"; }
    void saveSettings() override { ++saves; }
    void checklistGoes() override { ++gone; }
    void checklistEdited() override { ++edited; }

    void put(const std::string &file, const std::string &text) const {
        const fs::path p = root_ / fs::u8path(file);
        fs::create_directories(p.parent_path());
        std::ofstream(p, std::ios::binary) << text;
    }
    std::string get(const std::string &file) const { return slurp(root_ / fs::u8path(file)); }
    bool there(const std::string &file) const { return fs::exists(root_ / fs::u8path(file)); }
    void drop(const std::string &file) const { fs::remove(root_ / fs::u8path(file)); }

    std::string acf = "a.acf", painted;
    double time = 1000;
    int saves = 0, gone = 0, edited = 0;
    mutable std::string said;

private:
    fs::path root_;
};

std::string checklist(const std::string &name, const std::string &acfs = "a.acf") {
    return "checkdeck 1\n# mine\nname: " + name + "\n" + (acfs.empty() ? "" : "aircraft: " + acfs + "\n") + "\n[A]\nOne | ON\n  at: -0.5 0.7 -1.6\nTwo | ON\nThree | ON\n";
}

struct Sim {
    MadeUpHangar hangar;
    MadeUpCockpit cockpit;
    Checklist list;
    Head head{cockpit};
    Look look{cockpit, head, list};
    Settings settings;
    Session session{hangar, list, look, settings};

    const std::string &begin() { session.newAircraft(); return session.file(); }
    const std::string &paint(const std::string &livery) {      // some time later
        hangar.time += 1000;
        hangar.painted = livery;
        session.newLivery();
        session.checkLivery();
        return session.file();
    }
    std::string linkOfLivery(const std::string &livery) const {
        const auto l = settings.links.find({"a.acf", livery});
        return l == settings.links.end() ? "" : l->second;
    }
};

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

// Only this livery had it: the aircraft's own stays what it was.
void changingTheShippedOneOfALivery() {
    Sim s;
    const std::string shipped = kShipped + "a.txt", mine = kFolder + "checkdeck.txt";
    s.hangar.put(shipped, checklist("Shipped"));
    s.hangar.put(mine, checklist("Mine"));
    s.begin();
    s.session.link(shipped, "=Blue", true);
    CHECK(s.paint("Blue") == shipped);
    s.session.change("remove 0");
    CHECK(s.linkOfLivery("Blue") == kOwn + "a.txt" && s.settings.used["a.acf"] == mine && s.paint("") == mine);
}

void ticksStayWithAnotherLivery() {
    Sim s;
    const std::string mine = kFolder + "checkdeck.txt", airline = kShipped + "one.txt";
    s.hangar.put(mine, checklist("Mine"));
    s.hangar.put(airline, checklist("Air One"));
    s.begin();
    s.session.link(airline, "=Air One", true);
    CHECK(s.paint("Air One") == airline && s.session.offer().empty() && s.paint("") == mine);       // no ticks, no question
    s.list.toggle(0);
    CHECK(s.paint("Air One") == mine && s.session.offer() == "Air One" && s.list.ticks()[0] == Checklist::ByHand);
    s.session.stay();
    CHECK(s.session.offer().empty() && s.session.file() == mine);
    s.session.readAgain();
    CHECK(s.session.file() == mine);                                     // whoever said to stay, stays
    s.list.toggle(0);
    CHECK(s.paint("Blue") == mine && s.session.offer().empty() && s.paint("Air One") == mine && s.session.offer() == "Air One");
    s.session.restart();                                                 // nothing left to lose
    CHECK(s.session.file() == airline && s.session.offer().empty());
    s.list.toggle(0);
    CHECK(s.paint("") == airline && s.session.offer() == "Mine");
    s.session.changeChecklist();
    CHECK(s.session.file() == mine && s.list.ticks()[0] == 0);
}

// Made for an airline: the others only get it when there is nothing else, wherever it lies.
void anAirlinesIsNotForTheOthers() {
    Sim s;
    s.hangar.put(kFolder + "checkdeck.txt", checklist("Air One"));
    s.settings.links[{"a.acf", "Air One"}] = kFolder + "checkdeck.txt";
    CHECK(s.begin() == kFolder + "checkdeck.txt");
    s.hangar.put(kShipped + "a.txt", checklist("Shipped"));
    CHECK(s.begin() == kShipped + "a.txt" && s.paint("Air One") == kFolder + "checkdeck.txt");
}

// The checklist that stayed because of its ticks came with CheckDeck, and is changed: its copy stays as well.
void whatStaysGetsACopy() {
    Sim s;
    s.hangar.put(kFolder + "checkdeck.txt", checklist("Mine"));
    s.hangar.put(kShipped + "one.txt", checklist("Air One"));
    s.begin();
    s.session.link(kShipped + "one.txt", "=Air One", true);
    s.paint("Air One");
    s.list.toggle(0);
    CHECK(s.paint("") == kShipped + "one.txt" && s.session.offer() == "Mine");
    s.session.stay();
    CHECK(s.session.change("remove 2").error.empty() && s.session.file() == kOwn + "one.txt");
    s.session.readAgain();
    CHECK(s.session.file() == kOwn + "one.txt");
}

void theLiveryOfANewFlight() {
    Sim s;
    s.hangar.put(kFolder + "checkdeck.txt", checklist("Mine") + "  when: a/b = 1\n");
    s.hangar.put(kShipped + "one.txt", checklist("Air One"));
    s.settings.links[{"a.acf", "Air One"}] = kShipped + "one.txt";
    s.begin();
    const Reader yes = [](const Side &, double &v) { v = 1; return true; };
    const auto tickItself = [&] { for (int i = 0; i < 10; ++i) s.list.update(yes, 0.5, true); };
    s.session.newFlight();
    CHECK(s.session.liveryWaits());
    tickItself();
    CHECK(s.list.ticks()[2] == Checklist::ByItself);
    s.hangar.painted = "Air One";
    s.hangar.time += 5;
    s.session.newLivery();
    s.session.checkLivery();                                             // what ticked itself in these seconds is no reason to ask
    CHECK(!s.session.liveryWaits() && s.session.file() == kShipped + "one.txt" && s.session.offer().empty());
    CHECK(s.paint("") == kFolder + "checkdeck.txt");
    tickItself();
    CHECK(s.paint("Air One") == kFolder + "checkdeck.txt" && s.session.offer() == "Air One");       // in the middle of a flight it is

    const int revision = s.session.revision();
    s.session.newFlight();
    CHECK(s.session.revision() == revision + 1 && s.session.offer().empty() && s.list.ticks()[2] == 0);
}

void linksTakenBack() {
    Sim s;
    const std::string mine = kFolder + "checkdeck.txt", airline = kShipped + "one.txt";
    s.hangar.put(mine, checklist("Mine"));
    s.hangar.put(airline, checklist("Air One"));
    s.begin();
    CHECK(s.session.link("Aircraft/F/a.acf", "=Blue", true).error == "That checklist is not there any more." && s.settings.links.empty());
    s.session.link(airline, "=Air One\n=Blue\n=", true);
    CHECK(s.settings.links.size() == 3 && s.session.file() == airline && s.session.linkSteps() == 1);
    s.session.link(airline, "=Blue\n=", false);
    CHECK(s.settings.links.size() == 1 && s.session.file() == mine && s.session.linkSteps() == 2);
    s.session.useForOthers(airline);
    CHECK(s.settings.used["a.acf"] == airline && s.session.file() == airline);
    s.session.takeBackLinks();
    s.session.takeBackLinks();
    CHECK(s.settings.links.size() == 3 && s.session.linkSteps() == 1);
    s.session.takeBackLinks();
    s.session.takeBackLinks();
    CHECK(s.settings.links.empty() && s.settings.used.empty() && s.session.file() == mine && s.session.linkSteps() == 0);

    CHECK(s.session.use(airline).error.empty() && s.settings.used["a.acf"] == airline && s.settings.links.empty());      // the aircraft's
    CHECK(s.session.use(mine, true).error.empty() && s.linkOfLivery("") == mine && s.settings.used["a.acf"] == airline);     // this livery's own
    CHECK(s.session.use(airline).error.empty() && s.linkOfLivery("") == airline);        // it has its own now, so that one changes
}

void whatThePageLists() {
    Sim s;
    s.hangar.put(kFolder + "checkdeck.txt", checklist("Mine"));
    s.hangar.put(kFolder + "clist.txt", "sw_checklist:A:A\nsw_item:Battery|ON:(c/d:1)\n");
    s.hangar.put(kFolder + "liveries/Blue/a_icon11_thumb.png", "");
    s.hangar.put(kShipped + "one.txt", checklist("Air One"));
    s.hangar.painted = "Blue";
    s.begin();
    s.session.link(kShipped + "one.txt", "=Air One", true);
    s.session.askLiveries(kShipped + "one.txt");
    const Overview &o = s.session.overview();
    CHECK(o.others() == "[\"Aircraft/F/clist.txt\"]");
    CHECK(o.files() == "[{\"name\":\"Mine\",\"file\":\"Aircraft/F/checkdeck.txt\",\"items\":3,\"error\":\"\",\"used\":true,\"liveries\":0,\"aircrafts\":true},"
        "{\"name\":\"Air One\",\"file\":\"" + kShipped + "one.txt\",\"items\":3,\"error\":\"\",\"used\":false,\"liveries\":1,\"aircrafts\":false}]");
    CHECK(o.liveries().find("{\"name\":\"Air One EI-KDG\",\"picture\":\"\",\"file\":\"\",\"near\":true}") != std::string::npos);
    CHECK(o.liveries().find("{\"name\":\"Blue\",\"picture\":\"Aircraft/F/liveries/Blue/a_icon11_thumb.png\",\"file\":\"\",\"near\":false}") != std::string::npos);
    CHECK(s.session.liveryInfo() == "{\"name\":\"Blue\",\"picture\":\"Aircraft/F/liveries/Blue/a_icon11_thumb.png\",\"liveries\":3}");
    s.paint("");
    CHECK(s.session.liveryInfo() == "{\"name\":\"\",\"picture\":\"\",\"liveries\":3}");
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
    CHECK(s.session.create(readOrder("aircraft copy", "Once\tmore")).error.empty() && s.session.file() == kFolder + "a_checkdeck.txt" && s.list.profile().name == "Once more");
    CHECK(s.settings.used["a.acf"] == kFolder + "a_checkdeck.txt" && s.settings.links.empty());
    s.paint("Blue");
    CHECK(s.session.create(readOrder("checkdeck copy", "For Blue\nlivery")).error.empty() && s.session.file() == kOwn + "a_2.txt");
    CHECK(s.linkOfLivery("Blue") == kOwn + "a_2.txt" && s.settings.used["a.acf"] == kFolder + "a_checkdeck.txt" && s.paint("") == kFolder + "a_checkdeck.txt");
    s.hangar.acf.clear();
    CHECK(s.session.create(readOrder("checkdeck", "x")).error == "Load an aircraft first.");
}

// An aircraft that shares the folder shares the liveries, and what they use.
void twoAircraftInOneFolder() {
    Sim s;
    s.hangar.put(kFolder + "b.acf", "");
    s.hangar.put(kFolder + "checkdeck.txt", checklist("Both", "a.acf, b.acf"));
    s.hangar.put(kShipped + "one.txt", checklist("Air One", "a.acf, b.acf"));
    s.begin();
    s.session.link(kShipped + "one.txt", "=Air One", true);
    s.hangar.acf = "b.acf";
    s.begin();
    CHECK(s.paint("Air One") == kShipped + "one.txt" && s.paint("") == kFolder + "checkdeck.txt");
    s.session.create(readOrder("aircraft", "b's own"));
    CHECK(s.session.file() == kFolder + "b_checkdeck.txt");              // checkdeck.txt would be for both
}

} // namespace

void testSession() {
    whichFileCounts();
    mistakesInFiles();
    changingAndTakingBack();
    notWritable();
    changingTheShippedOne();
    changingTheShippedOneOfALivery();
    ticksStayWithAnotherLivery();
    anAirlinesIsNotForTheOthers();
    whatStaysGetsACopy();
    theLiveryOfANewFlight();
    linksTakenBack();
    whatThePageLists();
    makingNewOnes();
    twoAircraftInOneFolder();
}
