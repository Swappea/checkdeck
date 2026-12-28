#include "RealCommands.h"
#include "Basics.h"

#include <utility>

void RealCommands::make() {
    all_.clear();
    for (const auto &c : commands()) all_.push_back({&c, &actions_, XPLMCreateCommand(c.name, c.text)});
}

void RealCommands::makeMenu() {
    menuItem_ = XPLMAppendMenuItem(XPLMFindPluginsMenu(), "CheckDeck", nullptr, 0);
    menu_ = XPLMCreateMenu("CheckDeck", XPLMFindPluginsMenu(), menuItem_, nullptr, nullptr);
    const std::pair<const char *, const char *> entries[] = {
        {"Show or hide the checklist", "checkdeck/show_or_hide"}, {"Look at this item", "checkdeck/look"},
        {"Done, look at next", "checkdeck/next_and_look"}, {"Reset this section", "checkdeck/section/reset"},
        {"Reset the whole checklist", "checkdeck/checklist/reset"}, {"Read the checklist file again", "checkdeck/checklist/reload"}};
    for (const auto &e : entries) XPLMAppendMenuItemWithCommand(menu_, e.first, XPLMFindCommand(e.second));
}

void RealCommands::endMenu() {
    if (menu_) XPLMDestroyMenu(menu_);
    if (menuItem_ >= 0) XPLMRemoveMenuItem(XPLMFindPluginsMenu(), menuItem_);
    menu_ = nullptr;
    menuItem_ = -1;
}

void RealCommands::listen() {
    for (auto &c : all_) XPLMRegisterCommandHandler(c.ref, onCommand, 1, &c);
}

void RealCommands::stopListening() {
    for (auto &c : all_) XPLMUnregisterCommandHandler(c.ref, onCommand, 1, &c);
}

void RealCommands::run(const One &one) {
    safely(one.command->name, [&] { one.command->run(*one.actions); });
}

void RealCommands::run(const std::string &name) {
    for (const auto &c : all_) if (name == c.command->name) { run(c); return; }
}

int RealCommands::onCommand(XPLMCommandRef, XPLMCommandPhase phase, void *one) {
    if (phase == xplm_CommandBegin) run(*static_cast<const One *>(one));
    return 0;
}
