#include "Link.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <initializer_list>

namespace {
bool whole(double v) { return std::fabs(v - std::round(v)) < 0.001 && std::fabs(v) < 1000; }
std::string lower(std::string s) { for (auto &c : s) c = char(std::tolower((unsigned char)c)); return s; }
bool has(const std::string &s, std::initializer_list<const char *> any) {
    for (const char *a : any) if (s.find(a) != std::string::npos) return true;
    return false;
}
}

bool same(double a, double b) { return std::fabs(a - b) <= 0.005; }

std::string conditionFor(const std::string &dataref, double was, double now) {
    char n[48];
    if (whole(was) && whole(now)) std::snprintf(n, sizeof n, " = %.0f", std::round(now) + 0.0);
    else std::snprintf(n, sizeof n, " %c %.3g", now > was ? '>' : '<', (was + now) / 2);
    return dataref + n;
}

int likely(const std::string &dataref, const std::string &words, double was, double now) {
    const std::string d = lower(dataref), w = lower(words) + " ";
    int points = 0;
    std::string word;
    for (char c : w) {                    // "batteries" finds "battery" and "batt"
        if (std::isalnum((unsigned char)c)) { word += c; continue; }
        if (word.size() >= 3 && d.find(word) != std::string::npos) points += 6;
        else if (word.size() >= 5 && d.find(word.substr(0, 4)) != std::string::npos) points += 4;
        word.clear();
    }
    if (whole(was) && whole(now)) points += 3;
    if (has(d, {"switch", "/sw_", "_sw", "button", "knob", "lever", "handle", "_on", "selector"})) points += 3;
    if (d.compare(0, 4, "sim/") != 0) points += 2;            // the aircraft's own say it best
    else if (has(d, {"sim/cockpit2/"})) points += 2;
    if (has(d, {"anim", "light", "annun", "lamp", "glow", "sound", "volt", "amp", "timer", "bright"})) points -= 4;
    if (has(d, {"sim/flightmodel", "sim/aircraft", "sim/cockpit/"})) points -= 1;
    return points;
}

bool worthWatching(const std::string &d) {
    for (const char *no : {"checkdeck/", "sim/private/", "sim/graphics/", "sim/time/", "sim/network/", "sim/operation/", "sim/weather/", "sim/multiplayer/", "sim/test/"})
        if (d.compare(0, std::string(no).size(), no) == 0) return false;
    return true;
}
