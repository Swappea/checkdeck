// What the pilot can set, kept in a small text file. No X-Plane in here.
#pragma once
#include <map>
#include <string>
#include <utility>

using Links = std::map<std::pair<std::string, std::string>, std::string>;    // {my.acf, the livery's folder}: its checklist. No folder: the aircraft's own paint

struct Settings {
    int selfTick = 0;              // items tick when the aircraft shows them done
    int lookBack = 5;              // in flight, seconds before the view comes back; 0: when told
    int textSize = 1;              // 0 small, 1 medium, 2 large
    int openWithAircraft = 0;      // open the window when an aircraft with a checklist loads
    int aircraftFolderFirst = 1;   // 0: the plugin's own checklists win
    int autoNext = 0;              // after a section's last item, on to the next section without being asked
    int ownFrame = 1;              // the page is the whole window; 0: in a frame of X-Plane's
    int outside = 0;               // the window is outside X-Plane, in one of its own
    int phone = 0;                 // the checklist on a phone or in a browser: 0 off, 1 only on this PC, 2 in the home network
    int left = 0, top = 0, right = 0, bottom = 0;   // the window; all 0: the usual place
    int screenWide = 0, screenHigh = 0;             // X-Plane's own size when the window was there
    int outLeft = 0, outTop = 0, outRight = 0, outBottom = 0;   // and outside, in pixels

    std::map<std::string, std::string> used;   // the checklist picked for an aircraft: my.acf, its file
    Links links;                               // and for some of its liveries, see Livery.h

    bool operator==(const Settings &o) const { return text() == o.text(); }
    std::string text() const;
    void read(const std::string &text);   // unknown lines and impossible values are left alone
};

struct Setting { const char *name; int Settings::*value; int low, high; };
constexpr int kPilotSettings = 7;      // the first ones; the rest is the window's place
extern const Setting kSettings[19];
