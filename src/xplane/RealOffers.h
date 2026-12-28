// Our datarefs in X-Plane.
#pragma once
#include "Offers.h"

#include <XPLMDataAccess.h>

#include <deque>

class RealOffers final : public Offers {
public:
    void number(const std::string &name, Get get, Set set) override;
    void numbers(const std::string &name, List get) override;
    void text(const std::string &name, Text get) override;
    void written(const std::string &name, Take take) override;
    void tellTools() const;           // DataRefTool and DataRefEditor list a plugin's datarefs when told their names
    void end();

private:
    struct Number { Get get; Set set; };
    std::deque<Number> numbers_;      // X-Plane keeps the addresses of all these
    std::deque<List> lists_;
    std::deque<Text> texts_;
    std::deque<Take> takes_;
    std::vector<XPLMDataRef> refs_;
};
