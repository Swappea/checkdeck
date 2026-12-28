#include "Basics.h"

#include <XPLMPlugin.h>
#include <XPLMUtilities.h>

#include <chrono>

void say(const std::string &s) { XPLMDebugString(("CheckDeck: " + s + "\n").c_str()); }

std::string systemPath() { char p[1024] = ""; XPLMGetSystemPath(p); return p; }

std::filesystem::path pluginFolder() {
    char p[1024] = "";
    XPLMGetPluginInfo(XPLMGetMyID(), nullptr, p, nullptr, nullptr);
    return std::filesystem::u8path(p).parent_path().parent_path();
}

double clockNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
