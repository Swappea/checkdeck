// Finding the dataref behind a switch: what changed when the pilot moved it, and which of
// those is most likely the switch itself. No X-Plane in here.
#pragma once
#include <string>

bool same(double a, double b);        // as near as a condition asks for
// "x/y[0] = 1" for a switch; "x/y > 0.5" for a lever that is somewhere between.
std::string conditionFor(const std::string &dataref, double was, double now);
// How much it looks like the switch called "words" ("Beacon ON"). More is better.
int likely(const std::string &dataref, const std::string &words, double was, double now);
bool worthWatching(const std::string &dataref);
