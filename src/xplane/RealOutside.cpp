#include "RealOutside.h"
#include "Basics.h"
#include "CloseBox.h"
#include "Files.h"
#include "WindowPlace.h"
#include "PlainWindow.h"

#include <XPLMDataAccess.h>

#include <algorithm>

namespace {
void addMonitor(int i, int l, int t, int r, int b, void *m) { (*static_cast<Monitors *>(m))[i] = {l, t, r, b}; }

// Pixels to one of X-Plane's units: its own size of text, that the pilot chose.
double pixels() {
    const Box all = xplaneBox();
    XPLMDataRef wide = XPLMFindDataRef("sim/graphics/view/window_width");
    const double s = wide && all.r > all.l ? double(XPLMGetDatai(wide)) / (all.r - all.l) : 1;
    return s >= 0.5 && s <= 4 ? s : 1;
}

// A device keeps its size, and X-Plane stretches it to its window. Told how large the window is,
// the page undoes that.
std::string shownSize(int wide, int high) {
    return std::to_string(int(wide / pixels())) + "," + std::to_string(int(high / pixels()));
}

Box outsideBox(XPLMAvionicsID device) {
    Box o{};
    XPLMGetAvionicsGeometryOS(device, &o.l, &o.t, &o.r, &o.b);
    return o;
}
bool minimised(const Box &o) { return o.l <= -30000 || o.r - o.l < kLeastOutside || o.t - o.b < kLeastOutside; }
}

bool RealOutside::shown() const { return device_ && XPLMIsAvionicsPopupVisible(device_); }
bool RealOutside::movedIn() const { return device_ && !XPLMIsAvionicsPoppedOut(device_); }

bool RealOutside::make() {
    Monitors all, xplanes;
    XPLMGetAllMonitorBoundsOS(addMonitor, &all);
    XPLMGetAllMonitorBoundsGlobal(addMonitor, &xplanes);
    const Box o = placeOutside(settings_, all, xplanes, pixels());
    left_ = o.l;
    top_ = o.t;
    wide_ = o.r - o.l;
    high_ = o.t - o.b;
    if (device_ && madeWide_ == wide_ && madeHigh_ == high_) { tellSize(); return true; }
    if (device_) XPLMDestroyAvionics(device_);
    XPLMCreateAvionics_t p{};
    p.structSize = sizeof(p);
    p.screenWidth = p.bezelWidth = madeWide_ = wide_;       // as many pixels as its window, or its text would not be sharp
    p.screenHeight = p.bezelHeight = madeHigh_ = high_;
    p.drawOnDemand = 1;               // 0 crashed X-Plane 12.4.4 with the avionics off
    p.brightnessCallback = [](float, float, float, void *) { return 1.0f; };
    p.deviceID = "checkdeck_window";
    p.deviceName = "CheckDeck";
    p.contentType = xplm_WindowContentTypeBrowser;
    device_ = XPLMCreateAvionicsEx(&p);
    if (!device_) { say("X-Plane could not open the window outside"); return false; }
    tell("");
    return true;
}

void RealOutside::tell(const std::string &more) {
    if (!device_) return;
    std::string address = address_() + more;
    std::replace(address.begin(), address.end(), '&', ',');
    XPLMAvionicsSetURL(device_, (fileUrl(pageFolder() / "outside.html") + "?" + shownSize(wide_, high_) + "," + address).c_str());
}
void RealOutside::tellSize() { XPLMAvionicsInjectScript(device_, ("fit(" + shownSize(wide_, high_) + ")").c_str()); }

void RealOutside::show() {
    XPLMSetAvionicsPopupVisible(device_, 1);
    XPLMPopOutAvionics(device_);
    XPLMSetAvionicsGeometryOS(device_, left_, top_, left_ + wide_, top_ - high_);
}
void RealOutside::hide() {
    letCloseBox();
    if (device_) XPLMSetAvionicsPopupVisible(device_, 0);
}
void RealOutside::end() {
    letCloseBox();
    if (device_) XPLMDestroyAvionics(device_);
    device_ = nullptr;
}

bool RealOutside::closeAsked() {
    if (shown()) catchCloseBox();
    return closeBoxPressed();
}

void RealOutside::fit() {
    if (!shown()) return;
    const Box o = outsideBox(device_);
    if (minimised(o) || (o.r - o.l == wide_ && o.t - o.b == high_)) return;
    wide_ = o.r - o.l;
    high_ = o.t - o.b;
    tellSize();
}

void RealOutside::remember() {
    if (!shown() || movedIn()) return;
    const Box o = outsideBox(device_);
    if (minimised(o)) return;
    settings_.outLeft = o.l;
    settings_.outTop = o.t;
    settings_.outRight = o.r;
    settings_.outBottom = o.b;
}

void RealOutside::takeKeys() { XPLMTakeAvionicsKeyboardFocus(device_); }
bool RealOutside::hasKeys() const { return shown() && XPLMHasAvionicsKeyboardFocus(device_); }
