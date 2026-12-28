#include "AircraftReader.h"
#include "Basics.h"

#include <XPLMPlugin.h>

#include <algorithm>

namespace {
bool answered(XPLMDataRef r) {             // by a plugin that is there and turned on
    XPLMDataRefInfo_t info{};
    info.structSize = sizeof info;
    if (!XPLMIsDataRefGood(r)) return false;
    XPLMGetDataRefInfo(r, &info);
    return info.owner <= XPLM_PLUGIN_XPLANE || XPLMIsPluginEnabled(info.owner);
}
}

// When the plugin behind a dataref goes away, X-Plane gives 0 for it from then on, and
// "Generator OFF" would tick itself. Asking is slow, so only at a new 0, and then now and then.
bool AircraftReader::lost(Ref &r, double value) {
    const double now = clockNow();
    if (value == 0 && (r.last != 0 || now - r.checked > 2)) { r.there = answered(r.ref); r.checked = now; }
    else if (value != 0) r.there = true;
    r.last = value;
    return !r.there;
}

bool AircraftReader::find(const std::string &name, Ref &r) {
    const double now = clockNow();         // an aircraft may publish its own a little late
    if (now - r.asked < 5) return false;
    r.asked = now;
    r.ref = XPLMFindDataRef(name.c_str());
    if (r.ref) r.type = XPLMGetDataRefTypes(r.ref);
    return r.ref;
}

bool AircraftReader::number(const Ref &r, int index, double &out) {
    // An array without [0] behind it means its first, as in Xchecklist.
    if (index >= 0 || !(r.type & (xplmType_Double | xplmType_Float | xplmType_Int))) {
        const int at = std::max(0, index);
        float f = 0;
        int i = 0;
        if (r.type & xplmType_FloatArray) { if (XPLMGetDatavf(r.ref, &f, at, 1) != 1) return false; out = f; return true; }
        if (r.type & xplmType_IntArray) { if (XPLMGetDatavi(r.ref, &i, at, 1) != 1) return false; out = i; return true; }
        return false;
    }
    if (r.type & xplmType_Double) out = XPLMGetDatad(r.ref);
    else if (r.type & xplmType_Float) out = XPLMGetDataf(r.ref);
    else out = XPLMGetDatai(r.ref);
    return true;
}

bool AircraftReader::read(const Side &s, double &out) {
    Ref &r = refs_[s.name];
    if (!r.ref && !find(s.name, r)) return false;
    return number(r, s.index, out) && !lost(r, out);
}
