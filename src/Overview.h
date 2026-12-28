// What there is, for the page that lists it, as JSON: the checklists for this aircraft, those for
// Xchecklist that can be made into one, and the liveries. No X-Plane in here.
#pragma once
#include "Shelf.h"

#include <map>
#include <optional>
#include <set>
#include <string>

class Overview : OnlyOne {
public:
    Overview(const Hangar &hangar, const Shelf &shelf, const Settings &settings) : hangar_(hangar), shelf_(shelf), settings_(settings) {}

    void list(const Now &now, const std::filesystem::path &open);      // look again: files come and go while X-Plane runs
    // The liveries with a name like those that use this checklist. They stay as they are until the
    // next time: rows must not move under the pilot's finger.
    void markAlike(const Now &now, const std::string &file);
    void forgetAlike() { alike_.clear(); }

    const std::string &files() const { return files_; }
    const std::string &others() const { return others_; }
    const std::string &liveries() const { return liveries_; }
    const std::string &livery(const std::string &name);                // what the main view says about it
    void liveryChanged() { liveryOf_.reset(); }

private:
    void listLiveries(const Aircraft &a, const std::set<std::string> &usable, std::map<std::string, int> &counts);

    const Hangar &hangar_;
    const Shelf &shelf_;
    const Settings &settings_;

    std::string files_ = "[]", others_ = "[]", liveries_ = "[]", livery_;
    std::optional<std::string> liveryOf_;      // which one livery_ is about
    std::set<std::string> alike_;
};
