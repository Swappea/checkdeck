#include "Look.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr double kMove = 0.6, kMoveFar = 0.9;       // seconds for the view to travel: at least, and at most
constexpr double kStandstill = 0.25;                // X-Plane took longer than this for a frame
constexpr double kWaitForCockpit = 1;
constexpr double kMovedAway = 0.35;                 // so far from the control, the pilot has moved on
constexpr double kSeated = 3;                       // seconds into a flight in which X-Plane may move the view itself
}

Pose Look::poseFor(int item) const {
    const Profile &p = list_.profile();
    const Vec3 homeEye{home_.pose.x, home_.pose.y, home_.pose.z};
    Pose to = ::lookAt(p.items[size_t(item)], p.hasSeat ? p.seat : homeEye);
    const Pose now = head_.read();
    to.right = now.right;
    to.up = now.up;
    to.roll = now.roll;
    return aimed(to);
}

void Look::travel(const Pose &to, State state) {
    from_ = head_.read();
    to_ = to;
    state_ = state;
    began_ = cockpit_.now();
    takes_ = std::clamp(apart(from_, to_) * 0.7, kMove, kMoveFar);
    cockpit_.wake();
}

// Outside there is no way to travel from: straight to the item, without a stop in the seat.
void Look::arriveFromOutside() {
    if (seat_) home_ = {*seat_, false};
    else {
        home_ = {head_.read(), true};
        home_.pose.psi = home_.pose.the = 0;
    }
    settles_ = 0.5;       // at first it still tells the outside camera's pitch, then the sway comes in slowly
    from_ = to_ = poseFor(item_);
    state_ = State::Going;
    began_ = cockpit_.now();
    takes_ = kMove;
    head_.write(to_);
}

void Look::showInVr(int item) {
    letGo();
    if (!cockpit_.inside()) cockpit_.goInside();
    item_ = item;
    inVr_ = true;
    state_ = State::There;
    cockpit_.wake();
}

void Look::waitForCockpit() {
    cockpit_.goInside();
    state_ = State::Waiting;
    began_ = cockpit_.now();
    if (cockpit_.inside()) arriveFromOutside();
    cockpit_.wake();
}

void Look::lookAt(int item) {
    const auto &items = list_.profile().items;
    if (item < 0 || item >= int(items.size()) || items[size_t(item)].at.empty()) return;
    if (cockpit_.headset()) { showInVr(item); return; }
    item_ = item;
    if (state_ == State::Waiting) return;
    if (state_ == State::Off) {
        if (!cockpit_.inside()) { waitForCockpit(); return; }
        home_ = nextHome_ ? *nextHome_ : Home{head_.read(), false};
        settles_ = 0;
        seat_ = home_.pose;        // also when the pilot leaves for outside before we are back
    }
    nextHome_.reset();
    travel(poseFor(item), State::Going);
}

void Look::goHome() {
    if (state_ == State::Waiting || inVr_) { state_ = State::Off; inVr_ = false; return; }
    if (on()) travel(home_.pose, State::Returning);
}

void Look::letGo() {
    if (home()) {
        const bool ours = state_ != State::There || std::fabs(head_.read().fov - to_.fov) < 0.5;
        if (ours) cockpit_.zoomTo(home_.pose.fov);
    }
    state_ = State::Off;
    inVr_ = false;
}

void Look::endNow() {
    if (home()) head_.write(home_.pose);
    state_ = State::Off;
    inVr_ = false;
}

void Look::follow(bool wanted) {
    if (!wanted && !on()) return;
    const int i = list_.current();
    if (i >= 0 && !list_.ticks()[size_t(i)] && !list_.profile().items[size_t(i)].at.empty()) lookAt(i);
    else goHome();
}

double Look::arriving() const {
    return std::clamp((cockpit_.now() - began_) / (takes_ + 0.3), 0.0, 1.0);
}

std::optional<Home> Look::home() const {
    if (state_ == State::Off || state_ == State::Waiting || inVr_) return std::nullopt;
    return home_;
}

// X-Plane can stand still for seconds, most of all when a flight begins. The view goes on from
// where it was then, or a look asked for in between would be over before it was seen.
void Look::skipStandstill(double now) {
    const double still = now - std::max(lastFrame_, began_);
    if (still > kStandstill && state_ != State::Off && state_ != State::There) began_ += still - kStandstill;
    lastFrame_ = now;
}

void Look::rememberSeat() {
    if (cockpit_.inside()) seat_ = head_.read();
}

// At the control. When the pilot moves on (a quick look, a big pan) the view is theirs. But X-Plane
// also puts it in the seat itself, when a flight begins.
void Look::stay(double now, int lookBackSeconds) {
    if (apart(head_.read(), to_) > kMovedAway) {
        if (now - flightBegan_ < kSeated) travel(to_, State::Going); else letGo();
        return;
    }
    if (!cockpit_.onGround() && lookBackSeconds && now - arrived_ > lookBackSeconds) goHome();
}

void Look::travelOn(double now) {
    if (now - began_ >= settles_) head_.steady(home_);
    if (state_ == State::Returning) to_ = home_.pose;
    const double t = (now - began_) / takes_;
    head_.write(blend(from_, to_, t));
    if (t < 1) return;
    if (state_ == State::Returning) { state_ = State::Off; return; }
    state_ = State::There;
    arrived_ = now;
}

void Look::everyFrame(int lookBackSeconds) {
    const double now = cockpit_.now();
    skipStandstill(now);
    if (inVr_) {                                  // the ring stays until its item is done
        if (!cockpit_.headset()) letGo();
        return;
    }
    if (state_ == State::Off) { rememberSeat(); return; }
    if (state_ == State::Waiting) {
        if (cockpit_.inside()) arriveFromOutside();
        else if (now - began_ > kWaitForCockpit) state_ = State::Off;
        return;
    }
    if (!cockpit_.inside()) { endNow(); return; }        // left the cockpit: put the seat back, and that is all
    if (state_ == State::There) stay(now, lookBackSeconds);
    else travelOn(now);
}
