#include "Outline.h"
#include "Banner.h"
#include "PlainWindow.h"

void Outline::show() {
    if (!pull_.resizing() && !pull_.covering()) { drop(); return; }
    if (window_) return;
    XPLMCreateWindow_t p{};               // it takes no clicks: the page has to hear when the button is let go
    p.structSize = sizeof(p);
    const Box all = xplaneBox();
    p.left = all.l;
    p.top = all.t;
    p.right = all.r;
    p.bottom = all.b;
    p.visible = 1;
    p.drawWindowFunc = [](XPLMWindowID, void *me) { static_cast<const Outline *>(me)->draw(); };
    p.refcon = this;
    p.decorateAsFloatingWindow = xplm_WindowDecorationNone;
    p.layer = xplm_WindowLayerGrowlNotifications;
    p.contentType = xplm_WindowContentTypePanelGraphics;
    window_ = XPLMCreateWindowEx(&p);
}

void Outline::drop() { destroy(window_); }

void Outline::draw() const {
    const bool pulling = pull_.resizing();
    if (!pulling && !pull_.covering()) return;
    const Box &o = pull_.outline();
    const float l = float(o.l), t = float(o.t), r = float(o.r), b = float(o.b), round = 22;       // as in app.css
    fillRounded(l, b, r, t, round, XPLMMakeColor(0.082f, 0.098f, 0.102f, pulling ? 0.45f : 1));
    XPLMLineLoopWithWidth(pulling ? XPLMMakeColor(0.486f, 0.765f, 0.894f, 1) : XPLMMakeColor(0.282f, 0.322f, 0.337f, 1), pulling ? 3.0f : 1.0f, rounded(l, b, r, t, round).data(), 36);
}
