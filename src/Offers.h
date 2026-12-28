// The datarefs CheckDeck offers: for its page, and for keys, displays and other plugins. The plugin
// gives them to X-Plane (xplane/RealOffers), the tests ask them directly. No X-Plane in here.
#pragma once
#include "Actions.h"
#include "Checker.h"
#include "Editor.h"
#include "TwoWindows.h"

#include <functional>
#include <string>
#include <vector>

class Offers : OnlyOne {
public:
    using Get = std::function<int()>;
    using Set = std::function<void(int)>;
    using Text = std::function<const std::string &()>;
    using List = std::function<const std::vector<int> &()>;
    using Take = std::function<void(const char *, int at, int n)>;        // a piece of what is written into it

    virtual ~Offers() = default;
    virtual void number(const std::string &name, Get get, Set set = nullptr) = 0;
    virtual void numbers(const std::string &name, List get) = 0;
    virtual void text(const std::string &name, Text get) = 0;
    virtual void written(const std::string &name, Take take) = 0;         // it reads as nothing
};

// What they are about
struct Offered {
    const Checklist &list;
    const Look &look;
    const Settings &settings;
    Session &session;
    Actions &actions;
    Editor &editor;
    Checker &checker;
    ChecklistWindow &window;
    InsideWindow &inside;
    std::string version;
};
void offerAll(Offers &offers, Offered &o);        // o has to stay as long as they do
