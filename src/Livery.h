// Which checklist a livery uses, and which liveries look like they belong together. No X-Plane in here.
#pragma once
#include "Settings.h"

#include <set>
#include <string>
#include <vector>

// A folder can hold several aircraft that share their liveries: what was linked with one of them
// counts for all. acfs: this aircraft's file first, then the others there. usable: the checklists
// there are for this one, so a link to one that is gone or for another aircraft counts for nothing.
// Empty: the livery has no checklist of its own.
std::string linkOf(const Links &links, const std::vector<std::string> &acfs, const std::string &livery, const std::set<std::string> &usable);
void link(Links &links, const std::vector<std::string> &acfs, const std::string &livery, const std::string &file, const std::set<std::string> &usable);   // no file: no link

// Those of all whose names have a word in common with one of these. Only words that can be an
// airline's: no registrations, sizes, engines or painters, and none that most liveries have.
std::set<std::string> alike(const std::vector<std::string> &these, const std::vector<std::string> &all);
