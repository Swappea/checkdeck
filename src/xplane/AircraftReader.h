// Reads the datarefs a checklist asks about.
#pragma once
#include "Checklist.h"
#include "OnlyOne.h"

#include <XPLMDataAccess.h>

#include <map>
#include <string>

class AircraftReader : OnlyOne {
public:
    bool read(const Side &s, double &out);        // false: this aircraft does not have it
    void forget() { refs_.clear(); }               // another aircraft, or another checklist

private:
    struct Ref { XPLMDataRef ref = nullptr; int type = 0; double asked = -1e9, last = 0, checked = -1e9; bool there = false; };
    static bool find(const std::string &name, Ref &r);
    static bool number(const Ref &r, int index, double &out);
    static bool lost(Ref &r, double value);

    std::map<std::string, Ref> refs_;
};
