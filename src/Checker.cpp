#include "Checker.h"
#include "Number.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>

void Checker::everyFrame(double now) {
    if (!list_.loaded() || now - last_ < 0.2) return;
    const int before = list_.current(), section = list_.sectionOf(before);
    const bool done = list_.sectionDone(section);
    list_.update(read_, std::clamp(now - last_, 0.0, 0.5), settings_.selfTick);
    last_ = now;
    tellSilent();
    if (!look_.on() || look_.item() != before) return;
    // The switch was just set while we looked at it: on to the next one.
    if (list_.current() != before) look_.follow(true);
    else if (!done && list_.sectionDone(section)) look_.goHome();
}

// For the log: what this aircraft does not have, after an update of it for instance.
void Checker::tellSilent() {
    const auto &met = list_.met();
    const int silent = int(std::count(met.begin(), met.end(), -2));
    if (silent == told_) return;
    told_ = silent;
    if (!silent) return;
    std::set<std::string> names;
    double v = 0;
    for (size_t i = 0; i < met.size(); ++i) {
        if (met[i] != -2) continue;
        for (const auto &w : list_.profile().items[i].when)
            for (const Side *s : {&w.a, &w.b}) if (!s->name.empty() && !read_(*s, v)) names.insert(s->name);
    }
    std::string all;
    for (const auto &x : names) all += " " + x;
    hangar_.log(std::to_string(silent) + " items cannot check themselves." + (all.empty() ? "" : " This aircraft does not have:" + all));
}

const std::string &Checker::links(int revision) {
    const double now = hangar_.now();
    if (linksOf_ == revision && now - linksMade_ < 0.4) return links_;
    linksMade_ = now;
    linksOf_ = revision;
    links_ = "[";
    const auto &items = list_.profile().items;
    for (size_t i = 0; i < items.size(); ++i) {
        if (items[i].when.empty()) continue;
        links_ += std::string(links_.size() > 1 ? "," : "") + "{\"item\":" + std::to_string(i) + ",\"when\":[" + linkOf(items[i]) + "]}";
    }
    return links_ += "]";
}

std::string Checker::linkOf(const Item &item) const {
    std::string s;
    for (const Condition &w : item.when) {
        double v = 0;
        const bool known = read_(w.a.name.empty() ? w.b : w.a, v) && std::isfinite(v);
        s += std::string(s.empty() ? "" : ",") + "{\"text\":" + ::quoted(w.text) + ",\"now\":" + (known ? withDigits(v, 6) : "null") + "}";
    }
    return s;
}
