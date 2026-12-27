// The checklist itself: reading a file, ticking, moving on, and checking items
// against the aircraft. No X-Plane in here, so tests can run it on its own.
#pragma once
#include <functional>
#include <string>
#include <vector>

struct Vec3 { double x = 0, y = 0, z = 0; };

// One side of a comparison: a number, or a dataref (index -1 when it is not an array).
struct Side { std::string name; int index = -1; double number = 0; };

// "sim/cockpit2/electrical/battery_on[0] = 1". Ops: = ! < > l (<=) g (>=)
struct Condition { Side a, b; char op = '='; std::string text; };

struct Item {
    std::string text, action, panel;   // "Battery | ON | Left console"
    std::string heading;               // a line of its own above this item
    int line = 0;                      // in the file, to find it again
    std::vector<Vec3> at;     // the controls, in pilots_head_x/y/z metres
    bool hasFace = false;     // which way its panel faces: the camera sits straight in front of it
    Vec3 face;                // without it, on the line from the seat
    bool hasEye = false;      // or the exact spot to look from
    Vec3 eye;
    double fov = 0;           // 0: the usual one
    double ring = 0;          // radius in metres, 0: one that fits a switch
    std::vector<Condition> when;  // all must be true
    std::vector<std::string> lines;   // all of these as they are in the file, to edit them
    std::string problem;      // what could not be read here; empty: nothing
    bool unsure = false;      // that may have been a condition, so it must not tick itself on the others
};

struct Problem { int line = 0; std::string text; int item = -1; };   // a line that was skipped; item -1: not about one

struct Section {
    std::string name;
    std::string choice;       // part of the flight only while this choice is picked
    std::string group;        // has one: never part of the flow, only when needed (icing, emergencies)
    int first = 0, count = 0; // items
};

struct Profile {
    std::string name;
    std::vector<std::string> aircraft;  // .acf file names
    std::vector<std::string> choices;
    bool hasSeat = false;
    Vec3 seat;                // the pilot's eyes; without it, where they are when the look begins
    std::vector<Condition> looking;     // set while the eye is on, put back after: "sim/... = 1"
    std::vector<Section> sections;
    std::vector<Item> items;
    std::vector<Problem> problems;      // the first hundred
    int problemCount = 0;
};

bool parseCondition(const std::string &text, Condition &out);
// The text file, see README. A line it cannot read costs that line, not the checklist: it goes into
// "problems". False only when there is no checklist to show at all.
bool parseProfile(const std::string &file, Profile &out, std::string &error);
bool isFor(const Profile &p, const std::string &acf);   // by .acf file name; a file that names none is for any
std::string quoted(const std::string &s);               // as a JSON string
std::string toJson(const Profile &p);                   // for the page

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
