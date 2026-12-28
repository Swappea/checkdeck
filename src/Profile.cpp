#include "Profile.h"
#include "Number.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <sstream>
#include <utility>

namespace {

constexpr size_t kProblems = 100;     // enough to see what is wrong
constexpr size_t kLargest = 2 << 20;  // bytes in a file. A long checklist is 30,000

std::string trim(const std::string &s) {
    const auto a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

bool parseSide(const std::string &raw, Side &out) {
    const std::string s = trim(raw);
    if (s.empty()) return false;
    if (toNumber(s, out.number)) return true;
    if (s.find('/') == std::string::npos || s.find(' ') != std::string::npos) return false;
    out.name = s;
    const auto open = s.find('[');
    if (open != std::string::npos) {
        out.name = s.substr(0, open);
        char *stop = nullptr;
        const long index = std::strtol(s.c_str() + open + 1, &stop, 10);
        if (*stop != ']' || index < 0 || index > 100000) return false;
        out.index = int(index);
    }
    return true;
}

bool vec(const std::string &s, Vec3 &v) {
    std::istringstream in(s);
    std::string x, y, z, rest;
    return in >> x >> y >> z && !(in >> rest) && toNumber(x, v.x) && toNumber(y, v.y) && toNumber(z, v.z);
}

bool positive(const std::string &s, double &v) {
    return toNumber(s, v) && v > 0;
}

std::string lower(std::string s) { for (auto &c : s) c = char(std::tolower((unsigned char)c)); return s; }

std::vector<std::string> split(const std::string &s, char by) {
    std::vector<std::string> out;
    std::istringstream in(s);
    for (std::string part; std::getline(in, part, by);) out.push_back(trim(part));
    return out;
}

// "key: value", when the key is one of these. Anything else is an item that has a colon in it.
bool keyed(const std::string &line, const std::vector<std::string> &keys, std::string &key, std::string &value) {
    const auto at = line.find(':');
    if (at == std::string::npos) return false;
    key = lower(trim(line.substr(0, at)));
    value = trim(line.substr(at + 1));
    return std::find(keys.begin(), keys.end(), key) != keys.end();
}

// "while looking" writes, and the file may be somebody else's. Of X-Plane's own datarefs only
// those about the picture: not the engines, not the failures. An aircraft names its yoke as it likes.
// Ours are no switches: writing them unticks, or reads another file.
bool mayWrite(const std::string &dataref) {
    return dataref.compare(0, 10, "checkdeck/") != 0 && (dataref.compare(0, 4, "sim/") != 0 || dataref.compare(0, 13, "sim/graphics/") == 0);
}

// Reads a file line by line. What it cannot read costs that line, and the checklist goes on without it.
class ProfileReader {
public:
    bool read(const std::string &file, Profile &out, std::string &error);

private:
    std::string here(const std::string &why) const { return "line " + std::to_string(line_) + ": " + why; }
    void skip(const std::string &why);             // a line that is about no item
    void skipOfItem(const std::string &why);       // one that is about the last item

    bool mark(const std::string &line);            // the first line
    void take(const std::string &line, bool indented);
    void section(const std::string &line);
    void aboutFile(const std::string &line);
    void whileLooking(const std::string &value);
    bool aboutSection(const std::string &line);    // false: it is an item
    void item(const std::string &line);
    void aboutItem(const std::string &line);
    void setView(Item &it, const std::string &key, const std::string &value);

    Profile p_;
    std::string heading_;                          // for the next item
    int line_ = 0;
};

void ProfileReader::skip(const std::string &why) {
    if (p_.problems.size() < kProblems) p_.problems.push_back({line_, why, -1});
    ++p_.problemCount;
}

void ProfileReader::skipOfItem(const std::string &why) {
    if (p_.problems.size() < kProblems) p_.problems.push_back({line_, why, int(p_.items.size()) - 1});
    ++p_.problemCount;
    if (p_.items.back().problem.empty()) p_.items.back().problem = here(why);
}

bool ProfileReader::mark(const std::string &line) {
    std::istringstream first(lower(line));
    std::string word, more;
    int version = 0;
    if (!(first >> word >> version) || word != "checkdeck" || version < 1 || first >> more) return false;
    if (version > 1) skip("this checklist is made for a newer CheckDeck. What this one does not know is left out");
    return true;
}

void ProfileReader::section(const std::string &line) {
    const bool closed = line.back() == ']' && line.size() > 2;
    if (!closed) skip("a section's name goes in [ ]");
    Section s;
    s.name = trim(closed ? line.substr(1, line.size() - 2) : line.substr(1, line.find(']') - 1));
    if (s.name.empty()) s.name = "?";
    s.first = int(p_.items.size());
    p_.sections.push_back(s);
    heading_.clear();
}

void ProfileReader::aboutFile(const std::string &line) {
    std::string key, value;
    if (!keyed(line, {"name", "aircraft", "seat", "while looking", "choices"}, key, value)) {
        skip("expected name, aircraft, seat, while looking, choices, or the first [section]");
    } else if (key == "name") {
        p_.name = value;
    } else if (key == "aircraft") {
        for (const auto &a : split(value, ',')) p_.aircraft.push_back(a);
    } else if (key == "choices") {
        p_.choices = split(value, '|');
    } else if (key == "seat") {
        Vec3 seat;
        if (vec(value, seat)) { p_.seat = seat; p_.hasSeat = true; } else skip("seat needs three numbers");
    } else {
        whileLooking(value);
    }
}

void ProfileReader::whileLooking(const std::string &value) {
    Condition c;
    if (!parseCondition(value, c) || c.op != '=' || c.a.name.empty() || !c.b.name.empty()) skip("while looking needs \"dataref = number\"");
    else if (!mayWrite(c.a.name)) skip("while looking may only change what is in sim/graphics/, or the aircraft's own datarefs");
    else p_.looking.push_back(c);
}

bool ProfileReader::aboutSection(const std::string &line) {
    Section &s = p_.sections.back();
    std::string key, value;
    if (!s.count && keyed(line, {"group", "only for"}, key, value)) {
        if (key == "group") s.group = value;
        else if (std::find(p_.choices.begin(), p_.choices.end(), value) != p_.choices.end()) s.choice = value;
        else skip("\"" + value + "\" is not one of the choices");      // better in every flight than in none
        return true;
    }
    if (line.compare(0, 2, "--") != 0) return false;
    const auto a = line.find_first_not_of("- "), b = line.find_last_not_of("- ");
    heading_ = a == std::string::npos ? "" : line.substr(a, b - a + 1);
    return true;
}

void ProfileReader::item(const std::string &line) {
    const auto parts = split(line, '|');
    Item it;
    if (!parts.empty()) it.text = parts[0];
    if (parts.size() > 1) it.action = parts[1];
    if (parts.size() > 2) it.panel = parts[2];
    it.heading = heading_;
    it.line = line_;
    heading_.clear();
    const bool named = !it.text.empty();
    if (!named) it.text = "?";
    p_.items.push_back(it);
    ++p_.sections.back().count;
    if (!named) skipOfItem("an item needs a name: name | action | panel");
    if (parts.size() > 3) skipOfItem("an item has three parts at most: name | action | panel");
}

void ProfileReader::aboutItem(const std::string &line) {
    if (!p_.sections.back().count) { skip("an indented line belongs to an item, and there is none above it"); return; }
    Item &it = p_.items.back();
    it.lines.push_back(line);
    std::string key, value;
    if (!keyed(line, {"when", "at", "face", "eye", "ring", "zoom"}, key, value)) {
        it.unsure = true;              // "wehn: a/b = 1", or something a newer CheckDeck waits for
        skipOfItem("expected when, at, face, eye, ring or zoom");
    } else if (key == "when") {
        Condition c;
        if (parseCondition(value, c)) it.when.push_back(c);
        else { it.unsure = true; skipOfItem("cannot read \"" + value + "\""); }
    } else {
        setView(it, key, value);
    }
}

// Where the control is, and how to look at it.
void ProfileReader::setView(Item &it, const std::string &key, const std::string &value) {
    if (key == "ring" || key == "zoom") {
        double v = 0;
        if (positive(value, v)) (key == "ring" ? it.ring : it.fov) = v; else skipOfItem(key + " needs a number above 0");
        return;
    }
    Vec3 v;
    const bool read = vec(value, v);
    if (key == "face") {
        if (read && (v.x || v.y || v.z)) { it.face = v; it.hasFace = true; } else skipOfItem("face needs three numbers, not all 0");
    } else if (!read) {
        skipOfItem(key + " needs three numbers");
    } else if (key == "at") {
        it.at.push_back(v);
    } else {
        it.eye = v;
        it.hasEye = true;
    }
}

void ProfileReader::take(const std::string &line, bool indented) {
    if (line[0] == '[') section(line);
    else if (p_.sections.empty()) aboutFile(line);
    else if (indented) aboutItem(line);
    else if (!aboutSection(line)) item(line);
}

bool ProfileReader::read(const std::string &file, Profile &out, std::string &error) {
    auto fail = [&](const std::string &why) { error = here(why); return false; };
    if (file.size() > kLargest) return fail("this is far too large for a checklist");
    std::istringstream in(file.compare(0, 3, "\xEF\xBB\xBF") == 0 ? file.substr(3) : file);
    bool marked = false;
    for (std::string raw; std::getline(in, raw);) {
        ++line_;
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();
        const std::string line = trim(raw);
        if (line.empty() || line[0] == '#') continue;
        if (marked) take(line, raw[0] == ' ' || raw[0] == '\t');
        else if (!mark(line)) return fail("a checklist file starts with \"checkdeck 1\"");
        marked = true;
    }
    if (!marked) return fail("the file is empty");
    if (p_.items.empty()) return fail("there are no items");
    out = std::move(p_);
    return true;
}

} // namespace

bool parseCondition(const std::string &text, Condition &out) {
    const auto at = text.find_first_of("=!<>");
    if (at == std::string::npos) return false;
    size_t len = 1;
    const char c = text[at];
    const bool eq = at + 1 < text.size() && text[at + 1] == '=';
    if (eq) len = 2;
    if (c == '!' && !eq) return false;
    out.op = c == '<' && eq ? 'l' : c == '>' && eq ? 'g' : c;
    out.a = Side();
    out.b = Side();
    out.text = trim(text);
    return parseSide(text.substr(0, at), out.a) && parseSide(text.substr(at + len), out.b);
}

bool parseProfile(const std::string &file, Profile &out, std::string &error) { return ProfileReader().read(file, out, error); }

bool isFor(const Profile &p, const std::string &acf) {
    return p.aircraft.empty() || std::any_of(p.aircraft.begin(), p.aircraft.end(), [&](const std::string &a) { return lower(a) == lower(acf); });
}

std::string quoted(const std::string &s) {
    std::string out = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { out += '\\'; out += char(c); }
        else if (c < 0x20) { char u[8]; std::snprintf(u, sizeof u, "\\u%04x", c); out += u; }
        else out += char(c);
    }
    return out + '"';
}

namespace {

// "[a,b,c]"
template <class At, class Write> std::string listed(At from, At to, const Write &write) {
    std::string o = "[";
    for (At x = from; x != to; ++x) o += (x == from ? "" : ",") + write(*x);
    return o + "]";
}
template <class List, class Write> std::string listed(const List &list, const Write &write) { return listed(list.begin(), list.end(), write); }

std::string itemJson(const Item &it) {
    std::string o = "{\"text\":" + quoted(it.text) + ",\"action\":" + quoted(it.action) + ",\"panel\":" + quoted(it.panel) +
        ",\"heading\":" + quoted(it.heading) + ",\"line\":" + std::to_string(it.line) + ",\"view\":" + (it.at.empty() ? "false" : "true");
    if (!it.lines.empty()) o += ",\"lines\":" + listed(it.lines, quoted);
    if (!it.problem.empty()) o += ",\"problem\":" + quoted(it.problem);
    return o + "}";
}

} // namespace

std::string toJson(const Profile &p) {
    const auto section = [&](const Section &s) {
        const auto first = p.items.begin() + s.first;
        return "{\"name\":" + quoted(s.name) + ",\"choice\":" + quoted(s.choice) + ",\"group\":" + quoted(s.group) + ",\"items\":" + listed(first, first + s.count, itemJson) + "}";
    };
    std::vector<Problem> others;              // those that are about no item
    std::copy_if(p.problems.begin(), p.problems.end(), std::back_inserter(others), [](const Problem &x) { return x.item < 0; });
    return "{\"name\":" + quoted(p.name) + ",\"choices\":" + listed(p.choices, quoted) + ",\"sections\":" + listed(p.sections, section) +
        ",\"problems\":" + listed(others, [](const Problem &x) { return quoted("line " + std::to_string(x.line) + ": " + x.text); }) + "}";
}
