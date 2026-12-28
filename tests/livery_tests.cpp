// Which livery gets which checklist, and that no tick is lost to that.
#include "MadeUpHangar.h"
#include "check.h"

namespace {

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
    s.session.takeOffer();
    CHECK(s.session.file() == mine && s.list.ticks()[0] == 0);
    s.list.toggle(0);
    s.session.takeOffer();                                               // nothing is offered
    CHECK(s.list.ticks()[0] == Checklist::ByHand);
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
    s.session.takeOffer();
    CHECK(s.paint("") == kFolder + "checkdeck.txt");

    // X-Plane may take its time to tell the livery, but not for ever.
    for (const double late : {179, 180}) {
        s.session.newFlight();
        s.session.checkLivery();
        tickItself();
        s.hangar.time += late;
        s.hangar.painted = "Air One";
        s.session.newLivery();
        s.session.checkLivery();
        CHECK(s.session.offer() == (late < 180 ? "" : "Air One"));
        s.session.takeOffer();
        s.paint("");
    }
    // A new link looks for the livery's checklist by itself: what waited for that is done.
    s.session.newFlight();
    s.session.link(kShipped + "one.txt", "=Blue", true);
    tickItself();
    CHECK(!s.session.liveryWaits() && s.paint("Blue") == kFolder + "checkdeck.txt" && s.session.offer() == "Air One");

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
    CHECK(s.settings.links.size() == 1 && s.settings.used["a.acf"] == mine && s.session.file() == mine && s.session.linkSteps() == 2);
    s.session.takeBackLinks();
    CHECK(s.settings.links.size() == 3 && s.session.linkSteps() == 1);
    s.session.takeBackLinks();
    s.session.takeBackLinks();
    CHECK(s.settings.links.empty() && s.settings.used.empty() && s.session.file() == mine && s.session.linkSteps() == 0);

    CHECK(s.session.use(airline).error.empty() && s.settings.used["a.acf"] == airline && s.settings.links.empty());      // the aircraft's
    CHECK(s.session.use(mine, true).error.empty() && s.linkOfLivery("") == mine && s.settings.used["a.acf"] == airline);     // this livery's own
    CHECK(s.session.use(airline).error.empty() && s.linkOfLivery("") == airline);        // it has its own now, so that one changes
    CHECK(s.hangar.saves == 9);                                         // each of these is in the settings file
    s.session.use(s.settings.links.at({"a.acf", ""}), true);             // a name out of the links themselves
    CHECK(s.linkOfLivery("") == airline && s.session.file() == airline);
    s.session.link(airline, "=Air One\n=Blue", true);
    s.session.link(s.settings.links.at({"a.acf", ""}), "=\n=Air One\n=Blue", false);      // and it goes with the first of them
    CHECK(s.settings.links.empty());
}

void whatThePageLists() {
    Sim s;
    s.hangar.put(kFolder + "checkdeck.txt", checklist("Mine"));
    s.hangar.put(kFolder + "clist.txt", "sw_checklist:A:A\nsw_item:Battery|ON:(c/d:1)\n");
    s.hangar.put(kFolder + "liveries/Blue/a_icon11_thumb.png", "");
    s.hangar.put(kFolder + "liveries/Bluebird old/readme.txt", "");
    s.hangar.put(kShipped + "one.txt", checklist("Bluebird Two"));
    s.hangar.painted = "Blue";
    s.begin();
    s.session.link(kShipped + "one.txt", "=Air One", true);
    s.session.askLiveries(kShipped + "one.txt");
    const Overview &o = s.session.overview();
    CHECK(o.others() == "[\"Aircraft/F/clist.txt\"]");
    CHECK(o.files() == "[{\"name\":\"Mine\",\"file\":\"Aircraft/F/checkdeck.txt\",\"items\":3,\"error\":\"\",\"used\":true,\"liveries\":0,\"aircrafts\":true},"
        "{\"name\":\"Bluebird Two\",\"file\":\"" + kShipped + "one.txt\",\"items\":3,\"error\":\"\",\"used\":false,\"liveries\":1,\"aircrafts\":false}]");
    // Alike is what sounds like a livery that has the checklist, or like the checklist's name.
    CHECK(o.liveries().find("{\"name\":\"Bluebird old\",\"picture\":\"\",\"file\":\"\",\"near\":true}") != std::string::npos);
    CHECK(o.liveries().find("{\"name\":\"Air One EI-KDG\",\"picture\":\"\",\"file\":\"\",\"near\":true}") != std::string::npos);
    CHECK(o.liveries().find("{\"name\":\"Blue\",\"picture\":\"Aircraft/F/liveries/Blue/a_icon11_thumb.png\",\"file\":\"\",\"near\":false}") != std::string::npos);
    CHECK(s.session.liveryInfo() == "{\"name\":\"Blue\",\"picture\":\"Aircraft/F/liveries/Blue/a_icon11_thumb.png\",\"liveries\":4}");
    const Shelf shelf(s.hangar, s.settings);
    Overview two(s.hangar, shelf, s.settings);
    const std::string blue = two.livery("Blue");
    CHECK(blue != two.livery("Air One") && two.livery("").find("{\"name\":\"\"") == 0);
    s.paint("");
    CHECK(s.session.liveryInfo() == "{\"name\":\"\",\"picture\":\"\",\"liveries\":4}");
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
    CHECK(s.session.file() == kFolder + "b_checkdeck.txt");
    s.hangar.drop(kFolder + "b_checkdeck.txt");
    s.hangar.drop(kFolder + "checkdeck.txt");
    s.session.create(readOrder("aircraft", "b's own"));
    CHECK(s.session.file() == kFolder + "b_checkdeck.txt");              // checkdeck.txt would be for both, also when there is none
}

// An empty name is the aircraft's own paint.
void linksOfAFolder() {
    Settings mine, again;
    mine.used["my jet.acf"] = "Aircraft/My Jet/my jet_checkdeck_2.txt";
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
}

// Whoever painted them
void namesThatBelongTogether() {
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
}

void wordsInTheNamesOfLiveries() {
    using Some = std::set<std::string>;
    CHECK(alike({"ABC12D"}, {"ABC12D", "ABC"}).empty() && alike({"Jet2"}, {"Jet2", "Jet2 old"}) == (Some{"Jet2", "Jet2 old"}));
    CHECK(alike({"Red_EI-DCL"}, {"Red_EI-DCL", "Pan_EI-DCL"}) == Some{"Red_EI-DCL"});
    CHECK(alike({"Red By Somebody"}, {"Red By Somebody", "Pan By Somebody"}) == Some{"Red By Somebody"});
}

} // namespace

void testLiveries() {
    linksOfAFolder();
    namesThatBelongTogether();
    wordsInTheNamesOfLiveries();
    changingTheShippedOneOfALivery();
    ticksStayWithAnotherLivery();
    anAirlinesIsNotForTheOthers();
    whatStaysGetsACopy();
    theLiveryOfANewFlight();
    linksTakenBack();
    whatThePageLists();
    twoAircraftInOneFolder();
}
