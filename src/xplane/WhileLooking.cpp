#include "WhileLooking.h"

namespace {
double read(XPLMDataRef r) { return XPLMGetDataRefTypes(r) & xplmType_Int ? XPLMGetDatai(r) : XPLMGetDataf(r); }
void write(XPLMDataRef r, double v) {
    if (XPLMGetDataRefTypes(r) & xplmType_Int) XPLMSetDatai(r, int(v)); else XPLMSetDataf(r, float(v));
}
}

void WhileLooking::set(bool on, const Profile &profile) {
    if (on == on_) return;
    on_ = on;
    if (on) change(profile.looking); else putBack();
}

void WhileLooking::change(const std::vector<Condition> &wanted) {
    for (const auto &c : wanted) {
        XPLMDataRef r = c.a.index < 0 ? XPLMFindDataRef(c.a.name.c_str()) : nullptr;
        if (!r || !XPLMCanWriteDataRef(r)) continue;
        before_.emplace_back(r, read(r));
        write(r, c.b.number);
    }
}

void WhileLooking::putBack() {
    for (auto i = before_.rbegin(); i != before_.rend(); ++i) write(i->first, i->second);
    before_.clear();
}
