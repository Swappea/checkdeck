#include "PlainWindow.h"

#include <optional>

namespace {
int passClick(XPLMWindowID, int, int, XPLMMouseStatus, void *) { return 0; }
void passKey(XPLMWindowID, char, XPLMKeyFlags, char, void *, int) {}
XPLMCursorStatus passCursor(XPLMWindowID, int, int, void *) { return xplm_CursorDefault; }
int passWheel(XPLMWindowID, int, int, int, int, void *) { return 0; }
void drawNothing(XPLMWindowID, void *) {}

void takeFirst(int, int l, int t, int r, int b, void *first) {
    auto &box = *static_cast<std::optional<Box> *>(first);
    if (!box) box = Box{l, t, r, b};
}
}

XPLMCreateWindow_t plainWindow() {
    XPLMCreateWindow_t p{};
    p.structSize = sizeof(p);
    p.drawWindowFunc = drawNothing;
    p.handleMouseClickFunc = passClick;
    p.handleRightClickFunc = passClick;
    p.handleKeyFunc = passKey;
    p.handleCursorFunc = passCursor;
    p.handleMouseWheelFunc = passWheel;
    return p;
}

XPLMCreateWindow_t overCockpit(XPLMDrawWindow_f draw, void *refcon) {
    XPLMCreateWindow_t p = plainWindow();
    const Box all = screenBox();
    p.left = all.l;
    p.top = all.t;
    p.right = all.r;
    p.bottom = all.b;
    p.visible = 1;
    p.drawWindowFunc = draw;
    p.refcon = refcon;
    p.decorateAsFloatingWindow = xplm_WindowDecorationNone;
    p.layer = xplm_WindowLayerFlightOverlay;
    p.contentType = xplm_WindowContentTypePanelGraphics;
    return p;
}

Box screenBox() {
    std::optional<Box> first;
    XPLMGetAllMonitorBoundsGlobal(takeFirst, &first);
    return first ? *first : xplaneBox();
}

Box xplaneBox() {
    Box o{};
    XPLMGetScreenBoundsGlobal(&o.l, &o.t, &o.r, &o.b);
    return o;
}

Box boxOf(XPLMWindowID w) {
    Box o{};
    XPLMGetWindowGeometry(w, &o.l, &o.t, &o.r, &o.b);
    return o;
}

void destroy(XPLMWindowID &w) {
    if (w) XPLMDestroyWindow(w);
    w = nullptr;
}
