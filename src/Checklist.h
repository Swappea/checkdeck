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
struct Condition { Side a, b; char op = '='; };

struct Item {
    std::string id, text, set, where;
    std::vector<Vec3> at;     // the controls, in pilots_head_x/y/z metres
    bool hasFace = false;     // which way its panel faces: the camera sits straight in front of it
    Vec3 face;                // without it, on the line from the seat
    bool hasEye = false;      // or the exact spot to look from
    Vec3 eye;
    double fov = 0;           // 0: the usual one
    double ring = 0;          // radius in metres, 0: one that fits a switch
    std::vector<Condition> when;  // all must be true
};

struct Section {
    std::string id, name;
    std::string choice;       // part of the flight only while this choice is picked
    bool extra = false;       // never part of the flow: icing, emergencies
    int first = 0, count = 0; // items
};

struct Profile {
    std::string name;
    std::vector<std::string> aircraft;  // .acf file names
    std::vector<std::string> choices;
    bool hasSeat = false;
    Vec3 seat;                // the pilot's eyes; without it, where they were when the aircraft loaded
    std::vector<Condition> looking;     // set while the eye is on, put back after: "sim/... = 1"
    std::vector<Section> sections;
    std::vector<Item> items;
    std::string json;         // as read, for the pages
};

bool parseCondition(const std::string &text, Condition &out);
bool parseProfile(const std::string &json, Profile &out, std::string &error);

// Gives a dataref's value; false when there is no such dataref.
using Reader = std::function<bool(const Side &, double &)>;

class Checklist {
public:
    enum Tick { Open = 0, ByHand = 1, ByItself = 2 };

    void load(Profile p);
    void clear() { load(Profile()); }
    bool loaded() const { return !profile_.items.empty(); }
    const Profile &profile() const { return profile_; }

    int current() const { return current_; }
    int choice() const { return choice_; }
    const std::vector<int> &ticks() const { return ticks_; }
    const std::vector<int> &met() const { return met_; }  // 1 yes, 0 no, -1 the aircraft cannot tell

    void restart();
    void setCurrent(int item);
    void setChoice(int choice);
    void next();              // tick the current item and go on
    void back();              // untick the last one and return to it
    void toggle(int item);
    void moveSection(int by);
    void resetSection(int section);
    void update(const Reader &read, double seconds);

    int sectionOf(int item) const;
    bool sectionDone(int section) const;

private:
    bool inFlow(int section) const;
    int firstOpen(int section, int from) const;
    void goOn(bool nextSection);
    bool valid(int item) const { return item >= 0 && item < int(profile_.items.size()); }

    Profile profile_;
    int current_ = -1, choice_ = 0;
    std::vector<int> ticks_, met_;
    std::vector<double> since_;   // how long the condition has been true
    std::vector<char> refused_;   // unticked by hand: leave it alone until it changes
};
