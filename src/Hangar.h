// What the checklist session needs from X-Plane, and nothing more. The plugin gives it the real
// one (xplane/RealHangar), the tests one of their own.
#pragma once
#include "OnlyOne.h"

#include <filesystem>
#include <string>

struct Aircraft { std::string acf; std::filesystem::path folder; };       // my.acf, and where it is. No name: none is loaded

class Hangar : OnlyOne {
public:
    virtual ~Hangar() = default;

    virtual Aircraft aircraft() const = 0;
    virtual std::string title() const = 0;                 // the aircraft's name as X-Plane shows it; may be empty
    virtual std::string livery() const = 0;                // its folder's name; empty: the aircraft's own paint. Slow
    virtual std::filesystem::path root() const = 0;        // X-Plane's folder, with a slash at the end
    virtual std::filesystem::path shipped() const = 0;     // the checklists that came with CheckDeck: never written

    virtual double now() const = 0;        // seconds, that go on while X-Plane is paused
    virtual void log(const std::string &line) const = 0;
    virtual void saveSettings() = 0;
    virtual void checklistGoes() = 0;      // another one comes, or none: whatever was done for this one is over
    virtual void checklistEdited() = 0;    // the same one, but it may name other datarefs now
};
