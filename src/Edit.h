// Changes a checklist file, line by line: whatever a change is not about (comments, blank
// lines, order, line ends) stays as its writer left it. No X-Plane in here.
#pragma once
#include "Checklist.h"

struct Edited {
    std::string text;         // the file
    Profile profile;          // and what is in it
    std::vector<int> was;     // of each item, the number it had before; -1: new
    int section = -1, item = -1;   // what the change was about, by its new number
};

// "change" is one line that says what to do, and the new text in the lines after it.
//   item N          name | action | panel, then its lines (at, face, eye, ring, zoom, when)
//   heading N       the heading above item N; nothing: none
//   add S N         a new item in checklist S after item N, or -1: at the end
//   remove N
//   move N by       past so many items and headings, inside its checklist
//   list S          the name, then "group: ...", "only for: ..." or nothing
//   add_list S      the same, after checklist S, or -1: at the end
//   remove_list S
//   move_list S by
//   about           "name: ...", "aircraft: a.acf, b.acf" and "choices: a | b"; a choice in the
//                   same place is renamed
// False, with what is wrong in "error", when that would not leave a checklist that works.
bool edit(const std::string &file, const std::string &change, Edited &out, std::string &error);

std::string newFile(const std::string &name, const std::string &acf);   // to start from
