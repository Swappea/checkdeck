#include "Banner.h"
#include "Basics.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float kHigh = 76, kText = 24, kSmallText = 15;
constexpr float kLeastBeside = 220;          // less room than this beside the checklist is no use
constexpr int kMostTries = 10;
}

RoundedOutline rounded(float l, float b, float r, float t, float radius) {
    RoundedOutline v;
    const float x[4] = {r - radius, l + radius, l + radius, r - radius}, y[4] = {t - radius, t - radius, b + radius, b + radius};
    for (size_t i = 0; i < v.size(); ++i) {      // nine points to a corner, counterclockwise from the right
        const size_t corner = i / 9;
        const double q = (double(corner) + double(i % 9) / 8.0) * 1.570796327;
        v[i].x = float(x[corner] + radius * std::cos(q));
        v[i].y = float(y[corner] + radius * std::sin(q));
    }
    return v;
}

void fillRounded(float l, float b, float r, float t, float radius, uint32_t colour) {
    XPLMPolygon(colour, rounded(l, b, r, t, radius).data(), 36);
}

void Banner::loadFont() {
    if (font_ || tries_ >= kMostTries) return;
    ++tries_;
    font_ = XPLMCreateFont(xplm_CharSetUnicode);
    if (font_ && !XPLMFontAddFace(font_, (systemPath() + "Resources/fonts/Roboto-Regular.ttf").c_str())) unload();
}

void Banner::unload() {
    if (font_) XPLMDestroyFont(font_);
    font_ = nullptr;
}

void Banner::draw(const Box &screen, float bottom, const std::string &line, const std::string &small, uint32_t colour) const {
    if (!font_) return;
    float l = float(screen.l), r = float(screen.r);
    const float y = float(screen.b) + bottom;
    const float need = std::max(XPLMFontMeasureString(font_, kText, line.c_str()), XPLMFontMeasureString(font_, kSmallText, small.c_str())) / 2 + 30;
    const std::optional<Box> o = checklist_();
    if (o && float(o->b) < y + kHigh && float(o->t) > y && float(o->l) < (l + r) / 2 + need && float(o->r) > (l + r) / 2 - need) {
        const float before = float(o->l) - l, after = r - float(o->r);
        if (after > before && after > kLeastBeside) l = float(o->r);
        else if (after <= before && before > kLeastBeside) r = float(o->l);
    }
    const float cx = (l + r) / 2, k = std::min(1.0f, (r - l - 20) / 2 / need), half = need * k;      // smaller where it would not fit
    fillRounded(cx - half, y, cx + half, y + kHigh * k, 22 * k, XPLMMakeColor(0.082f, 0.098f, 0.102f, 0.95f));
    XPLMFontDrawString(font_, colour, kText * k, cx, y + 40 * k, line.c_str(), xplm_JustCenter);
    XPLMFontDrawString(font_, XPLMMakeColor(0.64f, 0.68f, 0.71f, 1), kSmallText * k, cx, y + 17 * k, small.c_str(), xplm_JustCenter);
}
