#include "Finder.h"
#include "Checklist.h"
#include "Link.h"
#include "Number.h"

#include <algorithm>
#include <cmath>
#include <utility>

void Finder::start(const std::string &words) {
    stop();
    const size_t n = numbers_.list();
    words_ = words;
    back_.assign(n, 0);
    set_ = last_ = back_;
    in_.assign(n, 1);
    state_ = State::Quiet;
    next_ = cockpit_.now();
}

void Finder::stop() {
    state_ = State::Off;
    for (auto *v : {&back_, &set_, &last_}) *v = std::vector<double>();      // some hundred thousand numbers: {} would keep the room for them
    in_ = std::vector<char>();
    words_.clear();
    found_.clear();
    looks_ = 0;
    reading_ = knowSet_ = false;
    numbers_.forget();
}

void Finder::read(bool set) {
    if (state_ != State::Ready && state_ != State::Found) return;
    state_ = State::Reading;
    reading_ = set;
    looks_ = 0;
    next_ = cockpit_.now() + 0.3;
}

// A few looks, a moment apart: what changes between them changes by itself.
bool Finder::everyFrame() {
    if ((state_ != State::Quiet && state_ != State::Reading) || cockpit_.now() < next_) return false;
    std::vector<double> now = last_;
    numbers_.look(now);
    if (looks_) dropRestless(now);
    last_ = std::move(now);
    next_ = cockpit_.now() + 0.4;         // after the look: some aircraft take a while to read
    if (++looks_ < 3) return false;
    if (state_ == State::Quiet) { back_ = last_; state_ = State::Ready; return true; }
    compare();
    if (reading_) { listFound(); state_ = State::Found; }
    else state_ = State::Ready;
    return true;
}

void Finder::dropRestless(const std::vector<double> &now) {
    for (size_t i = 0; i < now.size(); ++i) if (!same(now[i], last_[i]) || !std::isfinite(now[i])) in_[i] = 0;
}

void Finder::compare() {
    for (size_t i = 0; i < last_.size(); ++i) {
        if (!in_[i]) continue;
        const double v = last_[i];
        if (!reading_) in_[i] = same(v, back_[i]);
        else in_[i] = knowSet_ ? same(v, set_[i]) : !same(v, back_[i]);
    }
    if (reading_ && !knowSet_) { set_ = last_; knowSet_ = true; }
}

void Finder::listFound() {
    struct Hit { int points = 0; std::string name; double was = 0, now = 0; };
    std::vector<Hit> hits;
    for (size_t i = 0; i < in_.size(); ++i) {
        if (!in_[i]) continue;
        const std::string n = numbers_.name(i);
        hits.push_back({likely(n, words_, back_[i], set_[i]), n, back_[i], set_[i]});
    }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b) { return a.points > b.points; });
    found_ = "\"count\":" + std::to_string(hits.size()) + ",\"found\":[";
    for (size_t i = 0; i < hits.size() && i < 12; ++i) {
        const std::string v = "\"was\":" + withDigits(hits[i].was, 4) + ",\"now\":" + withDigits(hits[i].now, 4);
        found_ += std::string(i ? "," : "") + "{\"name\":" + ::quoted(hits[i].name) + "," + v + ",\"when\":" + ::quoted(conditionFor(hits[i].name, hits[i].was, hits[i].now)) + "}";
    }
    found_ += "]";
}
