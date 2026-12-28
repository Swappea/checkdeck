#include "WindowPlace.h"

#include <algorithm>
#include <cstdlib>

Box WindowPlace::open(const Settings &settings, int wide, int high) {
    *this = WindowPlace();
    wide_ = wantWide_ = wide;
    high_ = wantHigh_ = high;
    want_ = {60, high - 90, 560, std::max(60, high - 890)};
    if (settings.right - settings.left >= kLeastWide && settings.top - settings.bottom >= kLeastHigh) {
        want_ = {settings.left, settings.top, settings.right, settings.bottom};
        if (settings.screenWide > 0 && settings.screenHigh > 0) { wantWide_ = settings.screenWide; wantHigh_ = settings.screenHigh; }
    }
    const bool same = settings.screenWide == wide && settings.screenHigh == high;
    return got_ = same ? want_ : placeOn(want_, wantHigh_, wide, high);
}

std::optional<Box> WindowPlace::fit(const Box &now, int wide, int high, double clock) {
    if (wide == wide_ && high == high_) { changed_ = 0; return std::nullopt; }
    if (!changed_) changed_ = clock;
    if (clock - changed_ < 0.4) return std::nullopt;          // while somebody drags its edge
    changed_ = 0;
    // X-Plane keeps windows as far from its top as they were. Beyond that, the pilot moved it.
    if (!(now == got_) && !(now == moved(got_, 0, high - high_))) {
        want_ = moved(now, 0, high_ - high);
        wantWide_ = wide_;
        wantHigh_ = high_;
    }
    got_ = wide == wantWide_ && high == wantHigh_ ? want_ : placeOn(want_, wantHigh_, wide, high);
    wide_ = wide;
    high_ = high;
    return got_;
}

void WindowPlace::remember(Settings &settings, const Box &now, int wide, int high) const {
    if (wide != wide_ || high != high_) return;               // X-Plane's size just changed: see fit
    const bool ours = now == got_;
    const Box &o = ours ? want_ : now;
    settings.left = o.l;
    settings.top = o.t;
    settings.right = o.r;
    settings.bottom = o.b;
    settings.screenWide = ours ? wantWide_ : wide;
    settings.screenHigh = ours ? wantHigh_ : high;
}

Box placeOutside(const Settings &settings, const Monitors &all, const Monitors &xplanes, double pixels) {
    const Box was{settings.outLeft, settings.outTop, settings.outRight, settings.outBottom};
    const int x = was.l + 60, y = was.t;
    if (was.r - was.l >= kLeastOutside && was.t - was.b >= kLeastOutside)
        for (const auto &m : all)
            if (x >= m.second.l && x <= m.second.r && y >= std::min(m.second.t, m.second.b) && y <= std::max(m.second.t, m.second.b)) return was;
    Box o{0, 1080, 1920, 0};
    if (!all.empty()) o = all.begin()->second;
    for (const auto &m : all) if (!xplanes.count(m.first)) { o = m.second; break; }
    const int w = int((settings.right > settings.left ? settings.right - settings.left : 500) * pixels);
    const int h = std::min(int((settings.top > settings.bottom ? settings.top - settings.bottom : 800) * pixels), std::abs(o.t - o.b) - 160);
    return {o.l + 80, o.t - 80, o.l + 80 + w, o.t - 80 - h};
}
