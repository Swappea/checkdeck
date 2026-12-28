// The checklist on a phone or in a browser: what it is told, and what may be pressed there. The
// server itself is Phone. No X-Plane in here.
#pragma once
#include "Hangar.h"
#include "Keys.h"
#include "Look.h"
#include "Phone.h"
#include "Session.h"
#include "Settings.h"

#include <filesystem>
#include <string>

Page readPage(const std::filesystem::path &page, const std::filesystem::path &fonts);      // the same page as in the window, and X-Plane's fonts, where app.css looks for them

class Remote : OnlyOne {
public:
    struct Hooks {
        Page (*page)();
        void (*newAddress)();                                       // our windows show it, with the code
        void (*press)(const std::string &name);                     // "next": one of our commands
        void (*write)(const std::string &name, int value);          // "toggle", 12: one of our datarefs
    };
    Remote(const Checklist &list, const Look &look, const Session &session, Settings &settings, Keys &keys, Hangar &hangar, const Hooks &hooks)
        : list_(list), look_(look), session_(session), settings_(settings), keys_(keys), hangar_(hangar), hooks_(hooks) {}

    void start();                      // as the settings have it
    void stop() { phone_.stop(); }
    void set(int v);                   // see Settings::phone
    void newCode();
    void everyFrame();
    void take(const Pressed &p);       // something was pressed out there
    std::string state() const;         // what the page shows, as JSON

    bool on() const { return phone_.on(); }
    const std::string &address() const { return phone_.address(); }

private:
    const Checklist &list_;
    const Look &look_;
    const Session &session_;
    Settings &settings_;
    Keys &keys_;
    Hangar &hangar_;
    Hooks hooks_;
    Phone phone_;
    int told_ = -1;                    // the revision of the checklist it has
};
