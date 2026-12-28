// Our commands in X-Plane, for keys, joysticks and a Stream Deck, and the menu.
#pragma once
#include "Actions.h"

#include <XPLMMenus.h>
#include <XPLMUtilities.h>

#include <string>
#include <vector>

class RealCommands : OnlyOne {
public:
    explicit RealCommands(Actions &actions) : actions_(actions) {}

    void make();                      // X-Plane has them from now on. Before the menu
    void makeMenu();
    void listen();                    // and they do something
    void stopListening();
    void endMenu();
    void run(const std::string &name);

private:
    struct One { const Command *command; Actions *actions; XPLMCommandRef ref; };
    static void run(const One &one);
    static int onCommand(XPLMCommandRef, XPLMCommandPhase phase, void *one);

    Actions &actions_;
    std::vector<One> all_;            // X-Plane keeps their addresses: they stay where they are from make() on
    XPLMMenuID menu_ = nullptr;
    int menuItem_ = -1;
};
