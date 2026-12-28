// What the page's editor asks for, the key it needs, finding a dataref, and items that check
// themselves.
#include "Link.h"
#include "MadeUpDesk.h"
#include "check.h"

#include <cmath>

namespace {

bool has(const std::string &text, const std::string &part) { return text.find(part) != std::string::npos; }

void theKey() {
    Keys k(saveKeys);
    canSave = true;
    keyFile.clear();
    CHECK(!k.opens(""));                                          // nothing opens before it is read
    k.read(kKeyFile);
    CHECK(k.key() == kKey && k.code() == "K7PM-3XWD" && keyFile.empty() && k.opens(kKey) && !k.opens("") && !k.opens(kKey + "0"));
    k.read("");
    CHECK(k.key().size() == 32 && k.key() != kKey && k.code().size() == 9 && keyFile == k.key() + "\n" + k.code() + "\n");
    const std::string first = k.key();
    k.read("");
    CHECK(k.key() != first);
    for (const char *wrong : {"AAAAAAAAAAAAAAAAaaaaaaaaaaaaaaaa\nK7PM-3XWD", "0123\nK7PM-3XWD"}) { k.read(wrong); CHECK(k.key().size() == 32 && !has(wrong, k.key()) && k.code() == "K7PM-3XWD"); }
    for (const char *wrong : {"K7PM3XWDA", "K7PM-3XW", "K7PM-3X\"D", ""}) { k.read(kKey + "\n" + wrong); CHECK(k.key() == kKey && k.code().size() == 9 && k.code() != wrong); }
    const std::string code = k.code();
    CHECK(k.newCode() && k.code() != code && k.codeCounts() && has(keyFile, k.code()));
    canSave = false;
    CHECK(!k.newCode() && !k.codeCounts());
    k.read(keyFile);
    CHECK(!k.codeCounts());                                       // the file still has the old one: off and on again does not make it good
    canSave = true;
    CHECK(k.newCode() && k.codeCounts());
}

void inPieces() {
    Desk d;
    const auto send = [&](const std::string &s, int at) { return d.editor.piece(s.data(), at, int(s.size())); };
    CHECK(send("1 2 k\nfiles\n.\n", 0) == "1 2 k\nfiles");
    CHECK(!send("1 2 k\nfi", 0) && send("les\n.\nrest", 8) == "1 2 k\nfiles");
    CHECK(!send("1 2 k\nfi", 0) && !send("les\n.\n", 9) && !send("les\n.\n", 8));       // one too far: all over
    CHECK(!send("abc", 0) && !send("abc", -1) && !send("\n.\n", 3) && !d.editor.piece(nullptr, 0, 5) && !d.editor.piece("x", 0, 0) && !d.editor.piece("x", 0, -1));
    CHECK(!send("first", 0) && send("second\n.\n", 0) == "second");
    std::string much(65536 - 3, 'x');
    CHECK(send(much + "\n.\n", 0) == much && !send(much + "x\n.\n", 0));
    CHECK(!send(much, 0) && send("\n.\n", int(much.size())) == much);
    CHECK(!send(much, 0) && !send("x\n.\n", int(much.size())) && !send("\n.\n", int(much.size())));
}

void whoMayAsk() {
    Desk d;
    const std::string before = d.text("edit_state"), file = d.hangar.get(kFolder + "checkdeck.txt");
    for (const std::string &key : {std::string("0123"), std::string(), std::string(31, 'a') + "b"}) {
        CHECK(d.ask("remove 0", 0, key) == before && d.hangar.get(kFolder + "checkdeck.txt") == file);
        d.ask("phone 2", 0, key);
    }
    CHECK(did.empty() && has(d.hangar.said, "without the right key"));
    CHECK(has(d.ask("remove 0", 1), "changed in the meantime") && has(d.ask("undo", 1), "changed in the meantime") && d.hangar.get(kFolder + "checkdeck.txt") == file);
    const std::string done = d.ask("remove 0");
    CHECK(has(done, "\"id\":7,") && has(done, "\"error\":\"\"") && has(done, "\"undo\":1") && has(done, "\"revision\":" + std::to_string(d.session.revision())) && d.list.profile().items.size() == 5);
    CHECK(has(d.ask("undo"), "\"undo\":0") && d.hangar.get(kFolder + "checkdeck.txt") == file);
    CHECK(has(d.ask("item 1\nNew two | OFF\nring: 0.02"), "\"item\":1") && d.list.profile().items[1].text == "New two" && has(d.hangar.get(kFolder + "checkdeck.txt"), "ring: 0.02"));
    d.ask(std::string("heading 1\nAbove\n") + '\0');                 // X-Plane's web server puts a 0 behind it
    CHECK(d.list.profile().items[1].heading == "Above");
    CHECK(has(d.ask(std::string("undo") + '\0'), "\"error\":\"\"") && d.list.profile().items[1].heading.empty());
}

void whatItAsks() {
    Desk d;
    for (const char *on : {"phone 1", "phone 2", "phone 0", "phone 7", "phone"}) d.ask(on);
    CHECK(did == "phone 1phone 2phone 0phone 0phone 0");
    did.clear();
    d.ask("phone_code");
    d.ask("pick_click 0.25 0.75");
    d.ask("pick_click rubbish");
    d.ask("pick_end");
    CHECK(did.rfind("codeclick 25 75click ", 0) == 0 && has(did, "end"));
    CHECK(has(d.ask("pick One two"), "\"step\":\"first\"") && d.pick.name() == "One two");
    d.pick.end(true);
    d.cockpit.in = false;
    CHECK(has(d.ask("pick One"), "Go to the 3D cockpit first.") && !d.pick.on());
    d.cockpit.inVr = true;
    CHECK(has(d.ask("pick One"), "Take the headset off") && !d.pick.on());
    d.hangar.put(kOwn + "a.txt", checklist("Own"));
    CHECK(has(d.ask("files", 1), "\"Own\""));                       // these need no revision
    CHECK(has(d.ask("use " + kOwn + "a.txt", 1), "\"error\":\"\"") && d.text("name") == "Own");
    CHECK(has(d.ask("link " + kOwn + "a.txt\n=Blue"), "\"undo_links\":1") && d.linkOfLivery("Blue") == kOwn + "a.txt");
    d.ask("unlink " + kOwn + "a.txt\n=Blue");
    CHECK(d.linkOfLivery("Blue").empty());
    d.ask("undo_links");
    CHECK(d.linkOfLivery("Blue") == kOwn + "a.txt");
    d.ask("link " + kOwn + "a.txt\n=Air One");
    CHECK(!has(d.text("edit_state"), "\"near\":true") && has(d.ask("liveries " + kOwn + "a.txt"), "\"near\":true"));       // Air One EI-KDG
    CHECK(d.settings.used["a.acf"] == kOwn + "a.txt");
    const size_t links = d.session.linkSteps();
    CHECK(has(d.ask("others " + kFolder + "checkdeck.txt"), "\"undo_links\":" + std::to_string(links + 1)));       // unlike "use", it can be taken back
    CHECK(d.settings.used["a.acf"] != kOwn + "a.txt" && d.text("name") == "Desk");
    CHECK(has(d.ask("create checkdeck copy\nMine"), "\"error\":\"\"") && d.text("name") == "Mine");
}

void theAnswerIsNew() {
    Desk d;
    const std::string *first = &d.editor.state();
    const std::string was = *first;
    CHECK(has(was, "\"pick\":{\"step\":\"\"},\"watch\":{\"step\":\"\",\"again\":false}"));
    d.pick.start("One");
    CHECK(d.editor.state() == was);                                   // read with every frame: made only when somebody says so
    d.editor.touch();
    CHECK(has(d.editor.state(), "\"pick\":{\"step\":\"first\""));
    CHECK(has(d.ask("remove 0"), "\"undo\":1"));
    d.press("checklist/reload");                                       // new in the session, and nobody told the editor
    CHECK(has(d.editor.state(), "\"undo\":0"));
    d.hangar.put(kOwn + "a.txt", checklist("Own"));
    const int revision = d.session.revision();
    d.session.link(kOwn + "a.txt", "=Blue", true);                     // the same checklist as before
    CHECK(d.session.revision() == revision && has(d.editor.state(), "\"undo_links\":1"));
}

// Three looks each time, a moment apart.
void looks(Desk &d) { for (int i = 0; i < 12; ++i) { d.cockpit.time += 0.2; if (d.finder.everyFrame()) d.editor.touch(); } }

void findingASwitch() {
    Desk d;
    auto &n = d.numbers.now;
    n = {0, 0, 5, 1, 0};                                                // 0: the switch, 1: a lamp that follows it, 2: a clock, 3: nothing to do with it, 4: moved with it once
    d.ask("watch_set");
    CHECK(d.finder.state() == Finder::State::Off);
    CHECK(has(d.ask("watch Battery ON"), "\"step\":\"quiet\"") && d.numbers.lists == 1);
    d.ask("watch_set");
    CHECK(d.finder.state() == Finder::State::Quiet);                   // not before it has seen everything at rest
    for (int i = 0; i < 12; ++i) { n[2] += 1; d.cockpit.time += 0.2; d.finder.everyFrame(); }
    CHECK(d.finder.state() == Finder::State::Ready);
    n[0] = 1; n[1] = 0.8; n[4] = 1; n[2] += 1;
    CHECK(has(d.ask("watch_set"), "\"step\":\"reading\""));
    looks(d);
    std::string s = d.text("edit_state");
    CHECK(has(s, "\"step\":\"found\",\"again\":true,\"count\":3") && has(s, "{\"name\":\"x/0\",\"was\":0,\"now\":1,\"when\":\"x/0 = 1\"}") && has(s, "\"when\":\"x/1 > 0.4\"") && !has(s, "x/2") && !has(s, "x/3"));
    n[0] = 0; n[1] = 0;                                                 // 4 stays: that was something else
    d.ask("watch_back");
    looks(d);
    CHECK(d.finder.state() == Finder::State::Ready);
    n[0] = 1; n[1] = 0.6; n[4] = 1;                                     // and the lamp is not the same twice
    d.ask("watch_set");
    looks(d);
    s = d.text("edit_state");
    CHECK(has(s, "\"count\":1,") && has(s, "x/0") && !has(s, "x/1") && !has(s, "x/4"));
    CHECK(has(d.ask("watch_end"), "\"watch\":{\"step\":\"\",\"again\":false}") && d.finder.found().empty());
}

void itsName() {
    CHECK(conditionFor("a/b[0]", 0, 1) == "a/b[0] = 1" && conditionFor("a/b", 1, 0) == "a/b = 0" && conditionFor("a/b", 0, 0.8) == "a/b > 0.4" && conditionFor("a/b", 0.8, 0.2) == "a/b < 0.5");
    CHECK(same(1, 1.004) && !same(0, 0.01));
    CHECK(likely("air/electrical/sw_batt1", "Batteries OFF", 1, 0) > likely("air/anim/light_x", "Batteries OFF", 1, 0));
    CHECK(likely("sim/cockpit2/switches/beacon_on", "Beacon ON", 0, 1) > likely("sim/cockpit2/electrical/bus_volts[0]", "Beacon ON", 27.9, 27.6));
    CHECK(worthWatching("a/b") && worthWatching("sim/cockpit2/x") && !worthWatching("sim/time/x") && !worthWatching("checkdeck/current"));
}

// It looks three times, 0.4 s apart, and only 0.3 s after the switch was moved.
void takingItsTime() {
    MadeUpNumbers numbers;
    MadeUpCockpit cockpit;
    Finder f(numbers, cockpit);
    const auto at = [&](double time) { cockpit.time = time; return f.everyFrame(); };
    numbers.now = {0, 0};
    cockpit.time = 10;
    f.start("");
    CHECK(!at(9.9) && !numbers.looked && !at(10) && numbers.looked == 1 && !at(10.3) && numbers.looked == 1);
    CHECK(!at(10.41) && numbers.looked == 2 && at(10.82) && numbers.looked == 3 && f.state() == Finder::State::Ready);
    CHECK(!at(12) && numbers.looked == 3);
    cockpit.time = 20;
    f.read(true);
    CHECK(!at(20.29) && numbers.looked == 3);
    numbers.now = {1, 1};
    CHECK(!at(20.31) && !at(20.72));
    numbers.now = {1, 2};                                               // goes on by itself: only the third look shows it
    CHECK(at(21.13) && numbers.looked == 6 && has(f.found(), "\"count\":1,") && has(f.found(), "x/0"));
    cockpit.time = 30;
    f.start("");
    numbers.clock = &cockpit.time;
    numbers.slow = 0.35;                                                // the pause comes after the look
    CHECK(!at(30) && !at(30.7) && numbers.looked == 7 && !at(30.76) && numbers.looked == 8);
}

void notANumber() {
    MadeUpNumbers numbers;
    MadeUpCockpit cockpit;
    Finder f(numbers, cockpit);
    const auto wait = [&] { for (int i = 0; i < 9; ++i) { cockpit.time += 1; f.everyFrame(); } };
    numbers.now.assign(20, 0);
    f.start("");
    wait();
    numbers.now.assign(20, 1);
    numbers.now[3] = NAN;
    f.read(true);
    wait();
    size_t rows = 0;
    for (size_t at = 0; (at = f.found().find("\"name\"", at)) != std::string::npos; ++at) ++rows;
    CHECK(has(f.found(), "\"count\":19,") && rows == 12 && !has(f.found(), "x/3\""));       // the page shows the first dozen
}

void itemsCheckThemselves() {
    Desk d;
    d.settings.selfTick = 1;
    for (int i = 0; i < 40; ++i) d.second();
    CHECK(d.get("current") == 0 && d.get("current_met") == 0);
    CHECK(has(d.hangar.said, "1 items cannot check themselves. This aircraft does not have: x/gone") && d.list.met()[4] == -2);
    const auto said = d.hangar.said.size();
    for (int i = 0; i < 5; ++i) d.second();
    CHECK(d.hangar.said.size() == said);                               // once is enough
    d.checker.newChecklist();
    d.second();
    CHECK(d.hangar.said.size() > said);
    d.set("look_at", 0);
    d.aircraft["x/one"] = 1;
    for (int i = 0; i < 10; ++i) d.second();
    CHECK(d.list.ticks()[0] == Checklist::ByItself && d.get("current") == 1 && d.get("look_at") == -1);       // the next one has nothing to look at
    d.aircraft["x/one"] = 0;
    const int met = d.list.met()[0];
    d.checker.everyFrame(d.hangar.time + 0.1);
    CHECK(d.list.met()[0] == met);                                     // five times a second is enough
}

void lastOfASection() {
    Desk d;
    d.hangar.put(kFolder + "checkdeck.txt", "checkdeck 1\nname: One\naircraft: a.acf\n[A]\nOne | ON\n  at: -0.5 0.7 -1.6\n  when: x/one = 1\n[B]\nTwo | ON\n");
    d.begin();
    d.settings.selfTick = 1;
    d.second();
    d.set("look_at", 0);
    for (int i = 0; i < 5; ++i) d.second();
    CHECK(d.get("look_at") == 0);
    d.aircraft["x/one"] = 1;
    for (int i = 0; i < 10; ++i) d.second();
    CHECK(d.get("current") == 0 && d.get("look_at") == -1);          // done: nothing more to see there
    d.set("look_at", 0);
    for (int i = 0; i < 5; ++i) d.second();
    CHECK(d.get("look_at") == 0);                                      // looked at again on purpose
}

void whatTheAircraftSays() {
    Desk d;
    CHECK(d.text("links") == "[{\"item\":0,\"when\":[{\"text\":\"x/one = 1\",\"now\":0}]},{\"item\":4,\"when\":[{\"text\":\"x/gone = 1\",\"now\":null}]}]");
    d.aircraft["x/one"] = 0.123456789;
    CHECK(has(d.text("links"), "\"now\":0}"));                         // not with every frame
    d.hangar.time += 0.5;
    CHECK(has(d.text("links"), "\"now\":0.123457}"));
    d.aircraft["x/one"] = NAN;
    d.hangar.time += 0.5;
    CHECK(has(d.text("links"), "\"x/one = 1\",\"now\":null}"));
    d.ask("remove 0");
    CHECK(d.text("links") == "[{\"item\":3,\"when\":[{\"text\":\"x/gone = 1\",\"now\":null}]}]");      // another revision: at once
}

} // namespace

void testEditor() {
    theKey();
    inPieces();
    whoMayAsk();
    whatItAsks();
    theAnswerIsNew();
    findingASwitch();
    itsName();
    takingItsTime();
    notANumber();
    itemsCheckThemselves();
    lastOfASection();
    whatTheAircraftSays();
}
