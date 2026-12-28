// A checklist file as its lines, and which of them belong together: what a change moves or takes
// out goes with its own comments, and everything else stays where it is. No X-Plane in here.
#pragma once
#include <cstddef>
#include <string>
#include <vector>

struct Line { std::string text; int item = -1; };          // item: its number, when it is one
struct Part { std::vector<Line> lines; bool isItem = false; bool about = false; };   // an item or a heading, with the comments right above it
struct List { std::vector<Line> head, tail; std::vector<Part> parts; bool about = false; };      // about: what a change was about
struct Doc { std::vector<Line> top; std::vector<List> lists; std::vector<int> at; };      // at: the line of each item in the file

Doc readLines(const std::vector<std::string> &lines);
std::vector<Line> writeLines(const Doc &d);
bool findItem(const Doc &d, int item, size_t &list, size_t &part);

// What a line is
std::string trimmed(const std::string &s);
bool startsWith(const std::string &line, const std::string &small);       // small: in small letters, the line as it likes
bool isKey(const std::string &line, const std::string &key);              // "key: value"
std::string valueOf(const std::string &line);
bool indented(const std::string &line);
