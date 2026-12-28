// Finding out where a control is: the pilot clicks it, the view steps aside, they click it again,
// and the two lines of sight cross at the control. No X-Plane in here.
#pragma once
#include "Look.h"

#include <string>

class Pick : OnlyOne {
public:
    enum class State { Off, First, Aside, Second, Done, Missed };       // First and Second: waiting for that click

    Pick(Cockpit &cockpit, Head &head, Look &look) : cockpit_(cockpit), head_(head), look_(look) {}

    void start(const std::string &name);
    void end(bool home);            // home: the view goes back to where it was
    // Both are true when there is something new to tell the page.
    bool click(double x, double y, double width, double height);      // from the bottom left corner of the screen
    bool everyFrame();

    State state() const { return state_; }
    bool on() const { return state_ == State::First || state_ == State::Aside || state_ == State::Second; }
    const std::string &name() const { return name_; }        // the item's
    const std::string &found() const { return found_; }      // what came out, as JSON

private:
    void stepAside(double x, double y, double width, double height);
    void cross(double x, double y, double width, double height);

    Cockpit &cockpit_;
    Head &head_;
    Look &look_;

    State state_ = State::Off;
    Home start_;                    // the view when it began
    Pose one_, two_;                // at the first click, and a step aside
    Vec3 along_;                    // the first line of sight
    double began_ = 0;              // the step aside
    std::string name_, found_;
};
