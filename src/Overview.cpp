#include "Overview.h"
#include "AircraftFolder.h"
#include "Files.h"
#include "Livery.h"

#include <algorithm>

namespace fs = std::filesystem;

namespace {
const char *yesNo(bool b) { return b ? "true" : "false"; }
const char *comma(const std::string &list) { return list.size() > 1 ? "," : ""; }
}

const std::string &Overview::livery(const std::string &name) {
    if (liveryOf_ == name) return livery_;
    const Aircraft a = hangar_.aircraft();
    const fs::path picture = pictureOf(a.folder, aircraftIn(a), name);
    livery_ = "{\"name\":" + ::quoted(name) + ",\"picture\":" + ::quoted(picture.empty() ? "" : shelf_.shortPath(picture)) +
        ",\"liveries\":" + std::to_string(liveriesIn(a.folder).size()) + "}";
    liveryOf_ = name;
    return livery_;
}

void Overview::listLiveries(const Aircraft &a, const std::set<std::string> &usable, std::map<std::string, int> &counts) {
    const auto acfs = aircraftIn(a);
    auto names = a.acf.empty() ? std::vector<std::string>() : liveriesIn(a.folder);
    if (!names.empty()) names.insert(names.begin(), "");
    liveries_ = "[";
    for (const auto &n : names) {
        const std::string file = linkOf(settings_.links, acfs, n, usable);
        if (!file.empty()) ++counts[file];
        const fs::path picture = pictureOf(a.folder, acfs, n);
        liveries_ += comma(liveries_) + ("{\"name\":" + ::quoted(n)) + ",\"picture\":" + ::quoted(picture.empty() ? "" : shelf_.shortPath(picture)) +
            ",\"file\":" + ::quoted(file) + ",\"near\":" + yesNo(alike_.count(n)) + "}";
    }
    liveries_ += "]";
}

void Overview::list(const Now &now, const fs::path &open) {
    const Aircraft a = hangar_.aircraft();
    others_ = "[";
    for (const auto &f : xchecklists(a)) others_ += comma(others_) + ::quoted(shelf_.shortPath(f));
    others_ += "]";
    std::error_code ec;
    std::map<std::string, std::string> found;          // by their files, so that none moves when another gets picked
    std::set<std::string> usable;
    if (!a.acf.empty()) for (const auto &place : shelf_.placesFor(a, now)) {
        if (!fs::is_regular_file(place.file, ec)) continue;
        Profile p;
        std::string error;
        if (!shelf_.fits(place, a, p, error)) continue;
        const std::string f = shelf_.shortPath(place.file);
        usable.insert(f);
        found[f] = "{\"name\":" + ::quoted(p.name) + ",\"file\":" + ::quoted(f) + ",\"items\":" + std::to_string(p.items.size()) +
            ",\"error\":" + ::quoted(error) + ",\"used\":" + yesNo(place.file == open);
    }
    const std::string aircrafts = a.acf.empty() ? "" : shelf_.shortPath(shelf_.findForAircraft().file);
    std::map<std::string, int> counts;
    listLiveries(a, usable, counts);
    files_ = "[";
    for (const auto &f : found) files_ += comma(files_) + f.second + ",\"liveries\":" + std::to_string(counts[f.first]) + ",\"aircrafts\":" + yesNo(f.first == aircrafts) + "}";
    files_ += "]";
}

void Overview::markAlike(const Now &now, const std::string &file) {
    const Aircraft a = hangar_.aircraft();
    const auto acfs = aircraftIn(a);
    const auto usable = shelf_.usable(now);
    const auto all = liveriesIn(a.folder);
    Profile p;
    std::string error;
    std::vector<std::string> these;
    if (usable.count(file) && parseProfile(slurp(hangar_.root() / fs::u8path(file)), p, error)) these.push_back(p.name);
    for (const auto &n : all) if (linkOf(settings_.links, acfs, n, usable) == file) these.push_back(n);
    alike_ = alike(these, all);
}
