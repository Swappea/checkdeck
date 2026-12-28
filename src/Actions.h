// What the pilot can do with a key, a Stream Deck, the page or a phone. No X-Plane in here.
#pragma once
#include "ChecklistWindow.h"
#include "Hangar.h"
#include "Look.h"
#include "Session.h"
#include "Settings.h"

#include <vector>

class Actions : OnlyOne {
public:
    Actions(Checklist &list, Look &look, Session &session, ChecklistWindow &window, Settings &settings, Hangar &hangar)
        : list_(list), look_(look), session_(session), window_(window), settings_(settings), hangar_(hangar) {}

    void next(bool thenLook);          // tick the item and go on
    void back();
    void toggle(int item);
    void toggleCurrent() { toggle(list_.current()); }

    void goTo(int item);
    void step(int by);                 // ticking nothing
    void goToSection(int section);
    void stepSection(int by);
    void resetSection(int section);
    void resetThisSection() { resetSection(list_.sectionOf(list_.current())); }
    void choose(int choice);           // such as the approach
    void nextChoice();

    void look(int item);               // -1: look back
    void lookOrBack();

    void set(const Setting &s, int value);
    void turn(int Settings::*value);   // a setting that is on or off

    Session &session() { return session_; }
    ChecklistWindow &window() { return window_; }

private:
    Checklist &list_;
    Look &look_;
    Session &session_;
    ChecklistWindow &window_;
    Settings &settings_;
    Hangar &hangar_;
};

struct Command { const char *name, *text; void (*run)(Actions &); };
const std::vector<Command> &commands();
