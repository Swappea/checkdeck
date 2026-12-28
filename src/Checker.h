// Asks the aircraft, five times a second, which items are done, and moves the eye on when the one
// it is at was. No X-Plane in here.
#pragma once
#include "Checklist.h"
#include "Hangar.h"
#include "Look.h"
#include "Settings.h"

#include <string>
#include <utility>

class Checker : OnlyOne {
public:
    Checker(Checklist &list, Look &look, const Settings &settings, const Hangar &hangar, Reader read)
        : list_(list), look_(look), settings_(settings), hangar_(hangar), read_(std::move(read)) {}

    void everyFrame(double now);
    void newChecklist() { told_ = 0; }
    // Every linked item with its conditions and what the aircraft says now, for the page that
    // shows them: [{"item":3,"when":[{"text":"a/b = 1","now":0}]}]. "now" is null without a dataref.
    const std::string &links(int revision);

private:
    void tellSilent();
    std::string linkOf(const Item &item) const;

    Checklist &list_;
    Look &look_;
    const Settings &settings_;
    const Hangar &hangar_;
    Reader read_;
    double last_ = 0;
    int told_ = 0;                  // how many items the log says cannot check themselves
    std::string links_;
    double linksMade_ = -1;         // when, and of which revision
    int linksOf_ = -1;
};
