// The checklists there are for the aircraft, and which of them counts. No X-Plane in here.
#pragma once
#include "Checklist.h"
#include "Hangar.h"
#include "Settings.h"

#include <set>
#include <string>
#include <vector>

// What counts before everything else: the livery, and the checklist that stays although this
// livery has another, because of the ticks in it.
struct Now { std::string livery, kept; };

struct Place { std::filesystem::path file; bool mustName = true; };       // mustName: it counts only if it names the aircraft

struct Found { std::filesystem::path file; std::string text, note; Profile profile; };      // no file: the note says why

class Shelf : OnlyOne {
public:
    Shelf(const Hangar &hangar, const Settings &settings) : hangar_(hangar), settings_(settings) {}

    Found findFor(const Now &now) const { return find(&now); }
    Found findForAircraft() const { return find(nullptr); }        // whatever its liveries have
    std::vector<Place> placesFor(const Aircraft &a, const Now &now) const { return places(a, &now); }      // in the order they count
    // A file in one of those places can be another aircraft's. One with a mistake counts where the pilot chose it.
    bool fits(const Place &place, const Aircraft &a, Profile &p, std::string &error) const;
    std::set<std::string> usable(const Now &now) const;            // those that fit, as shortPath gives them

    std::filesystem::path ownFolder() const { return hangar_.root() / "Output" / "CheckDeck"; }      // the pilot's own, where neither an update of the aircraft nor one of CheckDeck comes
    std::string shortPath(const std::filesystem::path &p) const;   // below X-Plane's folder

private:
    Found find(const Now *now) const;
    std::vector<Place> places(const Aircraft &a, const Now *now) const;
    std::vector<Place> inAircraftFolder(const Aircraft &a) const;
    std::vector<Place> inOurFolders(const Aircraft &a) const;

    const Hangar &hangar_;
    const Settings &settings_;
};
