#include "Create.h"
#include "AircraftFolder.h"
#include "Edit.h"
#include "Files.h"

#include <algorithm>

namespace fs = std::filesystem;

Order readOrder(const std::string &first, const std::string &rest) {
    Order o;
    const auto space = first.find(' ');
    o.besideAircraft = first.substr(0, space) == "aircraft";
    if (space != std::string::npos) o.from = first.substr(space + 1);
    const auto line = rest.find('\n');
    o.name = rest.substr(0, line);
    o.forLivery = line != std::string::npos && rest.substr(line + 1) == "livery";
    return o;
}

std::string nameFor(const Order &order, const Hangar &hangar) {
    std::string name = order.name.empty() ? hangar.title() : order.name;
    if (name.empty()) name = fs::u8path(hangar.aircraft().acf).stem().u8string();
    for (char &c : name) if ((unsigned char)c < 0x20) c = ' ';
    return name;
}

bool copyText(const std::string &file, const Profile &profile, const std::string &name, const std::string &acf, std::string &text, std::string &error) {
    std::string names;
    for (const auto &a : profile.aircraft) names += a + ", ";
    if (profile.aircraft.empty() || !isFor(profile, acf)) names += acf + ", ";
    Edited e;
    if (!edit(file, "about\nname: " + name + "\naircraft: " + names.substr(0, names.size() - 2), e, error)) return false;
    text = e.text;
    return true;
}

bool importText(const Hangar &hangar, const std::string &from, const std::string &name, Imported &out, std::string &error) {
    const Aircraft a = hangar.aircraft();
    const auto there = xchecklists(a);         // one of these, not any file on the disk
    const auto it = std::find_if(there.begin(), there.end(), [&](const fs::path &f) { return shortPath(hangar.root(), f) == from; });
    if (it == there.end()) { error = "That Xchecklist file is not there any more."; return false; }
    return importXchecklist(slurp(*it), name, a.acf, out, error);
}
