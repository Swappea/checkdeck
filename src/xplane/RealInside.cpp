#include "RealInside.h"
#include "Basics.h"
#include "Files.h"
#include "PlainWindow.h"

#include <XPLMUtilities.h>

namespace {
void typeIntoPage(XPLMWindowID w, char typed, XPLMKeyFlags flags, char, void *, int losing) {
    if (losing || !(flags & xplm_DownFlag)) return;       // the page types it, if the browser did not
    XPLMWindowInjectScript(w, ("window.typed&&typed(" + std::to_string(int((unsigned char)typed)) + ")").c_str());
}
void notLoaded(XPLMWindowID, const char *url, const char *e, void *) {
    const std::string from = url ? url : "";
    say("the page did not load: " + from.substr(0, from.find('?')) + " " + (e ? e : ""));       // not the key
}
}

bool RealInside::shown() const { return window_ && XPLMGetWindowIsVisible(window_); }
bool RealInside::inVr() const { return window_ && XPLMWindowIsInVR(window_); }
bool RealInside::movedOut() const { return window_ && XPLMWindowIsPoppedOut(window_); }
bool RealInside::ours() const { return shown() && !inVr() && !movedOut(); }
bool RealInside::movable() const { return shown() && own_ && !movedOut(); }

std::optional<Box> RealInside::box() const {
    if (!ours()) return std::nullopt;
    return boxOf(window_);
}

void RealInside::open(bool ownFrame, bool headset) {
    if (window_) { XPLMSetWindowIsVisible(window_, 1); return; }
    const Box all = xplaneBox();
    const Box o = moved(place_.open(settings_, all.r - all.l, all.t - all.b), all.l, all.b);
    XPLMCreateWindow_t p = plainWindow();
    p.left = o.l;
    p.top = o.t;
    p.right = o.r;
    p.bottom = o.b;
    p.visible = 1;
    p.decorateAsFloatingWindow = ownFrame ? xplm_WindowDecorationSelfDecorated : xplm_WindowDecorationRoundRectangle;
    p.layer = xplm_WindowLayerFloatingWindows;
    p.contentType = xplm_WindowContentTypeBrowser;
    p.handleKeyFunc = typeIntoPage;
    p.browserLoadErrorFunc = notLoaded;
    window_ = XPLMCreateWindowEx(&p);
    own_ = ownFrame;
    headset_ = headset;
    if (window_) dress(); else say("X-Plane could not open the checklist window");
}

void RealInside::dress() {
    XPLMSetWindowTitle(window_, "CheckDeck");
    XPLMSetWindowResizingLimits(window_, kLeastWide, kLeastHigh, kMostWide, kMostHigh);
    // The page says itself when it is dragged. Once, X-Plane made a page without this function;
    // such a page writes checkdeck/window_drag instead, which takes a frame or two longer.
    XPLMWindowAddBrowserFunction(window_, "frame", [](XPLMWindowID, const char *word, void *me) {
        safely("moving the window", [&] { static_cast<RealInside *>(me)->onFrame(word); });
        return XPLMReturnString("null");
    }, this);
    if (headset_) {
        XPLMSetWindowPositioningMode(window_, xplm_WindowVR, -1);
        XPLMSetWindowGeometryVR(window_, 500, 760);
    }
    tell("");
}

void RealInside::tell(const std::string &more) {
    if (window_) XPLMWindowSetURL(window_, (fileUrl(pageFolder() / "index.html") + "?" + hooks_.address() + more).c_str());
}

void RealInside::hide() { if (window_) XPLMSetWindowIsVisible(window_, 0); }
void RealInside::close() { destroy(window_); }
void RealInside::end() {
    outline_.drop();
    pull_ = Pull();
    close();
}

void RealInside::takeBack() {
    XPLMSetWindowPositioningMode(window_, xplm_WindowPositionFree, -1);
    put(place_.mine());
}

void RealInside::put(const Box &place) {
    const Box all = xplaneBox(), o = moved(place, all.l, all.b);
    XPLMSetWindowGeometry(window_, o.l, o.t, o.r, o.b);
}

void RealInside::fit() {
    if (!ours()) return;
    const Box all = xplaneBox();
    if (const auto to = place_.fit(moved(boxOf(window_), -all.l, -all.b), all.r - all.l, all.t - all.b, clockNow())) put(*to);
}

void RealInside::remember() {
    if (!ours()) return;
    const Box all = xplaneBox();
    place_.remember(settings_, moved(boxOf(window_), -all.l, -all.b), all.r - all.l, all.t - all.b);
}

void RealInside::takeKeys() { XPLMTakeKeyboardFocus(window_); }
void RealInside::giveKeysBack() { XPLMTakeKeyboardFocus(nullptr); }
bool RealInside::hasKeys() const { return shown() && XPLMHasKeyboardFocus(window_); }

void RealInside::onFrame(const char *word) {
    const int what = windowWord(word ? word : "");
    if (what == Fits) pull_.fits(clockNow());
    else if (what >= 0) drag(what);
}

void RealInside::drag(int hold) {
    if (hold > Drop && movable()) {
        int x, y;
        XPLMGetMouseLocationGlobal(&x, &y);
        pull_.start(hold, x, y, boxOf(window_));
        hooks_.wake();
    } else if (hold == Drop && dragged()) {
        if (!movable()) pull_.letGo();
        else if (const auto to = pull_.drop(clockNow())) XPLMSetWindowGeometry(window_, to->l, to->t, to->r, to->b);
        hooks_.save();
    }
}

void RealInside::everyFrame() {
    if (dragged() && !movable()) pull_.letGo();
    if (dragged()) {
        int x, y;
        XPLMGetMouseLocationGlobal(&x, &y);
        const Pull::Step step = pull_.move(x, y, xplaneBox());
        if (step.began) XPLMWindowInjectScript(window_, "window.carried&&carried()");         // so that letting go is no click
        if (step.window) XPLMSetWindowGeometry(window_, step.window->l, step.window->t, step.window->r, step.window->b);
    }
    pull_.everyFrame(clockNow());
    outline_.show();
}
