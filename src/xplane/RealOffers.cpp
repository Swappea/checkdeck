#include "RealOffers.h"
#include "Basics.h"

#include <XPLMPlugin.h>

#include <algorithm>
#include <utility>

namespace {
// As X-Plane wants it: without a place to put them it asks how many there are.
template <class All, class One> int part(const All &all, One *out, int offset, int max) {
    const int size = int(all.size());
    if (!out) return size;
    if (offset < 0 || offset >= size || max <= 0) return 0;
    const int n = std::min(max, size - offset);
    std::copy_n(all.data() + offset, n, out);
    return n;
}
}

void RealOffers::number(const std::string &name, Get get, Set set) {
    numbers_.push_back({std::move(get), std::move(set)});
    Number *n = &numbers_.back();
    refs_.push_back(XPLMRegisterDataAccessor(name.c_str(), xplmType_Int, n->set != nullptr,
        [](void *r) { return static_cast<Number *>(r)->get(); },
        [](void *r, int v) { const Number *x = static_cast<Number *>(r); if (x->set) safely("a dataref", [&] { x->set(v); }); },
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, n, n));
}

void RealOffers::numbers(const std::string &name, List get) {
    lists_.push_back(std::move(get));
    refs_.push_back(XPLMRegisterDataAccessor(name.c_str(), xplmType_IntArray, 0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        [](void *r, int *out, int at, int max) { return part((*static_cast<List *>(r))(), out, at, max); },
        nullptr, nullptr, nullptr, nullptr, nullptr, &lists_.back(), nullptr));
}

void RealOffers::text(const std::string &name, Text get) {
    texts_.push_back(std::move(get));
    refs_.push_back(XPLMRegisterDataAccessor(name.c_str(), xplmType_Data, 0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        [](void *r, void *out, int at, int max) {
            int n = 0;
            safely("a dataref", [&] { n = part((*static_cast<Text *>(r))(), static_cast<char *>(out), at, max); });
            return n;
        }, nullptr, &texts_.back(), nullptr));
}

void RealOffers::written(const std::string &name, Take take) {
    takes_.push_back(std::move(take));
    refs_.push_back(XPLMRegisterDataAccessor(name.c_str(), xplmType_Data, 1, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        [](void *, void *, int, int) { return 0; },
        [](void *r, void *in, int at, int n) { safely("a change", [&] { (*static_cast<Take *>(r))(static_cast<const char *>(in), at, n); }); },
        nullptr, &takes_.back()));
}

void RealOffers::tellTools() const {
    for (const char *tool : {"com.leecbaker.datareftool", "xplanesdk.examples.DataRefEditor"}) {
        const XPLMPluginID id = XPLMFindPluginBySignature(tool);
        if (id == XPLM_NO_PLUGIN_ID) continue;
        for (XPLMDataRef r : refs_) {
            XPLMDataRefInfo_t info{};
            info.structSize = sizeof info;
            XPLMGetDataRefInfo(r, &info);
            if (info.name) XPLMSendMessageToPlugin(id, 0x01000000, const_cast<char *>(info.name));
        }
    }
}

void RealOffers::end() {
    for (auto r : refs_) XPLMUnregisterDataAccessor(r);
    refs_.clear();
    numbers_.clear();
    lists_.clear();
    texts_.clear();
    takes_.clear();
}
