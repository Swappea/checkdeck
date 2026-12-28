// Throws broken files and broken changes at everything that reads what somebody else wrote.
// Built with clang's fuzzer by the Review workflow:
//   clang++ -std=c++17 -g -O1 -fsanitize=fuzzer,address,undefined -Isrc tests/fuzz.cpp src/Checklist.cpp src/Edit.cpp src/Import.cpp src/Livery.cpp src/Phone.cpp src/Settings.cpp
#include "Checklist.h"
#include "Edit.h"
#include "Import.h"
#include "Livery.h"
#include "Phone.h"
#include "Settings.h"

#include <cstdint>
#include <cstdlib>
#include <sstream>

namespace {
void must(bool ok) { if (!ok) std::abort(); }
}

// The first line is a change, the rest up to a line with a dot its text, and then the file.
extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const std::string all(reinterpret_cast<const char *>(data), size);
    const auto dot = all.find("\n.\n");
    const std::string change = dot == std::string::npos ? "" : all.substr(0, dot), file = dot == std::string::npos ? all : all.substr(dot + 3);

    Settings s;
    s.read(all);
    Settings again;
    again.read(s.text());
    must(again == s);

    std::vector<std::string> names;                      // of liveries
    std::istringstream lines(all.substr(0, 4000));
    for (std::string n; std::getline(lines, n);) names.push_back(n.substr(0, 255));
    const auto near = alike({names.empty() ? "" : names[0]}, names);
    must(near.size() <= names.size());

    Profile p;
    std::string error;
    Asked asked;
    size_t used = 0;
    if (readAsked(all, asked, used) == Reading::Done) must(used <= all.size() && asked.body.size() <= 64);
    Pressed pressed;
    if (readPressed(all, pressed)) must(!pressed.name.empty());

    Imported made;
    if (importXchecklist(all, "name", "my.acf", made, error)) must(parseProfile(made.text, p, error) && !p.problemCount);

    error.clear();
    if (!parseProfile(file, p, error)) { must(!error.empty()); return 0; }
    toJson(p);
    Checklist list;
    list.load(p);
    for (int i = 0; i < 4; ++i) { list.next(i % 2); list.moveSection(1); list.step(-1); list.back(); }
    list.update([](const Side &, double &v) { v = 1; return true; }, 1);

    Edited e;
    if (!edit(file, change, e, error)) return 0;
    for (int w : e.was) must(w >= -1 && w < int(p.items.size()));
    must(e.was.size() == e.profile.items.size());       // whatever it wrote reads back, and every tick finds its item
    must(parseProfile(e.text, p, error));
    list.replace(e.profile, e.was);
    return 0;
}
