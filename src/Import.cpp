#include "Import.h"
#include "Profile.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <utility>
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

// Without colours ("\red\Red item") and what lines things up: tabs, bars, several spaces.
std::string uncoloured(const std::string &raw) {
    std::string s, out;
    for (size_t i = 0; i < raw.size(); ++i) {
        const auto end = raw[i] == '\\' ? raw.find('\\', i + 1) : std::string::npos;
        if (end != std::string::npos) i = end; else s += (unsigned char)raw[i] < 0x20 || raw[i] == '|' ? ' ' : raw[i];
    }
    for (char c : s) if (c != ' ' || (!out.empty() && out.back() != ' ')) out += c;
    return out;
}

// Where a number starts, with what is before its first digit: "-2", "<=100" and ".5" are not a ruler before a word.
size_t numberStart(const std::string &s, size_t digit) {
    size_t from = digit;
    const auto before = [&](const char *any) { return from > 0 && std::string(any).find(s[from - 1]) != std::string::npos; };
    if (before(".")) --from;
    if (before("=")) --from;
    if (before("+-<>")) --from;
    return from != digit && before(".-=+<>") ? digit : from;
}

// Only the words: also without rows of dots and rulers around them.
std::string plain(const std::string &raw) {
    const std::string s = uncoloured(raw);
    if (std::none_of(s.begin(), s.end(), wordy)) return "";      // ") (" would end before it begins
    const auto a = std::find_if(s.begin(), s.end(), [](unsigned char c) { return wordy(c) || c == '('; });
    const auto b = std::find_if(s.rbegin(), s.rend(), [](unsigned char c) { return wordy(c) || std::string(")%+\"'?!.").find(char(c)) != std::string::npos; }).base();
    const size_t first = size_t(a - s.begin()), from = std::isdigit((unsigned char)*a) ? numberStart(s, first) : first;
    return s.substr(from, size_t(b - s.begin()) - from);
}

// One comparison: "a/b:1", "a/b:>0.5", "a/b:10|20", "a/b:{c/d}", or "{a/b} == 1" as newer files
// have it. "" is added to "when" for none; false: CheckDeck cannot ask that.
bool side(const std::string &s, std::string &out) {
    out = trim(s);
    if (out.size() > 2 && out[0] == '{' && out.back() == '}') out = trim(out.substr(1, out.size() - 2));
    return !out.empty() && out.find_first_of("{}()*+|&,: ") == std::string::npos && (out.find('/') == std::string::npos || out.find("//") == std::string::npos);
}

// "a > b", if CheckDeck can ask that.
bool add(const std::string &a, const std::string &op, const std::string &b, std::vector<std::string> &when) {
    std::string to;
    Condition c;
    if (!side(b, to)) return false;
    const std::string line = a + " " + op + " " + to;
    if (!parseCondition(line, c) || (c.a.name.empty() && c.b.name.empty())) return false;
    when.push_back(line);
    return true;
}

// Takes ">=" and the like from the front of it, and says what we write for that. None: "=".
std::string takeOp(std::string &v) {
    for (const std::string o : {">=", "<=", "==", "!=", ">", "<", "=", "!"}) {
        if (v.compare(0, o.size(), o) != 0) continue;
        v = trim(v.substr(o.size()));
        return o == "==" ? "=" : o == "!" ? "!=" : o;
    }
    return "=";
}

// "{a/b} == 1"
bool newer(const std::string &s, std::vector<std::string> &when) {
    std::string a;
    const auto end = s.find('}');
    if (end == std::string::npos || !side(s.substr(0, end + 1), a)) return false;
    std::string b = trim(s.substr(end + 1));
    if (b.empty() || std::string("=!<>").find(b[0]) == std::string::npos) return false;
    const std::string op = takeOp(b);
    return add(a, op, b, when);
}

bool comparison(const std::string &text, std::vector<std::string> &when) {
    const std::string s = trim(text);
    if (!s.empty() && s[0] == '{') return newer(s, when);
    std::string a;
    const auto colon = s.find(':');
    if (colon == std::string::npos || !side(s.substr(0, colon), a)) return false;
    std::string b = trim(s.substr(colon + 1));
    // "+>", "-<" and "><" ask how much it moved, "10:20" whether it went past both.
    for (const char *moved : {"+>", "-<", "><"}) if (b.compare(0, 2, moved) == 0) return false;
    const auto bar = b.find('|');
    if (bar != std::string::npos) return add(a, ">=", b.substr(0, bar), when) && add(a, "<=", b.substr(bar + 1), when);
    const std::string op = takeOp(b);
    return add(a, op, b, when);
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

bool oneOf(const std::string &s, const std::vector<std::string> &these) { return std::find(these.begin(), these.end(), s) != these.end(); }
bool starts(const std::string &s, const std::string &with) { return s.compare(0, with.size(), with) == 0; }

class Importer {
public:
    Importer(const std::string &name, const std::string &acf) {
        out_.text = "checkdeck 1\n# Made from a checklist for Xchecklist. What CheckDeck could not ask the aircraft is in the comments.\nname: " + name + "\naircraft: " + acf + "\n";
    }
    void take(const std::string &raw);
    Imported &out() { return out_; }

private:
    void section(const std::string &rest);
    void item(const Entry &e);
    void condition(const std::string &text);

    Imported out_;
    std::string section_ = "Checklist", heading_;
    bool open_ = false;         // the section has its line
};

void Importer::section(const std::string &rest) {
    const auto menu = rest.find(':');
    section_ = plain(rest.substr(0, menu));
    if (section_.empty() && menu != std::string::npos) section_ = plain(rest.substr(menu + 1));
    if (section_.empty()) section_ = "Checklist";
    heading_.clear();
    open_ = false;
}

void Importer::item(const Entry &e) {
    if (e.text.empty()) return;
    std::string text = e.text;
    if (!open_) {
        out_.text += "\n[" + section_ + "]\n" + (apart(section_) ? "group: Emergencies\n" : "");
        // "group: x" as the first thing under a section would mean something else.
        if (starts(lower(text), "group") || starts(lower(text), "only for")) std::replace(text.begin(), text.end(), ':', ' ');
    }
    open_ = true;
    if (!heading_.empty()) out_.text += "-- " + heading_ + " --\n";
    heading_.clear();
    out_.text += text + (e.action.empty() ? "" : " | " + e.action) + "\n";
    ++out_.items;
    if (!e.condition.empty()) condition(e.condition);
}

void Importer::condition(const std::string &text) {
    std::vector<std::string> when;
    if (!conditions(text, when)) {
        out_.text += "  # Xchecklist: " + text + "\n";
        ++out_.left;
        return;
    }
    for (const auto &w : when) out_.text += "  when: " + w + "\n";
    ++out_.linked;
}

void Importer::take(const std::string &raw) {
    std::string line = trim(raw);
    if (!line.empty() && line[0] == '@') line = trim(line.substr(1));
    const auto colon = line.find(':');
    if (line.empty() || line[0] == '#' || colon == std::string::npos) return;
    const std::string kind = lower(trim(line.substr(0, colon))), rest = trim(line.substr(colon + 1));
    if (kind == "sw_checklist") {
        section(rest);
    } else if (oneOf(kind, {"sw_itemvoid", "sw_itemvoid_c", "sw_remark"})) {
        const std::string text = plain(rest);
        if (!text.empty()) heading_ = text;                      // the last one before an item is its heading
    } else if (oneOf(kind, {"sw_item", "sw_item_c", "sw_iteminfo", "sw_iteminfo_c"})) {
        item(entry(rest));
    }
}

} // namespace

bool importXchecklist(const std::string &clist, const std::string &name, const std::string &acf, Imported &out, std::string &error) {
    Importer all(name, acf);
    std::istringstream in(clist.compare(0, 3, "\xEF\xBB\xBF") == 0 ? clist.substr(3) : clist);
    for (std::string line; std::getline(in, line);) all.take(line);
    Imported &r = all.out();
    Profile p;
    if (!r.items) { error = "There are no items in that file."; return false; }
    if (!parseProfile(r.text, p, error)) return false;
    if (int(p.items.size()) != r.items || p.problemCount) { error = "That file could not be read right."; return false; }
    out = std::move(r);
    return true;
}
