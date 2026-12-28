// Finding the dataref behind a switch. Everything the simulator and the aircraft publish is read
// before and after the pilot moves the switch. What moved with it, and with nothing else, is what
// we are after. No X-Plane in here.
#pragma once
#include "Cockpit.h"

#include <cstddef>
#include <string>
#include <vector>

// All numbers there are to read. The plugin gives the real ones (xplane/AllDatarefs), the tests some of their own.
class Numbers : OnlyOne {
public:
    virtual ~Numbers() = default;
    virtual size_t list() = 0;                                     // find out what there is: how many numbers
    virtual void look(std::vector<double> &out) const = 0;         // what they are now; what is gone stays as it was
    virtual std::string name(size_t i) const = 0;                  // "x/y", or "x/y[2]"
    virtual void forget() = 0;
};

class Finder : OnlyOne {
public:
    enum class State { Off, Quiet, Ready, Reading, Found };        // Quiet: nobody touches anything. Ready: for the pilot to move it

    Finder(Numbers &numbers, const Cockpit &cockpit) : numbers_(numbers), cockpit_(cockpit) {}

    void start(const std::string &words);                          // the item's, to tell what sounds like it
    void read(bool set);                                           // it was moved: set, or back
    void stop();
    bool everyFrame();                                             // true when there is something new to tell the page

    State state() const { return state_; }
    bool again() const { return knowSet_; }                        // it was seen set once: another round leaves fewer
    const std::string &found() const { return found_; }            // as JSON

private:
    void dropRestless(const std::vector<double> &now);
    void compare();
    void listFound();

    Numbers &numbers_;
    const Cockpit &cockpit_;
    State state_ = State::Off;
    std::vector<double> back_, set_, last_;                        // the switch not set, set, and the last look
    std::vector<char> in_;                                         // still a candidate
    std::string words_, found_;
    double next_ = 0;
    int looks_ = 0;
    bool reading_ = false, knowSet_ = false;                       // reading_: which way
};
