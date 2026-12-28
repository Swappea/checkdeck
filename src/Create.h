// A new checklist's text: from nothing, from the one that is open, or from one for Xchecklist.
// No X-Plane in here.
#pragma once
#include "Hangar.h"
#include "Import.h"

struct Profile;

struct Order {
    bool besideAircraft = false;       // in the aircraft's folder; else in the pilot's own, where an update of the aircraft leaves it alone
    std::string from = "empty";        // "empty", "copy", or the place of a checklist for Xchecklist, below X-Plane's folder
    std::string name;                  // empty: the aircraft's
    bool forLivery = false;            // only this livery gets it
};
// The lines of a "create" of the page: "aircraft" or "checkdeck", and from what; its name; "livery".
Order readOrder(const std::string &first, const std::string &rest);

std::string nameFor(const Order &order, const Hangar &hangar);         // fit to be written into the file
// Both false, with what is wrong in "error", when that leaves no checklist.
bool copyText(const std::string &file, const Profile &profile, const std::string &name, const std::string &acf, std::string &text, std::string &error);
bool importText(const Hangar &hangar, const std::string &from, const std::string &name, Imported &out, std::string &error);
