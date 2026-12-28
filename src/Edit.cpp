#include "Edit.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>

namespace {

struct Line { std::string text; int item = -1; };          // item: its number, when it is one
struct Part { std::vector<Line> lines; bool isItem = false; bool about = false; };   // an item or a heading, with the comments right above it
struct List { std::vector<Line> head, tail; std::vector<Part> parts; bool about = false; };
struct Doc { std::vector<Line> top; std::vector<List> lists; std::vector<int> at; };      // at: the line of each item in the file

std::string trim(const std::string &s) {
    const auto a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
bool starts(const std::string &s, const char *with) {
    const std::string w = with;
    if (s.size() < w.size()) return false;
    for (size_t i = 0; i < w.size(); ++i) if (std::tolower((unsigned char)s[i]) != w[i]) return false;
    return true;
}
bool isKey(const std::string &line, const std::string &key) {
    return starts(line, key.c_str()) && trim(line.substr(key.size())).substr(0, 1) == ":";
}
std::string valueOf(const std::string &line) { return trim(line.substr(line.find(':') + 1)); }
bool indented(const std::string &s) { return !s.empty() && (s[0] == ' ' || s[0] == '\t'); }

// Comments right above something belong to it; a blank line ends that.
std::vector<Line> takeLead(std::vector<Line> &loose) {
    auto i = loose.end();
    while (i != loose.begin() && !trim((i - 1)->text).empty()) --i;
    std::vector<Line> lead(i, loose.end());
    loose.erase(i, loose.end());
    return lead;
}
void append(std::vector<Line> &to, const std::vector<Line> &from) { to.insert(to.end(), from.begin(), from.end()); }

// NOLINTNEXTLINE(readability-function-*): from before the limits
Doc read(const std::vector<std::string> &lines) {
    Doc d;
    std::vector<Line> loose;           // comments and blank lines: whose they are shows later
    int items = 0;
    // What comes before the present line, that is not its own, goes to what was before it.
    auto before = [&]() -> std::vector<Line> & {
        if (d.lists.empty()) return d.top;
        List &l = d.lists.back();
        return l.parts.empty() ? l.head : l.parts.back().lines;
    };
    int n = 0;
    for (const auto &raw : lines) {
        ++n;
        const std::string t = trim(raw);
        if (t.empty() || t[0] == '#') { loose.push_back({raw}); continue; }
        if (t[0] == '[') {
            std::vector<Line> lead = takeLead(loose);
            if (d.lists.empty()) append(d.top, loose); else append(d.lists.back().tail, loose);
            loose.clear();
            List l;
            l.head = lead;
            l.head.push_back({raw});
            d.lists.push_back(l);
            continue;
        }
        // About the section as long as it has no item, also below a heading: as parseProfile sees it.
        if (!d.lists.empty() && !indented(raw) && (isKey(t, "group") || isKey(t, "only for"))) {
            List &l = d.lists.back();
            if (std::none_of(l.parts.begin(), l.parts.end(), [](const Part &p) { return p.isItem; })) {
                append(before(), loose);
                loose.clear();
                l.head.push_back({raw});
                continue;
            }
        }
        if (d.lists.empty() || indented(raw)) {
            append(before(), loose);
            loose.clear();
            before().push_back({raw});
            continue;
        }
        std::vector<Line> lead = takeLead(loose);
        append(before(), loose);
        loose.clear();
        Part p;
        p.lines = lead;
        p.isItem = t.compare(0, 2, "--") != 0;
        p.lines.push_back({raw, p.isItem ? items++ : -1});
        if (p.isItem) d.at.push_back(n);
        d.lists.back().parts.push_back(p);
    }
    if (d.lists.empty()) append(d.top, loose); else append(d.lists.back().tail, loose);
    return d;
}

std::vector<Line> write(const Doc &d) {
    std::vector<Line> out = d.top;
    for (const auto &l : d.lists) {
        append(out, l.head);
        for (const auto &p : l.parts) append(out, p.lines);
        append(out, l.tail);
    }
    return out;
}

bool find(Doc &d, int item, size_t &list, size_t &part) {
    for (list = 0; list < d.lists.size(); ++list)
        for (part = 0; part < d.lists[list].parts.size(); ++part)
            for (const auto &l : d.lists[list].parts[part].lines)
                if (item >= 0 && l.item == item) return true;
    return false;
}

std::string goodName(const std::string &s) {          // empty: it is one
    const std::string t = trim(s);
    if (trim(t.substr(0, t.find('|'))).empty()) return "Give it a name.";
    if (t[0] == '#' || t[0] == '[' || t.compare(0, 2, "--") == 0) return "A name cannot start with # or [ or --.";
    return "";
}

// The item's own lines, new. Comments between them stay.
void setItem(Part &p, const std::vector<std::string> &text) {
    std::vector<Line> out;
    for (const auto &l : p.lines) {
        if (l.item >= 0) {
            out.push_back({trim(text[0]), l.item});
            for (size_t i = 1; i < text.size(); ++i) if (!trim(text[i]).empty()) out.push_back({"  " + trim(text[i])});
        } else if (!indented(l.text) || trim(l.text).empty() || trim(l.text)[0] == '#') out.push_back(l);
    }
    p.lines = out;
}

void setHead(List &l, const std::vector<std::string> &text) {
    std::vector<Line> out;
    for (const auto &x : l.head) {
        const std::string t = trim(x.text);
        if (!t.empty() && t[0] == '[') {
            out.push_back({"[" + trim(text[0]) + "]"});
            if (text.size() > 1 && !trim(text[1]).empty()) out.push_back({trim(text[1])});
        } else if (!isKey(t, "group") && !isKey(t, "only for")) out.push_back(x);
    }
    l.head = out;
}

std::vector<std::string> splitChoices(const std::string &s) {
    std::vector<std::string> out;
    std::istringstream in(s);
    for (std::string c; std::getline(in, c, '|');) if (!trim(c).empty()) out.push_back(trim(c));
    return out;
}

// A line at the top of the file: changed, added after the others, or (nothing in it) taken out.
void setTop(std::vector<Line> &top, const std::string &key, const std::string &value) {
    size_t after = 0;
    for (size_t i = 0; i < top.size(); ++i) {
        const std::string t = trim(top[i].text);
        if (isKey(t, key)) {
            if (value.empty()) top.erase(top.begin() + long(i)); else top[i].text = key + ": " + value;
            return;
        }
        if (!t.empty() && t[0] != '#' && (key != "name" || !after)) after = i + 1;
    }
    if (!value.empty()) top.insert(top.begin() + long(after), Line{key + ": " + value});
}

// NOLINTNEXTLINE(readability-function-*): from before the limits
bool setAbout(Doc &d, const std::vector<std::string> &text, std::string &error) {
    std::vector<std::string> old, now;
    for (const auto &l : d.top) if (isKey(trim(l.text), "choices")) old = splitChoices(valueOf(l.text));
    for (const auto &t : text) {
        if (isKey(t, "name")) setTop(d.top, "name", valueOf(t));
        if (isKey(t, "aircraft")) setTop(d.top, "aircraft", valueOf(t));
        if (!isKey(t, "choices")) continue;
        now = splitChoices(valueOf(t));
        std::string all;
        for (const auto &c : now) {
            if (std::count(now.begin(), now.end(), c) > 1) { error = "\"" + c + "\" is there twice."; return false; }
            all += (all.empty() ? "" : " | ") + c;
        }
        setTop(d.top, "choices", all);
        for (auto &l : d.lists) for (auto &h : l.head) {
            if (!isKey(trim(h.text), "only for")) continue;
            const std::string v = valueOf(h.text);
            const size_t k = size_t(std::find(old.begin(), old.end(), v) - old.begin());
            if (now.size() == old.size() && k < now.size()) h.text = "only for: " + now[k];
            else if (std::find(now.begin(), now.end(), v) == now.end()) {
                error = "Some sections are only for \"" + v + "\". Change those first.";
                return false;
            }
        }
    }
    return true;
}

} // namespace

// NOLINTNEXTLINE(readability-function-*): from before the limits
bool edit(const std::string &file, const std::string &change, Edited &out, std::string &error) {
    std::vector<std::string> lines, text;
    const bool crlf = file.find("\r\n") != std::string::npos;
    std::istringstream in(file), asked(change);
    for (std::string l; std::getline(in, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        lines.push_back(l);
    }
    std::string verb, first;
    int a = -1, b = -1;                       // stay so when there is no number
    std::getline(asked, first);
    std::istringstream words(first);
    words >> verb;
    for (int *n : {&a, &b}) {
        int v = 0;
        if (!(words >> v)) break;
        *n = std::clamp(v, -1000000, 1000000);
    }
    for (std::string l; std::getline(asked, l);) text.push_back(l);
    if (text.empty()) text.push_back("");

    Doc d = read(lines);
    size_t s = 0, p = 0;
    // The numbers in a change are parseProfile's. Were an item another one here, the wrong line would go.
    Profile old;
    std::string none;
    if (parseProfile(file, old, none) && (d.lists.size() != old.sections.size() || d.at.size() != old.items.size() ||
        !std::equal(d.at.begin(), d.at.end(), old.items.begin(), [](int n, const Item &i) { return n == i.line; }))) {
        error = "CheckDeck cannot change this file safely. Please use a text editor.";
        return false;
    }
    const bool onItem = verb == "item" || verb == "heading" || verb == "remove" || verb == "move";
    const bool onList = verb == "list" || verb == "remove_list" || verb == "move_list" || verb == "add";
    if (onItem && !find(d, a, s, p)) { error = "That item is not there any more."; return false; }
    if (onList && (a < 0 || a >= int(d.lists.size()))) { error = "That section is not there any more."; return false; }
    if (verb == "item" || verb == "add" || verb == "list" || verb == "add_list") {
        error = goodName(text[0]);
        if (!error.empty()) return false;
    }

    if (verb == "item") {
        setItem(d.lists[s].parts[p], text);
        d.lists[s].parts[p].about = true;
    } else if (verb == "heading") {
        auto &parts = d.lists[s].parts;
        const auto from = text[0].find_first_not_of("- \t"), to = text[0].find_last_not_of("- \t");
        const std::string h = from == std::string::npos ? "" : "-- " + text[0].substr(from, to - from + 1) + " --";
        parts[p].about = true;
        const bool has = p > 0 && !parts[p - 1].isItem;
        if (has && h.empty()) parts.erase(parts.begin() + long(p) - 1);
        else if (has) { for (auto &l : parts[p - 1].lines) if (starts(trim(l.text), "--")) l.text = h; }
        else if (!h.empty()) { Part n; n.lines.push_back({h}); parts.insert(parts.begin() + long(p), n); }
    } else if (verb == "add") {
        auto &parts = d.lists[size_t(a)].parts;
        Part n;
        n.isItem = n.about = true;
        n.lines.push_back({"", 1 << 30});
        setItem(n, text);
        size_t at = parts.size(), l = 0;
        if (b >= 0) {
            if (!find(d, b, l, p) || int(l) != a) { error = "That item is not there any more."; return false; }
            at = p + 1;
        }
        parts.insert(parts.begin() + long(at), n);
    } else if (verb == "remove") {
        auto &parts = d.lists[s].parts;
        parts.erase(parts.begin() + long(p));
        // A heading with nothing under it any more goes too.
        if (p > 0 && !parts[p - 1].isItem && (p == parts.size() || !parts[p].isItem)) parts.erase(parts.begin() + long(p) - 1);
        d.lists[s].about = true;
    } else if (verb == "move") {
        auto &parts = d.lists[s].parts;
        parts[p].about = true;
        const long to = std::clamp(long(p) + b, 0L, long(parts.size()) - 1);
        if (to > long(p)) std::rotate(parts.begin() + long(p), parts.begin() + long(p) + 1, parts.begin() + to + 1);
        else std::rotate(parts.begin() + to, parts.begin() + long(p), parts.begin() + long(p) + 1);
    } else if (verb == "list") {
        setHead(d.lists[size_t(a)], text);
        d.lists[size_t(a)].about = true;
    } else if (verb == "add_list") {
        List n;
        n.about = true;
        n.head.push_back({"["});
        setHead(n, text);
        n.tail.push_back({""});
        const size_t at = a < 0 || a >= int(d.lists.size()) ? d.lists.size() : size_t(a) + 1;
        if (at) {
            List &up = d.lists[at - 1];     // a blank line between them, as between the others
            const Line &end = !up.tail.empty() ? up.tail.back() : !up.parts.empty() ? up.parts.back().lines.back() : up.head.back();
            if (!trim(end.text).empty()) up.tail.push_back({""});
        }
        d.lists.insert(d.lists.begin() + long(at), n);
    } else if (verb == "remove_list") {
        d.lists.erase(d.lists.begin() + a);
        if (!d.lists.empty()) d.lists[std::min(size_t(a), d.lists.size() - 1)].about = true;
    } else if (verb == "move_list") {
        auto &l = d.lists;
        l[size_t(a)].about = true;
        const long to = std::clamp(long(a) + b, 0L, long(l.size()) - 1);
        if (l.back().tail.empty() || !trim(l.back().tail.back().text).empty()) l.back().tail.push_back({""});
        if (to > a) std::rotate(l.begin() + a, l.begin() + a + 1, l.begin() + to + 1);
        else std::rotate(l.begin() + to, l.begin() + a, l.begin() + a + 1);
    } else if (verb == "about") {
        if (!setAbout(d, text, error)) return false;
    } else { error = "CheckDeck does not know how to do that: " + verb; return false; }

    const std::vector<Line> all = write(d);
    Edited e;
    for (const auto &l : all) e.text += l.text + (crlf ? "\r\n" : "\n");
    if (!parseProfile(e.text, e.profile, error)) {
        if (e.profile.items.empty() && error.find("no items") != std::string::npos) error = "A checklist file needs one item at least.";
        return false;
    }
    // A mistake that was in the file may stay in it. A new one is not written.
    auto times = [](const Profile &q, const std::string &t) { return std::count_if(q.problems.begin(), q.problems.end(), [&](const Problem &x) { return x.text == t; }); };
    for (auto x = e.profile.problems.rbegin(); x != e.profile.problems.rend(); ++x) {
        if (times(e.profile, x->text) <= times(old, x->text) && e.profile.problemCount <= old.problemCount) continue;
        error = "line " + std::to_string(x->line) + ": " + x->text;
        return false;
    }
    for (const auto &i : e.profile.items) {
        const int had = all[size_t(i.line) - 1].item;
        e.was.push_back(had == 1 << 30 ? -1 : had);
    }
    int item = 0;
    size_t count = 0;
    for (size_t l = 0; l < d.lists.size(); ++l) {
        if (d.lists[l].about) e.section = int(l);
        for (const auto &q : d.lists[l].parts) {
            if (q.about) { e.section = int(l); e.item = item; }
            item += q.isItem;
            count += q.isItem;
        }
    }
    // Something that reads as a different kind of line ("group: x" as the first item).
    if (count != e.profile.items.size() || d.lists.size() != e.profile.sections.size()) {
        error = "That name means something else in a checklist file. Try other words.";
        return false;
    }
    out = std::move(e);
    return true;
}

std::string newFile(const std::string &name, const std::string &acf) {
    return "checkdeck 1\nname: " + name + "\naircraft: " + acf + "\n\n[Before start]\nParking brake | SET\n";
}
