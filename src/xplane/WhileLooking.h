// What a checklist wants different while we look (the yoke out of the way), and as it was after.
#pragma once
#include "Checklist.h"
#include "OnlyOne.h"

#include <XPLMDataAccess.h>

#include <utility>
#include <vector>

class WhileLooking : OnlyOne {
public:
    void set(bool on, const Profile &profile);

private:
    void change(const std::vector<Condition> &wanted);
    void putBack();

    bool on_ = false;
    std::vector<std::pair<XPLMDataRef, double>> before_;
};
