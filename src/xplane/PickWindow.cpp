#include "PickWindow.h"
#include "Basics.h"
#include "PlainWindow.h"

void PickWindow::show() {
    if (!pick_.on()) { destroy(window_); return; }
    if (window_) return;
    XPLMCreateWindow_t p = overCockpit([](XPLMWindowID w, void *me) {
        safely("drawing over the cockpit", [&] { static_cast<const PickWindow *>(me)->draw(w); });
    }, this);
    p.handleMouseClickFunc = [](XPLMWindowID w, int x, int y, XPLMMouseStatus mouse, void *me) {
        if (mouse == xplm_MouseDown) safely("placing a control", [&] { static_cast<const PickWindow *>(me)->click(w, x, y); });
        return 1;
    };
    window_ = XPLMCreateWindowEx(&p);
}

void PickWindow::draw(XPLMWindowID w) const {
    if (!pick_.on()) return;
    const Box all = boxOf(w);
    const bool again = pick_.state() != Pick::State::First;
    const int high = all.t - all.b;
    banner_.draw(all, float(high - high * 0.2), again ? "Click the same control once more" : "Click the control: " + pick_.name(),
        again ? "From the side as well, CheckDeck knows how far away it is" : "Move the view first if you cannot see it. Your click will not move the switch.",
        XPLMMakeColor(1.0f, 0.635f, 0.12f, 1));
}

void PickWindow::click(XPLMWindowID w, int x, int y) const {
    const Box all = boxOf(w);
    clicked_(x - all.l, y - all.b, all.r - all.l, all.t - all.b);
}
