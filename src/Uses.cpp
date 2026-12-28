#include "Uses.h"
#include "AircraftFolder.h"

#include <algorithm>
#include <sstream>

void Uses::settle() {
    const std::string acf = hangar_.aircraft().acf;
    if (settings_.used.count(acf)) return;
    if (const Found f = shelf_.findForAircraft(); !f.file.empty()) settings_.used[acf] = shelf_.shortPath(f.file);
}

void Uses::change(const Now &now, const std::function<void(const std::vector<std::string> &, const Usable &)> &how) {
    Before before{settings_.links, settings_.used};
    settle();
    how(aircraftIn(hangar_.aircraft()), shelf_.usable(now));
    if (settings_.links == before.links && settings_.used == before.used) return;
    before_.push_back(std::move(before));
    if (before_.size() > 100) before_.erase(before_.begin());
    hangar_.saveSettings();
}

bool Uses::hasOwn(const Now &now, const Usable &usable) const {
    return !linkOf(settings_.links, aircraftIn(hangar_.aircraft()), now.livery, usable).empty();
}

void Uses::useForLivery(const Now &now, const std::string &file) {
    change(now, [&](const std::vector<std::string> &acfs, const Usable &usable) { ::link(settings_.links, acfs, now.livery, file, usable); });
}

void Uses::useForAircraft(const std::string &file) {
    settings_.used[hangar_.aircraft().acf] = file;
    forget();
    hangar_.saveSettings();
}

void Uses::useForOthers(const Now &now, const std::string &file) {
    change(now, [&](const std::vector<std::string> &, const Usable &) { settings_.used[hangar_.aircraft().acf] = file; });
}

void Uses::link(const Now &now, const std::string &file, const std::string &names, bool on) {
    change(now, [&, file = file](const std::vector<std::string> &acfs, const Usable &usable) {      // a copy: it may come out of the links that change here
        const auto all = liveriesIn(hangar_.aircraft().folder);
        std::istringstream in(names);
        for (std::string n; std::getline(in, n);) {
            if (n.empty() || n[0] != '=') continue;
            n.erase(0, 1);
            if (!n.empty() && std::find(all.begin(), all.end(), n) == all.end()) continue;      // only what is there goes into the settings
            if (on || linkOf(settings_.links, acfs, n, usable) == file) ::link(settings_.links, acfs, n, on ? file : "", usable);
        }
    });
}

bool Uses::takeBack() {
    if (before_.empty()) return false;
    settings_.links = std::move(before_.back().links);
    settings_.used = std::move(before_.back().used);
    before_.pop_back();
    hangar_.saveSettings();
    return true;
}

void Uses::moved(const std::string &from, const std::string &to, bool aircrafts) {
    const Aircraft a = hangar_.aircraft();
    const auto acfs = aircraftIn(a);
    for (auto &l : settings_.links)
        if (l.second == from && std::find(acfs.begin(), acfs.end(), l.first.first) != acfs.end()) l.second = to;
    if (aircrafts || settings_.links.empty()) settings_.used[a.acf] = to;
    forget();
    hangar_.saveSettings();
}

void Uses::forgetAircrafts() {
    settings_.used.erase(hangar_.aircraft().acf);
    hangar_.saveSettings();
}
