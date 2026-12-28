// The checklist itself: ticking, moving on, and checking items against the aircraft.
// No X-Plane in here, so tests can run it on its own.
#pragma once
#include "Profile.h"

#include <functional>
#include <vector>

// Gives a dataref's value; false when there is no such dataref.
using Reader = std::function<bool(const Side &, double &)>;

class Checklist {
public:
    enum Tick { Open = 0, ByHand = 1, ByItself = 2 };

    void load(Profile p);
    void replace(Profile p, const std::vector<int> &was);   // edited: keeps the ticks. was: each item's old number, or -1
    void clear() { load(Profile()); }
    bool loaded() const { return !profile_.items.empty(); }
    const Profile &profile() const { return profile_; }

    int current() const { return current_; }
    int choice() const { return choice_; }
    const std::vector<int> &ticks() const { return ticks_; }
    // 1 yes, 0 no, -1 not known (nothing to go by, or not yet), -2 it should tell and cannot:
    // a dataref the aircraft does not have, or a line that could not be read
    const std::vector<int> &met() const { return met_; }

    void restart();
    void setCurrent(int item);
    void setChoice(int choice);
    // Tick the current item and go on. The last one of a section: stay, so that the pilot sees it is
    // done, and the next press goes on. With "onward" that press is not needed.
    void next(bool onward = false);
    void back();              // untick the last one and return to it
    void toggle(int item, bool onward = false);
    void step(int by);        // to the next or last item, ticking nothing
    void setSection(int section);
    void moveSection(int by);
    void resetSection(int section);
    void update(const Reader &read, double seconds, bool selfTick = true);

    int sectionOf(int item) const;
    bool sectionDone(int section) const;
    int ticked(int section) const;
    bool inFlow(int section) const;      // part of this flight: no group, and its choice is picked

private:
    void ask(const Reader &read, double seconds);
    bool tickItself(int item, double seconds, bool selfTick);
    int firstOpen(int section, int from) const;
    void goOn(bool nextSection);
    bool valid(int item) const { return item >= 0 && item < int(profile_.items.size()); }

    Profile profile_;
    int current_ = -1, choice_ = 0;
    std::vector<int> ticks_, met_;
    std::vector<double> since_;   // how long the condition has been true
    std::vector<double> silent_;  // how long the aircraft has not had one of its datarefs
    std::vector<char> refused_;   // unticked by hand: leave it alone until it changes
};
