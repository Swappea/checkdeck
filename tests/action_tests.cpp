// What a key, a Stream Deck or a display can do and see: every command and every dataref.
#include "MadeUpDesk.h"
#include "check.h"

#include <set>

namespace {

bool looksAt(const Desk &d, int item) { return d.get("look_at") == item; }

void theItems() {
    Desk d;
    d.press("next");
    CHECK(d.get("current") == 1 && d.list.ticks()[0] == Checklist::ByHand && looksAt(d, -1));
    d.second();
    CHECK(d.offers.lists.at("checkdeck/ticks")() == std::vector<int>({1, 0, 0, 0, 0, 0}) && d.offers.lists.at("checkdeck/met")() == std::vector<int>({0, -1, -1, -1, -1, -1}));
    d.press("back");
    CHECK(d.get("current") == 0 && d.list.ticks()[0] == Checklist::Open);
    d.press("item/next");
    CHECK(d.get("current") == 1 && d.list.ticks()[0] == Checklist::Open);
    d.press("item/previous");
    CHECK(d.get("current") == 0);
    d.press("item/toggle");
    CHECK(d.list.ticks()[0] == Checklist::ByHand && d.get("current") == 1);
    d.set("toggle", 0);
    CHECK(d.list.ticks()[0] == Checklist::Open && d.get("toggle") == -1);
    d.set("current", 0);
    CHECK(d.get("current") == 0 && d.text("current_text") == "One" && d.text("current_action") == "ON" && d.text("current_panel") == "Left" && d.get("current_has_view") == 1);
    d.set("current", 1);
    CHECK(d.text("current_text") == "Two" && d.text("current_panel").empty() && d.get("current_has_view") == 0 && d.get("current_met") == -1);
}

void looking() {
    Desk d;
    d.press("look");
    CHECK(looksAt(d, 0));
    d.press("look");
    CHECK(looksAt(d, -1));
    d.set("look_at", 0);
    CHECK(looksAt(d, 0));
    d.set("look_at", -1);
    CHECK(looksAt(d, -1));
    d.set("look_at", 0);
    d.press("item/look_back");
    CHECK(looksAt(d, -1));
    for (const char *away : {"next", "item/next", "section/next", "section/reset", "item/toggle"}) {       // whatever goes on takes the eye along, or home
        Desk e;
        e.set("look_at", 0);
        CHECK(looksAt(e, 0));
        e.press(away);
        CHECK(e.get("current") == 0 ? looksAt(e, 0) : looksAt(e, -1));
    }
    d.set("look_at", 0);
    d.set("choice", 1);
    CHECK(looksAt(d, 0));                                        // the item is the same in both approaches
    d.press("next_and_look");
    CHECK(d.get("current") == 1 && looksAt(d, -1));             // that one has nothing to look at
    d.set("current", 0);
    d.press("back");
    d.press("item/next");
    d.press("back");
    CHECK(d.get("current") == 0 && looksAt(d, -1));
    d.ask("item 1\nTwo | ON\nat: -0.4 0.7 -1.6");
    d.press("next_and_look");
    CHECK(d.get("current") == 1 && looksAt(d, 1));
    d.press("next");
    CHECK(looksAt(d, -1));
}

void sections() {
    Desk d;
    CHECK(d.get("section") == 0 && d.text("section_name") == "A" && d.get("section_items") == 2 && d.get("section_done") == 0 && d.get("sections") == 4);
    d.press("next");
    CHECK(d.get("section_done") == 1 && d.get("items") == 3 && d.get("items_done") == 1);        // A and B: not the other approach, not Fire
    d.press("section/reset");
    CHECK(d.get("section_done") == 0);
    d.press("section/next");
    CHECK(d.get("section") == 1 && d.text("section_name") == "B");
    d.press("section/previous");
    CHECK(d.get("section") == 0);
    d.set("section", 3);
    CHECK(d.text("section_name") == "Fire" && d.get("items") == 3);
    d.set("toggle", 5);
    CHECK(d.get("section_done") == 1 && d.get("items_done") == 0);
    d.set("reset_section", 3);
    CHECK(d.get("section_done") == 0 && d.get("reset_section") == -1);
    CHECK(d.get("choice") == 0 && d.text("choice_name") == "ILS");
    d.press("section/next_choice");
    CHECK(d.get("choice") == 1 && d.text("choice_name") == "Visual" && d.get("items") == 4);
    d.press("section/next_choice");
    CHECK(d.get("choice") == 0);
    d.set("choice", 1);
    CHECK(d.get("choice") == 1);
}

void theFile() {
    Desk d;
    CHECK(d.text("name") == "Desk" && d.text("file") == kFolder + "checkdeck.txt" && d.text("note").empty() && d.text("version") == "v1" && d.text("json").find("\"Desk\"") != std::string::npos);
    const int revision = d.get("revision");
    d.press("next");
    d.press("checklist/reset");
    CHECK(d.get("items_done") == 0 && d.get("current") == 0 && d.get("revision") == revision);
    d.press("checklist/reload");
    CHECK(d.get("revision") > revision);
    d.hangar.put(kOwn + "red.txt", checklist("Red"));
    CHECK(d.session.link(kOwn + "red.txt", "=Blue", true).error.empty());
    d.press("next");
    d.paint("Blue");
    CHECK(d.text("livery") == "Blue" && d.text("livery_offer") == "Red" && !d.text("livery_info").empty());
    d.press("checklist/stay");
    CHECK(d.text("livery_offer").empty() && d.text("name") == "Desk");
    d.paint("");
    d.paint("Blue");
    d.press("checklist/change");
    CHECK(d.text("livery_offer").empty() && d.text("name") == "Red");
}

void nothingOpen() {
    Desk d;
    d.hangar.acf.clear();
    d.begin();
    CHECK(d.get("current") == -1 && d.get("section") == -1 && d.get("items") == 0 && d.get("choice") == 0 && d.get("sections") == 0 && d.text("note") == "No aircraft yet");
    for (const auto &g : d.offers.gets) g.second();             // none of them reads past an empty list
    for (const auto &t : d.offers.texts) if (t.first != "checkdeck/edit_state") CHECK(t.second().size() < 40);
    CHECK(d.text("current_text").empty() && d.text("section_name").empty() && d.text("choice_name").empty() && d.get("current_met") == -1 && d.get("current_tick") == 0);
    for (const auto &c : commands()) c.run(d.actions);
    for (const auto &s : d.offers.sets) for (int v : {-5, 0, 3, 100000}) s.second(v);
    CHECK(d.get("current") == -1);
}

void theWindow() {
    Desk d;
    for (const char *press : {"show_or_hide", "window/toggle"}) {
        d.press(press);
        CHECK(d.get("window_open") == 1);
        d.press(press);
        CHECK(d.get("window_open") == 0);
    }
    d.press("window/show");
    CHECK(d.get("window_open") == 1 && d.get("window_own_frame") == 1 && d.get("window_popped_out") == 0);
    d.set("window_drag", 99);
    CHECK(d.get("window_drag") == Left);                        // the last one a hand can have
    d.set("window_drag", -99);
    CHECK(d.get("window_drag") == Drop);
    d.set("keyboard", 1);
    CHECK(d.get("keyboard") == 1);
    d.set("keyboard", 0);
    CHECK(d.get("keyboard") == 0);
    d.press("window/pop_out");
    CHECK(d.get("window_popped_out") == 1 && d.get("window_open") == 1);
    d.press("window/hide");
    CHECK(d.get("window_open") == 0);
    d.set("window_open", 1);
    CHECK(d.get("window_open") == 1);
    d.set("editing", 5);
    CHECK(d.get("editing") == 1 && d.editor.open());
}

void theSettings() {
    Desk d;
    const int saves = d.hangar.saves;
    d.press("checklist/self_tick");
    CHECK(d.settings.selfTick == 1 && d.hangar.saves == saves + 1 && d.get("settings/self_tick") == 1);
    d.press("checklist/self_tick");
    CHECK(d.settings.selfTick == 0);
    d.press("checklist/auto_next");
    CHECK(d.settings.autoNext == 1 && d.get("settings/auto_next") == 1);
    const int before = d.hangar.saves;
    d.set("settings/text_size", 99);
    CHECK(d.settings.textSize == 2 && d.hangar.saves == before + 1);
    d.set("settings/text_size", 2);
    CHECK(d.hangar.saves == before + 1);                         // nothing new
    d.hangar.put(kOwn + "a.txt", checklist("Own"));
    d.set("settings/aircraft_folder_first", 0);
    CHECK(d.text("name") == "Own");
}

// What the README and the page count on.
void theNames() {
    Desk d;
    std::set<std::string> one;
    for (const auto &n : d.offers.names) { CHECK(n.rfind("checkdeck/", 0) == 0); one.insert(n); }
    CHECK(one.size() == d.offers.names.size() && one.size() == 47);
    CHECK(!one.count("checkdeck/settings/phone") && !one.count("checkdeck/settings/left"));        // no web page may turn the phone on
    std::set<std::string> names;
    for (const auto &c : commands()) names.insert(c.name);
    CHECK(names.size() == 23 && commands().size() == 23);
    for (const auto &t : d.offers.texts) CHECK(t.second().find(kKey) == std::string::npos && t.second().find("K7PM") == std::string::npos);       // X-Plane's web server shows them to anybody
}

} // namespace

void testActions() {
    theItems();
    looking();
    sections();
    theFile();
    nothingOpen();
    theWindow();
    theSettings();
    theNames();
}
