// What a phone or a browser asks the small web server for: reading it, and what is let through.
// Everything here comes from outside. No network in here, so the tests can hand it anything.
#pragma once
#include <cstdint>
#include <map>
#include <string>

struct Asked {                          // one request
    std::string method, path, body;
    std::map<std::string, std::string> headers;      // their names in small letters
};
enum class Reading { More, Bad, Done };
// "used" is how much of "in" it took.
Reading readAsked(const std::string &in, Asked &out, size_t &used);

// What may be pressed out there. Everything else CheckDeck can do is for its own windows.
struct Pressed { std::string name; int value = 0; bool number = false; int of = -1; };      // of: the revision of the checklist that was on show
bool readPressed(const std::string &body, Pressed &out);

bool ownHost(const Asked &a);           // it was asked for by our address, by one of our pages
bool isHome(uint32_t address);          // an address no one has on the internet
std::string newCode();                  // "K7PM-3XWD", without letters that look like another
bool sameCode(const std::string &given, const std::string &code);      // small letters and no dash are fine
