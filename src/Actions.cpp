#include "Actions.h"

#include <algorithm>

void Actions::next(bool thenLook) {
    list_.next(settings_.autoNext);
    look_.follow(thenLook);
}

void Actions::back() {
    list_.back();
    look_.follow(false);
}

void Actions::toggle(int item) {
    list_.toggle(item, settings_.autoNext);
    look_.follow(false);
}

void Actions::goTo(int item) {
    list_.setCurrent(item);
    look_.follow(false);
}

void Actions::step(int by) {
    list_.step(by);
    look_.follow(false);
}

void Actions::goToSection(int section) {
    list_.setSection(section);
    look_.follow(false);
}

void Actions::stepSection(int by) {
    list_.moveSection(by);
    look_.follow(false);
}

void Actions::resetSection(int section) {
    list_.resetSection(section);
    look_.follow(false);
}

void Actions::choose(int choice) {
    const int before = list_.current();
    list_.setChoice(choice);
    if (list_.current() != before) look_.follow(false);         // it went to the other approach: the eye does not stay at this one
}

void Actions::nextChoice() {
    const int n = int(list_.profile().choices.size());
    if (n) choose((list_.choice() + 1) % n);
}

void Actions::look(int item) {
    if (item < 0) look_.goHome(); else look_.lookAt(item);
}

void Actions::lookOrBack() { look(look_.on() ? -1 : list_.current()); }

void Actions::set(const Setting &s, int value) {
    const int v = std::clamp(value, s.low, s.high);
    if (settings_.*s.value == v) return;
    settings_.*s.value = v;
    if (s.value == &Settings::aircraftFolderFirst) session_.otherFolderFirst(); else hangar_.saveSettings();
}

void Actions::turn(int Settings::*value) {
    for (const auto &s : kSettings) if (s.value == value) set(s, !(settings_.*value));
}

// X-Plane's lists of commands for keys and joysticks make headings out of what comes before the
// last slash, and sort by name below it. So: the everyday ones on top, the others in groups.
const std::vector<Command> &commands() {
    static const std::vector<Command> all = {
        {"checkdeck/next_and_look", "Tick this item, then look at the next one", [](Actions &a) { a.next(true); }},
        {"checkdeck/next", "Tick this item and go to the next", [](Actions &a) { a.next(false); }},
        {"checkdeck/back", "Untick the last item and return to it", [](Actions &a) { a.back(); }},
        {"checkdeck/look", "Look at this item, press again to look back", [](Actions &a) { a.lookOrBack(); }},
        {"checkdeck/show_or_hide", "Show or hide the checklist window", [](Actions &a) { a.window().show(!a.window().shown()); }},
        {"checkdeck/item/next", "Go to the next item, ticking nothing", [](Actions &a) { a.step(1); }},
        {"checkdeck/item/previous", "Go to the previous item, ticking nothing", [](Actions &a) { a.step(-1); }},
        {"checkdeck/item/toggle", "Tick or untick this item", [](Actions &a) { a.toggleCurrent(); }},
        {"checkdeck/item/look_back", "Look back to where you were", [](Actions &a) { a.look(-1); }},
        {"checkdeck/section/next", "Go to the next section", [](Actions &a) { a.stepSection(1); }},
        {"checkdeck/section/previous", "Go to the previous section", [](Actions &a) { a.stepSection(-1); }},
        {"checkdeck/section/next_choice", "Pick the next choice, such as the approach", [](Actions &a) { a.nextChoice(); }},
        {"checkdeck/section/reset", "Reset this section", [](Actions &a) { a.resetThisSection(); }},
        {"checkdeck/checklist/reset", "Reset the whole checklist", [](Actions &a) { a.session().restart(); }},
        {"checkdeck/checklist/reload", "Read the checklist file again", [](Actions &a) { a.session().readAgain(); }},
        {"checkdeck/checklist/change", "Change to the checklist this livery uses, when CheckDeck asks", [](Actions &a) { a.session().takeOffer(); }},
        {"checkdeck/checklist/stay", "Stay with this checklist, when CheckDeck asks", [](Actions &a) { a.session().stay(); }},
        {"checkdeck/checklist/self_tick", "Turn ticking by itself on or off", [](Actions &a) { a.turn(&Settings::selfTick); }},
        {"checkdeck/checklist/auto_next", "Turn going on to the next section by itself on or off", [](Actions &a) { a.turn(&Settings::autoNext); }},
        {"checkdeck/window/toggle", "Show the checklist window, or hide it when it shows", [](Actions &a) { a.window().show(!a.window().shown()); }},
        {"checkdeck/window/show", "Show the checklist window", [](Actions &a) { a.window().show(true); }},
        {"checkdeck/window/hide", "Hide the checklist window", [](Actions &a) { a.window().show(false); }},
        {"checkdeck/window/pop_out", "Move the checklist out of X-Plane, or back in", [](Actions &a) { a.window().moveOutOrIn(); }},
    };
    return all;
}
