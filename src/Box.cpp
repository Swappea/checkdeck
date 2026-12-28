#include "Box.h"

#include <algorithm>

int windowWord(const std::string &json) {
    const auto from = json.find_first_not_of(" \t\r\n"), to = json.find_last_not_of(" \t\r\n");
    const std::string word = from == std::string::npos ? "" : json.substr(from, to - from + 1);
    static const char *const words[] = {"\"drop\"", "\"drag\"", "\"corner\"", "\"right\"", "\"bottom\"", "\"left\"", "\"fits\""};
    for (int i = Drop; i <= Fits; ++i) if (word == words[i]) return i;
    return -1;
}

Box pulled(const Box &from, int hold, int dx, int dy) {
    Box o = from;
    if (hold == Corner || hold == Right) o.r = o.l + std::clamp(from.r + dx - o.l, kLeastWide, kMostWide);
    if (hold == Left) o.l = o.r - std::clamp(o.r - from.l - dx, kLeastWide, kMostWide);
    if (hold == Corner || hold == Bottom) o.b = o.t - std::clamp(o.t - from.b - dy, kLeastHigh, kMostHigh);
    return o;
}

Box placeOn(const Box &was, int wasHigh, int wide, int high) {
    constexpr int edge = 10;
    const int w = std::max(400, std::min(was.r - was.l, wide - 2 * edge));
    const int below = std::max(edge, wasHigh - was.t);           // the top's distance from the top of the screen
    int h = was.t - was.b;
    h = std::max({320, std::min(h, high - below - edge), std::min({h, 480, high - 2 * edge})});
    const int l = std::max(edge, std::min(was.l, wide - edge - w)), t = std::min(high - edge, std::max(high - below, h + edge));
    return {l, t, l + w, t - h};
}

Box moved(const Box &from, int dx, int dy) { return {from.l + dx, from.t + dy, from.r + dx, from.b + dy}; }
