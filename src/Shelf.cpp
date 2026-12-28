#include "Shelf.h"
#include "AircraftFolder.h"
#include "Files.h"

#include <algorithm>

namespace fs = std::filesystem;

namespace {

std::string stemOf(const Aircraft &a) { return fs::u8path(a.acf).stem().u8string(); }

void addOthers(std::vector<Place> &to, const fs::path &folder, const char *with) {
    std::error_code ec;
    std::vector<fs::path> rest;
    for (fs::directory_iterator i(folder, ec), end; !ec && i != end; i.increment(ec))
        if (i->path().extension() == ".txt" && nameOf(i->path()).find(with) != std::string::npos &&
            std::none_of(to.begin(), to.end(), [&](const Place &p) { return p.file == i->path(); })) rest.push_back(i->path());
    std::sort(rest.begin(), rest.end());
    for (const auto &f : rest) to.push_back({f, true});
}

} // namespace

std::string Shelf::shortPath(const fs::path &p) const { return ::shortPath(hangar_.root(), p); }

// my_checkdeck.txt for my.acf (a folder can hold several aircraft), checkdeck.txt, then any
// other with "checkdeck" in its name that names my.acf.
std::vector<Place> Shelf::inAircraftFolder(const Aircraft &a) const {
    std::vector<Place> all = {{a.folder / fs::u8path(stemOf(a) + "_checkdeck.txt"), false}, {a.folder / "checkdeck.txt", false}};
    addOthers(all, a.folder, "checkdeck");
    return all;
}

// my.txt, then any file that names my.acf, in the pilot's own folder and then in the plugin's.
std::vector<Place> Shelf::inOurFolders(const Aircraft &a) const {
    std::vector<Place> all;
    for (const auto &folder : {ownFolder(), hangar_.shipped()}) {
        all.push_back({folder / fs::u8path(stemOf(a) + ".txt"), false});
        addOthers(all, folder, "");
    }
    return all;
}

// In the order they count. First the one with ticks in it that the livery may not take away,
// the livery's own, and the one the pilot picked for the aircraft; then the folders.
std::vector<Place> Shelf::places(const Aircraft &a, const Now *now) const {
    std::vector<Place> all = inAircraftFolder(a), ours = inOurFolders(a);
    if (!settings_.aircraftFolderFirst) all.swap(ours);
    all.insert(all.end(), ours.begin(), ours.end());
    std::vector<std::string> wishes;
    if (now) wishes.push_back(now->kept);
    std::set<std::string> theirs;              // made for some liveries: the others only get one of these when there is nothing else
    if (!settings_.links.empty()) {
        const auto acfs = aircraftIn(a);
        for (const auto &acf : acfs) if (now) if (const auto l = settings_.links.find({acf, now->livery}); l != settings_.links.end()) wishes.push_back(l->second);
        for (const auto &l : settings_.links) if (std::find(acfs.begin(), acfs.end(), l.first.first) != acfs.end()) theirs.insert(l.second);
    }
    if (const auto used = settings_.used.find(a.acf); used != settings_.used.end()) wishes.push_back(used->second);
    std::stable_partition(all.begin(), all.end(), [&](const Place &i) { return !theirs.count(shortPath(i.file)); });
    for (auto w = wishes.rbegin(); w != wishes.rend(); ++w) {
        const auto wished = std::find_if(all.begin(), all.end(), [&](const Place &i) { return shortPath(i.file) == *w; });
        if (wished == all.end()) continue;
        wished->mustName = false;              // the pilot said it is for this one, so a mistake in it gets told
        std::rotate(all.begin(), wished, wished + 1);
    }
    return all;
}

bool Shelf::fits(const Place &place, const Aircraft &a, Profile &p, std::string &error) const {
    return parseProfile(slurp(place.file), p, error) ? isFor(p, a.acf) && !(place.mustName && p.aircraft.empty()) : !place.mustName;
}

std::set<std::string> Shelf::usable(const Now &now) const {
    const Aircraft a = hangar_.aircraft();
    std::set<std::string> all;
    std::error_code ec;
    if (!a.acf.empty()) for (const auto &place : places(a, &now)) {
        Profile p;
        std::string error;
        if (fs::is_regular_file(place.file, ec) && fits(place, a, p, error)) all.insert(shortPath(place.file));
    }
    return all;
}

Found Shelf::find(const Now *now) const {
    const Aircraft a = hangar_.aircraft();
    Found f;
    f.note = a.acf.empty() ? "No aircraft yet" : "No checklist for " + a.acf;
    std::error_code ec;
    if (!a.acf.empty()) for (const auto &place : places(a, now)) {
        if (!fs::is_regular_file(place.file, ec)) continue;
        Profile p;
        std::string error;
        std::string text = slurp(place.file);
        if (!parseProfile(text, p, error)) {
            hangar_.log(shortPath(place.file) + ", " + error);
            if (place.mustName) continue;      // some other aircraft's file, as far as we can tell
            f.note = shortPath(place.file) + ", " + error;   // yours, with a mistake in it: say so, do not hide it
            break;
        }
        if (!isFor(p, a.acf) || (place.mustName && p.aircraft.empty())) continue;
        f.file = place.file;
        f.text = std::move(text);
        f.note.clear();
        f.profile = std::move(p);
        break;
    }
    return f;
}
