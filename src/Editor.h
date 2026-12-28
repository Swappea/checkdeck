// What the page's editor asks for: changes to the checklist, placing a control, finding a dataref,
// the lists of files and liveries, the phone. No X-Plane in here.
#pragma once
#include "Cockpit.h"
#include "Finder.h"
#include "Keys.h"
#include "Pick.h"
#include "Session.h"

#include <optional>
#include <string>
#include <utility>

class Editor : OnlyOne {
public:
    struct Hooks {
        void (*setPhone)(int v);                  // see Settings::phone
        void (*newPhoneCode)();
        void (*click)(double x, double y);        // while placing a control, as a click there would: in parts of the screen's width and height
        void (*endPick)();
    };
    Editor(Session &session, Pick &pick, Finder &finder, const Keys &keys, const Cockpit &cockpit, const Hangar &hangar, const Hooks &hooks)
        : session_(session), pick_(pick), finder_(finder), keys_(keys), cockpit_(cockpit), hangar_(hangar), hooks_(hooks) {}

    // A request can come in several pieces, and ends with a line that has only a dot in it. The
    // whole of it, once it is there. A piece that is not the next one starts all over.
    std::optional<std::string> piece(const char *text, int at, int n);
    // The first line is "id" and "revision" of the page that asks, and the key. The rest is the
    // change (Edit.h) or one of ours. The answer, with the same id, is in state().
    void ask(const std::string &request);
    const std::string &state();                   // for the page, as JSON
    void setOpen(bool open) { open_ = open; }     // the page has a checklist open to change it
    bool open() const { return open_; }
    void touch() { ++turn_; }                     // placing a control or finding a dataref has something new for it

private:
    struct Request { int revision = -1; std::string what, word, rest, more; };      // what: all of it. Its first line is word and rest, then comes more
    static Request split(std::string what);
    bool place(const Request &r);                 // these are false when it asks for something else
    bool find(const Request &r);
    bool phone(const Request &r);
    bool files(const Request &r);
    void change(const Request &r);

    Session &session_;
    Pick &pick_;
    Finder &finder_;
    const Keys &keys_;
    const Cockpit &cockpit_;
    const Hangar &hangar_;
    Hooks hooks_;

    bool open_ = false;
    std::string pieces_;
    int id_ = 0, left_ = 0;                       // the last request, and the revision it left
    Answer came_;                                 // and what came of it
    int turn_ = 0;
    std::string state_;
    std::optional<std::pair<int, int>> made_;     // the turns state_ is from
};
