#include "Pick.h"
#include "Number.h"

namespace {
constexpr double kStepAside = 0.45;       // seconds
constexpr double kMiss = 0.04;            // metres the two lines of sight may pass each other

std::string three(const Vec3 &v) {
    return "\"" + withPlaces(v.x, 3) + " " + withPlaces(v.y, 3) + " " + withPlaces(v.z, 3) + "\"";
}
}

void Pick::start(const std::string &name) {
    start_ = look_.home().value_or(Home{head_.read(), false});
    look_.letGo();
    head_.forget();
    name_ = name;
    found_.clear();
    state_ = State::First;
    cockpit_.wake();
}

void Pick::end(bool home) {
    if (on() && home && cockpit_.inside()) head_.write(start_.pose);
    state_ = State::Off;
    look_.nextHome(std::nullopt);
}

void Pick::stepAside(double x, double y, double width, double height) {
    one_ = head_.read();
    along_ = rayAt(one_, x, y, width, height);
    two_ = aside(one_, along_);
    began_ = cockpit_.now();
    state_ = State::Aside;
}

void Pick::cross(double x, double y, double width, double height) {
    const Pose now = head_.read();
    Vec3 at;
    double miss = 0;
    if (meet(one_, along_, now, rayAt(now, x, y, width, height), at, miss) && miss < kMiss) {
        found_ = "\"at\":" + three(at) + ",\"eye\":" + three({one_.x, one_.y, one_.z}) + ",\"zoom\":" + withPlaces(one_.fov, 0);
        state_ = State::Done;
        look_.nextHome(start_);
    } else state_ = State::Missed;
    head_.write(one_);
}

bool Pick::click(double x, double y, double width, double height) {
    if (state_ == State::First) { stepAside(x, y, width, height); return false; }
    if (state_ != State::Second) return false;
    cross(x, y, width, height);
    return true;
}

bool Pick::everyFrame() {
    if (on() && !cockpit_.inside()) { end(false); return true; }
    if (state_ == State::First && !start_.steady) {       // given here, in the frames, so that the next one tells the sway
        head_.steady(start_);
        if (!start_.steady) head_.write(start_.pose);
    }
    if (state_ != State::Aside) return false;
    const double t = (cockpit_.now() - began_) / kStepAside;
    head_.write(blend(one_, two_, t));
    if (t < 1) return false;
    state_ = State::Second;
    return true;
}
