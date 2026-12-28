#include "Import.h"
#include "Checklist.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <vector>

// Xchecklist's file: "sw_checklist:Before start", then "sw_item:Battery|ON:sim/.../battery_on:1".
// Everything but the items and their conditions is about how its own window looks.

namespace {

std::string trim(const std::string &s) {
    const auto a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
std::string lower(std::string s) { for (auto &c : s) c = char(std::tolower((unsigned char)c)); return s; }
bool wordy(unsigned char c) { return std::isalnum(c) || c > 127; }

// Without colours ("\red\Red item"), rows of dots and rulers around it, and spaces in it to line things up.
// NOLINTNEXTLINE(readability-function-*): from before the limits
std::string plain(const std::string &raw) {
    std::string s, out;
    for (size_t i = 0; i < raw.size(); ++i) {
        const auto end = raw[i] == '\\' ? raw.find('\\', i + 1) : std::string::npos;
        if (end != std::string::npos) i = end; else s += (unsigned char)raw[i] < 0x20 || raw[i] == '|' ? ' ' : raw[i];
    }
    for (char c : s) if (c != ' ' || (!out.empty() && out.back() != ' ')) out += c;
    const auto a = std::find_if(out.begin(), out.end(), [](unsigned char c) { return wordy(c) || c == '('; });
    const auto b = std::find_if(out.rbegin(), out.rend(), [](unsigned char c) { return wordy(c) || std::string(")%+\"'?!.").find(char(c)) != std::string::npos; }).base();
    if (std::none_of(out.begin(), out.end(), [](unsigned char c) { return wordy(c); })) return "";      // ") (" would end before it begins
    // "-2", "<=100" and ".5" are not a ruler before a word.
    auto from = a;
    auto before = [&](const char *any) { return from != out.begin() && std::string(any).find(*(from - 1)) != std::string::npos; };
    if (std::isdigit((unsigned char)*a)) {
        if (before(".")) --from;
        if (before("=")) --from;
        if (before("+-<>")) --from;
        if (from != a && before(".-=+<>")) from = a;
    }
    return std::string(from, b);
}

// One comparison: "a/b:1", "a/b:>0.5", "a/b:10|20", "a/b:{c/d}", or "{a/b} == 1" as newer files
// have it. "" is added to "when" for none; false: CheckDeck cannot ask that.
bool side(const std::string &s, std::string &out) {
    out = trim(s);
    if (out.size() > 2 && out[0] == '{' && out.back() == '}') out = trim(out.substr(1, out.size() - 2));
    return !out.empty() && out.find_first_of("{}()*+|&,: ") == std::string::npos && (out.find('/') == std::string::npos || out.find("//") == std::string::npos);
}
// NOLINTNEXTLINE(readability-function-*): from before the limits
bool comparison(const std::string &text, std::vector<std::string> &when) {
    const std::string s = trim(text);
    std::string a, b, op = "=";
    auto add = [&](const std::string &how, const std::string &what) {
        std::string to;
        Condition c;
        if (!side(what, to)) return false;
        const std::string line = a + " " + how + " " + to;
        if (!parseCondition(line, c) || (c.a.name.empty() && c.b.name.empty())) return false;
        when.push_back(line);
        return true;
    };
    auto takeOp = [&](std::string &v) {
        op = "=";
        for (const char *o : {">=", "<=", "==", "!=", ">", "<", "=", "!"}) if (v.compare(0, std::string(o).size(), o) == 0) {
            op = std::string(o) == "==" ? "=" : std::string(o) == "!" ? "!=" : o;
            v = trim(v.substr(std::string(o).size()));
            return;
        }
    };
    if (!s.empty() && s[0] == '{') {
        const auto end = s.find('}');
        if (end == std::string::npos || !side(s.substr(0, end + 1), a)) return false;
        b = trim(s.substr(end + 1));
        if (b.empty() || std::string("=!<>").find(b[0]) == std::string::npos) return false;
        takeOp(b);
        return add(op, b);
    }
    const auto colon = s.find(':');
    if (colon == std::string::npos || !side(s.substr(0, colon), a)) return false;
    b = trim(s.substr(colon + 1));
    // "+>", "-<" and "><" ask how much it moved, "10:20" whether it went past both.
    if (b.compare(0, 2, "+>") == 0 || b.compare(0, 2, "-<") == 0 || b.compare(0, 2, "><") == 0) return false;
    const auto bar = b.find('|');
    if (bar != std::string::npos) return add(">=", b.substr(0, bar)) && add("<=", b.substr(bar + 1));
    takeOp(b);
    return add(op, b);
}

std::string unwrapped(std::string s) {            // "((x))" is x, "(x)&&(y)" stays
    for (s = trim(s); s.size() > 1 && s[0] == '(' && s.back() == ')'; s = trim(s.substr(1, s.size() - 2))) {
        int deep = 0;
        for (size_t i = 0; i + 1 < s.size(); ++i) if ((deep += s[i] == '(' ? 1 : s[i] == ')' ? -1 : 0) == 0) return s;
    }
    return s;
}

// All of several, or nothing: half a condition would tick too early.
bool conditions(const std::string &text, std::vector<std::string> &when, int depth = 0) {
    if (text.size() > 1000) return false;          // nobody writes that, and it would take long to read
    const std::string s = unwrapped(text);
    if (s.find("||") != std::string::npos || depth > 20) return false;
    int deep = 0;
    size_t from = 0;
    bool several = false;
    for (size_t i = 0; i + 1 < s.size(); ++i) {
        deep += s[i] == '(' ? 1 : s[i] == ')' ? -1 : 0;
        if (deep || s[i] != '&' || s[i + 1] != '&') continue;
        if (!conditions(s.substr(from, i - from), when, depth + 1)) return false;
        several = true;
        from = ++i + 1;
    }
    return several ? conditions(s.substr(from), when, depth + 1) : comparison(s, when);
}

struct Entry { std::string text, action, condition; };

// "Battery|ON:a/b:1", "Battery:a/b:1", "Battery:ON" or only "Battery".
Entry entry(const std::string &s) {
    Entry e;
    const auto bar = s.find('|'), first = s.find(':');
    // In "Fuel:a/b:10|20" the bar belongs to the condition, in "Oil/fuel|CHECK" to the item.
    const bool two = bar != std::string::npos && (first > bar || s.substr(first, bar - first).find('/') == std::string::npos);
    const auto colon = two ? s.find(':', bar) : first;
    e.text = plain(s.substr(0, two ? bar : colon));
    if (two) e.action = plain(s.substr(bar + 1, colon == std::string::npos ? colon : colon - bar - 1));
    if (colon == std::string::npos) return e;
    const std::string rest = trim(s.substr(colon + 1));
    if (rest.find('/') != std::string::npos && rest.find(':') != std::string::npos) e.condition = rest[0] == ':' ? trim(rest.substr(1)) : rest;
    else if (!two) e.action = plain(rest);
    return e;
}

bool apart(const std::string &section) {          // for when it goes wrong, not a part of every flight
    const std::string s = lower(section);
    for (const char *w : {"emergenc", "abnormal", "non-normal", "non normal"}) if (s.find(w) != std::string::npos) return true;
    return false;
}

} // namespace

// NOLINTNEXTLINE(readability-function-*): from before the limits
bool importXchecklist(const std::string &clist, const std::string &name, const std::string &acf, Imported &out, std::string &error) {
    Imported r;
    r.text = "checkdeck 1\n# Made from a checklist for Xchecklist. What CheckDeck could not ask the aircraft is in the comments.\nname: " + name + "\naircraft: " + acf + "\n";
    std::string section = "Checklist", heading;
    bool open = false;          // the section has its line
    std::istringstream in(clist.compare(0, 3, "\xEF\xBB\xBF") == 0 ? clist.substr(3) : clist);
    for (std::string line; std::getline(in, line);) {
        line = trim(line);
        if (!line.empty() && line[0] == '@') line = trim(line.substr(1));
        const auto colon = line.find(':');
        if (line.empty() || line[0] == '#' || colon == std::string::npos) continue;
        const std::string kind = lower(trim(line.substr(0, colon))), rest = trim(line.substr(colon + 1));
        if (kind == "sw_checklist") {
            const auto menu = rest.find(':');
            section = plain(rest.substr(0, menu));
            if (section.empty() && menu != std::string::npos) section = plain(rest.substr(menu + 1));
            if (section.empty()) section = "Checklist";
            heading.clear();
            open = false;
        } else if (kind == "sw_itemvoid" || kind == "sw_itemvoid_c" || kind == "sw_remark") {
            const std::string text = plain(rest);
            if (!text.empty()) heading = text;                       // the last one before an item is its heading
        } else if (kind == "sw_item" || kind == "sw_item_c" || kind == "sw_iteminfo" || kind == "sw_iteminfo_c") {
            const Entry e = entry(rest);
            if (e.text.empty()) continue;
            if (!open) r.text += "\n[" + section + "]\n" + (apart(section) ? "group: Emergencies\n" : "");
            if (!heading.empty()) r.text += "-- " + heading + " --\n";
            heading.clear();
            // "group: x" as the first thing under a section would mean something else.
            std::string text = e.text;
            if (!open && (lower(text).compare(0, 5, "group") == 0 || lower(text).compare(0, 8, "only for") == 0)) std::replace(text.begin(), text.end(), ':', ' ');
            open = true;
            r.text += text + (e.action.empty() ? "" : " | " + e.action) + "\n";
            ++r.items;
            std::vector<std::string> when;
            if (e.condition.empty()) continue;
            if (conditions(e.condition, when)) {
                for (const auto &w : when) r.text += "  when: " + w + "\n";
                ++r.linked;
            } else {
                r.text += "  # Xchecklist: " + e.condition + "\n";
                ++r.left;
            }
        }
    }
    Profile p;
    if (!r.items) { error = "There are no items in that file."; return false; }
    if (!parseProfile(r.text, p, error)) return false;
    if (int(p.items.size()) != r.items || p.problemCount) { error = "That file could not be read right."; return false; }
    out = std::move(r);
    return true;
}
