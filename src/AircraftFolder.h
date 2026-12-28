// What lies in an aircraft's folder: the aircraft in it, their liveries, checklists for
// Xchecklist. No X-Plane in here.
#pragma once
#include "Hangar.h"

#include <vector>

std::vector<std::string> aircraftIn(const Aircraft &a);        // this one's file, then the others there: they share the liveries
std::vector<std::string> liveriesIn(const std::filesystem::path &folder);      // the names of their folders. One that cannot go into a line of text is left out
// X-Plane's own small picture of a livery. Empty when there is none.
std::filesystem::path pictureOf(const std::filesystem::path &folder, const std::vector<std::string> &acfs, const std::string &livery);
std::vector<std::filesystem::path> xchecklists(const Aircraft &a);     // where Xchecklist looks: my_clist.txt for my.acf, then clist.txt
// Where a new checklist goes that lies beside the aircraft: checkdeck.txt, unless there is one or another aircraft.
std::filesystem::path newBeside(const Aircraft &a);
