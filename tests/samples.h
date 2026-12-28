// Made-up checklist files, and short ways to read one.
#pragma once
#include "Profile.h"
#include "check.h"

#include <string>

inline const char *const kSample = "\xEF\xBB\xBF# made up\r\n" R"(checkdeck 1
name: Tést "x"
aircraft: t.acf, U.acf
choices: ILS | VOR

[A]
Batt | ON | Left console
  at: 0 0 -1
  when: x/batt[1] = 1
Talk: to them
-- Then --
Flaps | 0
	when: x/flap = 0

[ILS]
only for: ILS
ils
[VOR]
only for: VOR
vor
[Z]
Flaps
  when: x/flap = 0
[Fire]
group: Emergencies
one
two
)";

// A file with one item, and this in it: at the top, in the checklist, or under the item.
inline std::string file(const std::string &top, const std::string &under = "") {
    return "checkdeck 1\n" + top + "\n[A]\nx\n" + under + "\n";
}

// Every item, heading and checklist of a file, on one line.
inline std::string shape(const Profile &p) {
    std::string o;
    for (const auto &s : p.sections) {
        o += "[" + s.name + (s.group.empty() ? "" : "/" + s.group) + (s.choice.empty() ? "" : "?" + s.choice) + "]";
        for (int i = s.first; i < s.first + s.count; ++i)
            o += (p.items[i].heading.empty() ? "" : "-" + p.items[i].heading + "-") + p.items[i].text + ".";
    }
    return o;
}

inline Profile read(const std::string &text) {
    Profile p;
    std::string error;
    CHECK(parseProfile(text, p, error));
    return p;
}

inline bool has(const std::string &text, const std::string &part) { return text.find(part) != std::string::npos; }
