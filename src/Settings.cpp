#include "Settings.h"

#include <sstream>

const Setting kSettings[15] = {
    {"self_tick", &Settings::selfTick, 0, 1},
    {"look_back_seconds", &Settings::lookBack, 0, 60},
    {"text_size", &Settings::textSize, 0, 2},
    {"open_with_aircraft", &Settings::openWithAircraft, 0, 1},
    {"aircraft_folder_first", &Settings::aircraftFolderFirst, 0, 1},
    {"own_frame", &Settings::ownFrame, 0, 1},
    {"window_outside", &Settings::outside, 0, 1},
    {"window_left", &Settings::left, -100000, 100000},
    {"window_top", &Settings::top, -100000, 100000},
    {"window_right", &Settings::right, -100000, 100000},
    {"window_bottom", &Settings::bottom, -100000, 100000},
    {"outside_left", &Settings::outLeft, -100000, 100000},
    {"outside_top", &Settings::outTop, -100000, 100000},
    {"outside_right", &Settings::outRight, -100000, 100000},
    {"outside_bottom", &Settings::outBottom, -100000, 100000},
};

std::string Settings::text() const {
    std::string out;
    for (const auto &s : kSettings) out += std::string(s.name) + " " + std::to_string(this->*s.value) + "\n";
    return out;
}

void Settings::read(const std::string &text) {
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        std::istringstream words(line);
        std::string name;
        int v = 0;
        if (!(words >> name >> v)) continue;
        for (const auto &s : kSettings) if (name == s.name && v >= s.low && v <= s.high) this->*s.value = v;
    }
}
