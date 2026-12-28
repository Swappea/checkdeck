// Every number the simulator and the aircraft publish, for Finder.
#pragma once
#include "Finder.h"

#include <XPLMDataAccess.h>

class AllDatarefs final : public Numbers {
public:
    size_t list() override;
    void look(std::vector<double> &out) const override;
    std::string name(size_t i) const override;
    void forget() override { slots_ = std::vector<Slot>(); }

private:
    struct Slot { XPLMDataRef ref; int type; size_t first, count; };      // count: more than one for an array
    std::vector<Slot> slots_;
};
