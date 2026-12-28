#include "Ring.h"
#include "Basics.h"
#include "PlainWindow.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace {
void drawCircle(double x, double y, double radius, uint32_t colour) {
    std::array<XPLMVertex_t, 64> v;
    for (size_t i = 0; i < v.size(); ++i) {
        const double q = double(i) * 6.283185307 / double(v.size());
        v[i].x = float(x + radius * std::cos(q));
        v[i].y = float(y + radius * std::sin(q));
    }
    XPLMLineLoopWithWidth(XPLMMakeColor(0, 0, 0, 0.45f), 9, v.data(), int(v.size()));
    XPLMLineLoopWithWidth(colour, 5, v.data(), int(v.size()));
}
}

void RingWindow::show(bool want) {
    if (!want) { destroy(window_); return; }
    if (window_) return;
    XPLMCreateWindow_t p = overCockpit([](XPLMWindowID w, void *me) {
        safely("drawing the ring", [&] { static_cast<const RingWindow *>(me)->draw(w); });
    }, this);
    window_ = XPLMCreateWindowEx(&p);
}

void RingWindow::draw(XPLMWindowID w) const {
    if (!look_.onScreen() || !cockpit_.inside()) return;
    const Box all = boxOf(w);
    const double width = all.r - all.l, height = all.t - all.b;
    const size_t n = size_t(look_.item());
    const Item &item = list_.profile().items[n];
    const Pose head = cockpit_.pose();
    const uint32_t colour = list_.met()[n] == 1 ? XPLMMakeColor(0.27f, 0.77f, 0.42f, 1) : XPLMMakeColor(1.0f, 0.635f, 0.12f, 1);
    const double closing = 1 + 1.6 * (1 - look_.arriving());        // it closes in on the control
    for (const auto &at : item.at) {
        double x, y, scale;
        if (!project(head, at, width, height, x, y, scale)) continue;
        const double radius = std::max((item.ring > 0 ? item.ring : kRings[0]) * scale, height * 0.022) * closing;
        drawCircle(all.l + x, all.b + y, radius, colour);
    }
    banner_.draw(all, float(height * 0.07), item.text + (item.action.empty() ? "" : ":  " + item.action), item.panel, colour);
}

void RingInVr::drop() {
    for (auto r : rings_) XPLMDestroyInstance(r);
    rings_.clear();
    of_ = -1;
}

void RingInVr::unload() {
    if (object_) XPLMUnloadObject(object_);
    object_ = nullptr;
}

bool RingInVr::load() {
    if (!tried_) {
        tried_ = true;
        object_ = XPLMLoadObject((pluginFolder() / "ring" / "ring.obj").u8string().c_str());
        if (!object_) say("could not load the ring for VR");
    }
    return object_ != nullptr;
}

void RingInVr::make(const Item &item) {
    static const char *names[] = {"checkdeck/ring_shape", nullptr};
    const XPLMInstanceObject_t one = {object_, 0, 0, 0, 0, 0, 0};
    XPLMCreateInstance_t p{};
    p.structSize = sizeof(p);
    p.objects = &one;
    p.objectCount = 1;
    p.datarefs = names;
    p.coordinateSpace = xplm_CoordSpace_AircraftInterior;
    for (size_t i = 0; i < item.at.size(); ++i) if (XPLMInstanceRef r = XPLMCreateInstanceEx(&p)) rings_.push_back(r);
    of_ = look_.item();
}

void RingInVr::show() {
    const bool want = look_.inVr() && cockpit_.inside();
    if (!want || of_ != look_.item()) drop();
    if (!want || !load()) return;
    const size_t n = size_t(look_.item());
    const Item &item = list_.profile().items[n];
    if (rings_.empty()) make(item);
    const Pose head = cockpit_.pose();
    const double radius = item.ring > 0 ? item.ring : kRings[0];
    const auto shape = float(ringShape(radius, list_.met()[n] == 1));
    for (size_t i = 0; i < rings_.size() && i < item.at.size(); ++i) {
        const Pose at = ringAt(item.at[i], {head.x, head.y, head.z}, radius);
        const XPLMDrawInfo_t d = {sizeof(d), float(at.x), float(at.y), float(at.z), float(at.the), float(at.psi), 0};
        XPLMInstanceSetPosition(rings_[i], &d, &shape);
    }
}
