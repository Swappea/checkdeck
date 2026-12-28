// Looking at a control and back: where the view is on its way to, and when it goes home.
// No X-Plane in here.
#pragma once
#include "Checklist.h"
#include "Head.h"

#include <optional>

class Look : OnlyOne {
public:
    Look(Cockpit &cockpit, Head &head, const Checklist &list) : cockpit_(cockpit), head_(head), list_(list) {}

    void lookAt(int item);          // nothing happens for one without a control to show
    void goHome();
    void letGo();                   // stop where the view is. Only the zoom goes back, unless the pilot changed that too
    void endNow();                  // home at once, without a way there
    void follow(bool wanted);       // after a step in the checklist: on to its item, if we were looking or were asked to
    void everyFrame(int lookBackSeconds);       // that long at a control in flight, then home; 0: until told

    void flightBegan() { flightBegan_ = cockpit_.now(); }      // X-Plane puts the pilot in the seat now
    void forgetSeat() { seat_.reset(); }                       // another aircraft
    void nextHome(const std::optional<Home> &home) { nextHome_ = home; }      // where the next look goes back to, if not to where it began

    bool on() const { return state_ != State::Off && state_ != State::Returning; }
    bool idle() const { return state_ == State::Off; }
    bool returning() const { return state_ == State::Returning; }
    bool onScreen() const { return on() && state_ != State::Waiting && !inVr_; }        // there is a ring to draw
    bool inVr() const { return on() && inVr_; }                                         // there is one to put into the cockpit
    int item() const { return item_; }
    double arriving() const;                    // 0 when it sets out, 1 a little after it is there
    std::optional<Home> home() const;           // while the view is away from it

private:
    enum class State { Off, Waiting, Going, There, Returning };      // Waiting: for the cockpit, from an outside view

    void showInVr(int item);
    void waitForCockpit();
    void arriveFromOutside();
    void rememberSeat();
    void travel(const Pose &to, State state);
    void stay(double now, int lookBackSeconds);
    void travelOn(double now);
    void skipStandstill(double now);
    Pose poseFor(int item) const;

    Cockpit &cockpit_;
    Head &head_;
    const Checklist &list_;

    State state_ = State::Off;
    int item_ = -1;
    bool inVr_ = false;             // only the ring, the head stays where it is
    Home home_;
    Pose from_, to_;
    double began_ = 0, arrived_ = 0, takes_ = 1;
    double settles_ = 0;            // seconds until the sway can be told
    double lastFrame_ = 0;
    double flightBegan_ = -1e9;
    std::optional<Home> nextHome_;
    // The last view from inside. In an outside view the head's angles are those of the camera out
    // there, and going home to them would leave the pilot looking sideways.
    std::optional<Pose> seat_;
};
