#include "Checklist.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

constexpr double kSettle = 0.5;       // a switch passing through a position does not count
constexpr double kTolerance = 0.005;
constexpr double kSilent = 15;        // an aircraft may publish its datarefs a little late

bool holds(const Condition &c, const Reader &read, bool &known) {
    double a = c.a.number, b = c.b.number;
    if (!c.a.name.empty() && !read(c.a, a)) known = false;
    if (!c.b.name.empty() && !read(c.b, b)) known = false;
    switch (c.op) {
    case '=': return std::fabs(a - b) <= kTolerance;
    case '!': return std::fabs(a - b) > kTolerance;
    case '<': return a < b;
    case '>': return a > b;
    case 'l': return a <= b + kTolerance;
    case 'g': return a >= b - kTolerance;
    }
    return false;
}

} // namespace

void Checklist::load(Profile p) {
    profile_ = std::move(p);
    choice_ = 0;
    restart();
}

void Checklist::replace(Profile p, const std::vector<int> &was) {
    const Checklist old = *this;
    load(std::move(p));
    if (old.choice_ < int(profile_.choices.size())) choice_ = old.choice_;
    for (size_t i = 0; i < was.size() && i < profile_.items.size(); ++i) {
        if (!old.valid(was[i])) continue;
        const size_t o = size_t(was[i]);
        ticks_[i] = old.ticks_[o];
        // What the aircraft said was about the old condition
        const Item &a = old.profile_.items[o], &b = profile_.items[i];
        if (a.unsure == b.unsure && std::equal(a.when.begin(), a.when.end(), b.when.begin(), b.when.end(), [](const Condition &x, const Condition &y) { return x.text == y.text; })) {
            met_[i] = old.met_[o]; since_[i] = old.since_[o]; silent_[i] = old.silent_[o]; refused_[i] = old.refused_[o];
        }
        if (was[i] <= old.current_) current_ = int(i);      // or, when that one is gone, one before it
    }
    for (size_t i = 0; i < was.size() && i < profile_.items.size(); ++i) if (was[i] == old.current_ && old.current_ >= 0) current_ = int(i);
}

void Checklist::restart() {
    const size_t n = profile_.items.size();
    ticks_.assign(n, Open);
    met_.assign(n, -1);
    since_.assign(n, 0);
    silent_.assign(n, 0);
    refused_.assign(n, 0);
    current_ = -1;
    for (int s = 0; s < int(profile_.sections.size()) && current_ < 0; ++s)
        if (inFlow(s) && profile_.sections[s].count) current_ = profile_.sections[s].first;
    if (current_ < 0 && n) current_ = 0;       // only emergencies, or only the other choice's: still something to show
}

int Checklist::sectionOf(int item) const {
    for (int s = 0; s < int(profile_.sections.size()); ++s) {
        const auto &q = profile_.sections[s];
        if (item >= q.first && item < q.first + q.count) return s;
    }
    return -1;
}

bool Checklist::inFlow(int s) const {
    const auto &q = profile_.sections[s];
    return q.group.empty() && (q.choice.empty() ||
        (choice_ < int(profile_.choices.size()) && q.choice == profile_.choices[choice_]));
}

int Checklist::firstOpen(int s, int from) const {
    if (s < 0) return -1;
    const auto &q = profile_.sections[s];
    for (int i = std::max(from, q.first); i < q.first + q.count; ++i) if (!ticks_[i]) return i;
    return -1;
}

bool Checklist::sectionDone(int s) const {
    return s >= 0 && profile_.sections[s].count > 0 && firstOpen(s, 0) < 0;
}

// To the next open item: later in this section, then one that was skipped in it,
// then (when asked) on to the next section that still has something to do.
void Checklist::goOn(bool nextSection) {
    const int s = sectionOf(current_);
    if (s < 0) return;
    int i = firstOpen(s, current_ + 1);
    if (i < 0) i = firstOpen(s, 0);
    if (i < 0 && nextSection && profile_.sections[s].group.empty())
        for (int t = s + 1; t < int(profile_.sections.size()) && i < 0; ++t)
            if (inFlow(t)) i = firstOpen(t, 0);
    if (i >= 0) current_ = i;
}

void Checklist::next(bool onward) {
    if (!valid(current_)) return;
    const bool wasDone = sectionDone(sectionOf(current_));
    if (!ticks_[current_]) ticks_[current_] = ByHand;
    refused_[current_] = 0;
    goOn(onward || wasDone);
}

void Checklist::back() {
    if (!valid(current_)) return;
    // The last one ticked by hand before here; the aircraft would tick its own again at once.
    // In a section that is done, the last one is the one we stand on.
    const int here = sectionOf(current_);
    for (int s = here, i = current_ + (sectionDone(here) ? 1 : 0); s >= 0; --s) {
        if (s != here) {
            if (!inFlow(s)) continue;
            i = profile_.sections[s].first + profile_.sections[s].count;
            if (!profile_.sections[here].group.empty()) return;
        }
        while (--i >= profile_.sections[s].first)
            if (ticks_[i] == ByHand) { ticks_[i] = Open; since_[i] = 0; refused_[i] = met_[i] == 1; current_ = i; return; }
    }
}

void Checklist::toggle(int i, bool onward) {
    if (!valid(i)) return;
    if (ticks_[i]) {
        ticks_[i] = Open;
        since_[i] = 0;
        refused_[i] = 1;
        current_ = i;
    } else {
        current_ = i;
        next(onward);
    }
}

void Checklist::setCurrent(int i) { if (valid(i)) current_ = i; }

void Checklist::setChoice(int c) {
    if (c < 0 || c >= int(profile_.choices.size()) || c == choice_) return;
    choice_ = c;
    const int s = sectionOf(current_);
    if (s < 0 || inFlow(s) || !profile_.sections[s].group.empty()) return;
    for (int t = 0; t < int(profile_.sections.size()); ++t)   // was in the other approach: go to this one
        if (profile_.sections[t].choice == profile_.choices[c]) { setSection(t); return; }
}

void Checklist::setSection(int s) {
    if (s < 0 || s >= int(profile_.sections.size()) || !profile_.sections[s].count) return;
    const int i = firstOpen(s, 0);
    current_ = i >= 0 ? i : profile_.sections[s].first;
}

void Checklist::step(int by) {
    const int here = sectionOf(current_);
    if (here < 0 || !by) return;
    for (int i = current_ + by; valid(i); i += by) {
        const int s = sectionOf(i);
        if (s == here || (inFlow(s) && profile_.sections[here].group.empty())) { current_ = i; return; }
    }
}

int Checklist::ticked(int s) const {
    if (s < 0 || s >= int(profile_.sections.size())) return 0;
    const auto b = ticks_.begin() + profile_.sections[s].first;
    return int(std::count_if(b, b + profile_.sections[s].count, [](int t) { return t != Open; }));
}

void Checklist::moveSection(int by) {
    int s = sectionOf(current_);
    if (s < 0) return;
    for (s += by; s >= 0 && s < int(profile_.sections.size()); s += by)
        if (inFlow(s) && profile_.sections[s].count) { setSection(s); return; }
}

void Checklist::resetSection(int s) {
    if (s < 0 || s >= int(profile_.sections.size())) return;
    const auto &q = profile_.sections[s];
    for (int i = q.first; i < q.first + q.count; ++i) { ticks_[i] = Open; since_[i] = 0; refused_[i] = 0; }
    if (q.count) current_ = q.first;
}

void Checklist::ask(const Reader &read, double seconds) {
    for (size_t i = 0; i < profile_.items.size(); ++i) {
        const Item &it = profile_.items[i];
        if (it.unsure) { met_[i] = -2; continue; }
        if (it.when.empty()) continue;
        bool known = true, ok = true;
        for (const auto &c : it.when) ok = holds(c, read, known) && ok;
        silent_[i] = known ? 0 : silent_[i] + seconds;
        met_[i] = known ? ok : silent_[i] < kSilent ? -1 : -2;
    }
}

// True when it was ticked just now.
bool Checklist::tickItself(int i, double seconds, bool selfTick) {
    if (met_[i] != 1) {
        since_[i] = 0;
        if (met_[i] < 0) return false;                    // cannot tell: what is ticked stays ticked
        refused_[i] = 0;
        if (selfTick && ticks_[i] == ByItself) ticks_[i] = Open;
        return false;
    }
    since_[i] += seconds;
    const bool settled = since_[i] >= kSettle;
    if (!selfTick || ticks_[i] || refused_[i] || !settled) return false;
    ticks_[i] = ByItself;
    return true;
}

// Only the section being worked on ticks itself. "Flaps 0" is true in half the
// flight, and an item three sections ahead must not be done before its time.
void Checklist::update(const Reader &read, double seconds, bool selfTick) {
    const int here = sectionOf(current_);
    ask(read, seconds);
    if (here < 0) return;
    const auto &q = profile_.sections[here];
    bool just = false;
    for (int i = q.first; i < q.first + q.count; ++i)
        if (tickItself(i, seconds, selfTick) && i == current_) just = true;
    // On from here only at the moment it is done, so that one can go back to a finished item.
    // Stop at the end of the section: going on to the next one stays the pilot's word.
    if (just) goOn(false);
}
