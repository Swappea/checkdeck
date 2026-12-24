// Makes a CheckDeck checklist out of one for Xchecklist (clist.txt). No X-Plane in here.
#pragma once
#include <string>

struct Imported {
    std::string text;         // the new file
    int items = 0, linked = 0;
    int left = 0;             // conditions CheckDeck has no words for: they are in the file, as comments
};

// False, with what is wrong in "error", when there is nothing in it to use.
bool importXchecklist(const std::string &clist, const std::string &name, const std::string &acf, Imported &out, std::string &error);
