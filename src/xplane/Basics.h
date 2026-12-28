// What every part that talks to X-Plane needs: the log, the folders, the time.
#pragma once
#include <exception>
#include <filesystem>
#include <string>

void say(const std::string &s);          // into X-Plane's Log.txt

// Whatever goes wrong in here stays in here: an exception that reaches X-Plane ends it.
template <class Do> void safely(const char *what, Do run) {
    try { run(); }
    catch (const std::exception &e) { say(std::string(what) + " failed: " + e.what()); }
    catch (...) { say(std::string(what) + " failed"); }
}

bool save(const std::filesystem::path &to, const std::string &text);      // the whole file; the log says why when it cannot

std::string systemPath();
std::filesystem::path pluginFolder();
std::filesystem::path pageFolder();         // with what the windows show

// Seconds. X-Plane's own count stops while it is paused and starts again with a flight, so
// it cannot be waited on.
double clockNow();
