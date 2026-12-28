#include "Settings.h"

#include <algorithm>
#include <sstream>

const Setting kSettings[19] = {
    {"self_tick", &Settings::selfTick, 0, 1},
    {"look_back_seconds", &Settings::lookBack, 0, 60},
    {"text_size", &Settings::textSize, 0, 2},
    {"open_with_aircraft", &Settings::openWithAircraft, 0, 1},
    {"aircraft_folder_first", &Settings::aircraftFolderFirst, 0, 1},
    {"own_frame", &Settings::ownFrame, 0, 1},
    {"auto_next", &Settings::autoNext, 0, 1},
    {"window_outside", &Settings::outside, 0, 1},
    {"phone", &Settings::phone, 0, 2},
    {"window_left", &Settings::left, -100000, 100000},
    {"window_top", &Settings::top, -100000, 100000},
    {"window_right", &Settings::right, -100000, 100000},
    {"window_bottom", &Settings::bottom, -100000, 100000},
    {"screen_wide", &Settings::screenWide, 0, 100000},
    {"screen_high", &Settings::screenHigh, 0, 100000},
    {"outside_left", &Settings::outLeft, -100000, 100000},
    {"outside_top", &Settings::outTop, -100000, 100000},
    {"outside_right", &Settings::outRight, -100000, 100000},
    {"outside_bottom", &Settings::outBottom, -100000, 100000},
};

std::string Settings::text() const {
    std::string out;
    for (const auto &s : kSettings) out += std::string(s.name) + " " + std::to_string(this->*s.value) + "\n";
    for (const auto &u : used) out += "use\t" + u.first + "\t" + u.second + "\n";
    for (const auto &l : links) out += "livery\t" + l.first.first + "\t" + l.first.second + "\t" + l.second + "\n";
    return out;
}

void Settings::read(const std::string &text) {
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        while (!line.empty() && line.back() == '\r') line.pop_back();
        const auto tab = line.find('\t', 4);
        if (line.compare(0, 4, "use\t") == 0 && tab != std::string::npos && tab > 4 && tab + 1 < line.size()) {
            used[line.substr(4, tab - 4)] = line.substr(tab + 1);
            continue;
        }
        if (line.compare(0, 7, "livery\t") == 0) {
            const auto a = line.find('\t', 7), b = a == std::string::npos ? a : line.find('\t', a + 1);
            if (b != std::string::npos && a > 7 && b + 1 < line.size()) links[{line.substr(7, a - 7), line.substr(a + 1, b - a - 1)}] = line.substr(b + 1);
            continue;
        }
        std::istringstream words(line);
        std::string name;
        int v = 0;
        if (!(words >> name >> v)) continue;
        for (const auto &s : kSettings) if (name == s.name && v >= s.low && v <= s.high) this->*s.value = v;
    }
}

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
