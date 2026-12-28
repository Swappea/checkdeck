#include "AllDatarefs.h"
#include "Link.h"

#include <algorithm>
#include <iterator>

namespace {
constexpr int kMostOfOne = 64;             // of a long array only so many

int oneType(int types) {
    for (int t : {xplmType_Double, xplmType_Float, xplmType_Int, xplmType_FloatArray, xplmType_IntArray}) if (types & t) return t;
    return 0;
}
int length(XPLMDataRef r, int type) {
    if (type == xplmType_FloatArray) return std::min(XPLMGetDatavf(r, nullptr, 0, 0), kMostOfOne);
    if (type == xplmType_IntArray) return std::min(XPLMGetDatavi(r, nullptr, 0, 0), kMostOfOne);
    return 1;
}
}

size_t AllDatarefs::list() {
    slots_.clear();
    std::vector<XPLMDataRef> all(size_t(std::max(0, XPLMCountDataRefs())));
    if (!all.empty()) XPLMGetDataRefsByIndex(0, int(all.size()), all.data());
    size_t n = 0;
    for (XPLMDataRef r : all) {
        XPLMDataRefInfo_t info{};
        info.structSize = sizeof info;
        XPLMGetDataRefInfo(r, &info);
        if (!info.name || !worthWatching(info.name)) continue;
        const int type = oneType(info.type);
        const int count = type ? length(r, type) : 0;
        if (count < 1) continue;
        slots_.push_back({r, type, n, size_t(count)});
        n += size_t(count);
    }
    return n;
}

void AllDatarefs::look(std::vector<double> &out) const {
    std::vector<int> i;
    std::vector<float> f;
    for (const auto &s : slots_) {
        if (!XPLMIsDataRefGood(s.ref)) continue;
        double *to = &out[s.first];
        if (s.type == xplmType_Double) *to = XPLMGetDatad(s.ref);
        else if (s.type == xplmType_Float) *to = XPLMGetDataf(s.ref);
        else if (s.type == xplmType_Int) *to = XPLMGetDatai(s.ref);
        else if (s.type == xplmType_FloatArray) { f.assign(s.count, 0); XPLMGetDatavf(s.ref, f.data(), 0, int(s.count)); std::copy(f.begin(), f.end(), to); }
        else { i.assign(s.count, 0); XPLMGetDatavi(s.ref, i.data(), 0, int(s.count)); std::copy(i.begin(), i.end(), to); }
    }
}

std::string AllDatarefs::name(size_t i) const {
    const auto after = std::upper_bound(slots_.begin(), slots_.end(), i, [](size_t n, const Slot &s) { return n < s.first; });
    if (after == slots_.begin()) return "";
    const Slot &s = *std::prev(after);
    XPLMDataRefInfo_t info{};
    info.structSize = sizeof info;
    XPLMGetDataRefInfo(s.ref, &info);
    const std::string n = info.name ? info.name : "";
    return s.type == xplmType_FloatArray || s.type == xplmType_IntArray ? n + "[" + std::to_string(i - s.first) + "]" : n;
}
