#include "RealHangar.h"
#include "Basics.h"

#include <XPLMDataAccess.h>
#include <XPLMPlanes.h>

#include <algorithm>

namespace fs = std::filesystem;

namespace {
template <int size> std::string textOf(const char *dataref) {
    char text[size] = "";
    if (XPLMDataRef r = XPLMFindDataRef(dataref)) XPLMGetDatab(r, text, 0, size - 1);
    return text;
}
}

Aircraft RealHangar::aircraft() const {
    char acf[512] = "", path[1024] = "";
    XPLMGetNthAircraftModel(XPLM_USER_AIRCRAFT, acf, path);
    return {acf, fs::u8path(path).parent_path()};
}

std::string RealHangar::title() const { return textOf<260>("sim/aircraft/view/acf_ui_name"); }

// X-Plane calls this dataref slow: only read it when told of a change.
std::string RealHangar::livery() const {
    std::string s = textOf<1024>("sim/aircraft/view/acf_livery_path");
    std::replace(s.begin(), s.end(), '\\', '/');
    while (!s.empty() && s.back() == '/') s.pop_back();
    return s.substr(s.rfind('/') + 1);
}

fs::path RealHangar::root() const { return fs::u8path(systemPath()); }
fs::path RealHangar::shipped() const { return pluginFolder() / "checklists"; }
double RealHangar::now() const { return clockNow(); }
void RealHangar::log(const std::string &line) const { say(line); }
