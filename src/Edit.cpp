#include "Edit.h"
#include "Lines.h"

#include <algorithm>
#include <sstream>
#include <utility>

namespace {

constexpr int kNew = 1 << 30;              // the number of an item that was not there before
const char *const kNoItem = "That item is not there any more.";

// What was asked for: "move 12 -1", and the lines after it.
struct Change { std::string verb; int a = -1, b = -1; std::vector<std::string> text; };      // a, b: stay so when there is no number
struct Place { size_t list = 0, part = 0; };

Change readChange(const std::string &change) {
    Change c;
    std::string first;
    std::istringstream asked(change);
    std::getline(asked, first);
    std::istringstream words(first);
    words >> c.verb;
    for (int *n : {&c.a, &c.b}) {
        int v = 0;
        if (!(words >> v)) break;
        *n = std::clamp(v, -1000000, 1000000);
    }
    for (std::string l; std::getline(asked, l);) c.text.push_back(l);
    if (c.text.empty()) c.text.push_back("");
    return c;
}

std::string goodName(const std::string &s) {          // empty: it is one
    const std::string t = trimmed(s);
    if (trimmed(t.substr(0, t.find('|'))).empty()) return "Give it a name.";
    if (t[0] == '#' || t[0] == '[' || t.compare(0, 2, "--") == 0) return "A name cannot start with # or [ or --.";
    return "";
}

// The item's own lines, new. Comments between them stay.
void setItem(Part &p, const std::vector<std::string> &text) {
    std::vector<Line> out;
    for (const auto &l : p.lines) {
        if (l.item >= 0) {
            out.push_back({trimmed(text[0]), l.item});
            for (size_t i = 1; i < text.size(); ++i) if (!trimmed(text[i]).empty()) out.push_back({"  " + trimmed(text[i])});
        } else if (!indented(l.text) || trimmed(l.text).empty() || trimmed(l.text)[0] == '#') out.push_back(l);
    }
    p.lines = out;
}

void setHead(List &l, const std::vector<std::string> &text) {
    std::vector<Line> out;
    for (const auto &x : l.head) {
        const std::string t = trimmed(x.text);
        if (!t.empty() && t[0] == '[') {
            out.push_back({"[" + trimmed(text[0]) + "]"});
            if (text.size() > 1 && !trimmed(text[1]).empty()) out.push_back({trimmed(text[1])});
        } else if (!isKey(t, "group") && !isKey(t, "only for")) out.push_back(x);
    }
    l.head = out;
}

std::vector<std::string> splitChoices(const std::string &s) {
    std::vector<std::string> out;
    std::istringstream in(s);
    for (std::string c; std::getline(in, c, '|');) if (!trimmed(c).empty()) out.push_back(trimmed(c));
    return out;
}

// A line at the top of the file: changed, added after the others, or (nothing in it) taken out.
void setTop(std::vector<Line> &top, const std::string &key, const std::string &value) {
    size_t after = 0;
    for (size_t i = 0; i < top.size(); ++i) {
        const std::string t = trimmed(top[i].text);
        if (isKey(t, key)) {
            if (value.empty()) top.erase(top.begin() + long(i)); else top[i].text = key + ": " + value;
            return;
        }
        if (!t.empty() && t[0] != '#' && (key != "name" || !after)) after = i + 1;
    }
    if (!value.empty()) top.insert(top.begin() + long(after), Line{key + ": " + value});
}

// Which choice a section is for goes along with a choice's new name.
bool setChoices(Doc &d, const std::vector<std::string> &old, const std::vector<std::string> &now, std::string &error) {
    std::string all;
    for (const auto &c : now) {
        if (std::count(now.begin(), now.end(), c) > 1) { error = "\"" + c + "\" is there twice."; return false; }
        all += (all.empty() ? "" : " | ") + c;
    }
    setTop(d.top, "choices", all);
    for (auto &l : d.lists) for (auto &h : l.head) {
        if (!isKey(trimmed(h.text), "only for")) continue;
        const std::string v = valueOf(h.text);
        const size_t k = size_t(std::find(old.begin(), old.end(), v) - old.begin());
        if (now.size() == old.size() && k < now.size()) h.text = "only for: " + now[k];
        else if (std::find(now.begin(), now.end(), v) == now.end()) {
            error = "Some sections are only for \"" + v + "\". Change those first.";
            return false;
        }
    }
    return true;
}

// Moves one of them past so many others, as far as there are any.
template <class Any> void moveBy(std::vector<Any> &all, size_t which, int by) {
    const long from = long(which), to = std::clamp(from + by, 0L, long(all.size()) - 1);
    const auto a = all.begin();
    if (to > from) std::rotate(a + from, a + from + 1, a + to + 1);
    else std::rotate(a + to, a + from, a + from + 1);
}

bool endsBlank(const std::vector<Line> &lines) { return !lines.empty() && trimmed(lines.back().text).empty(); }

// ---- what each change does. False, with what is wrong in "error", when it cannot.

bool changeItem(Doc &d, Place at, const Change &c, std::string &) {
    Part &p = d.lists[at.list].parts[at.part];
    setItem(p, c.text);
    p.about = true;
    return true;
}

bool changeHeading(Doc &d, Place at, const Change &c, std::string &) {
    auto &parts = d.lists[at.list].parts;
    const auto here = parts.begin() + long(at.part);
    const auto from = c.text[0].find_first_not_of("- \t"), to = c.text[0].find_last_not_of("- \t");
    const std::string h = from == std::string::npos ? "" : "-- " + c.text[0].substr(from, to - from + 1) + " --";
    here->about = true;
    const bool has = at.part > 0 && !(here - 1)->isItem;
    if (has && h.empty()) parts.erase(here - 1);
    else if (has) { for (auto &l : (here - 1)->lines) if (startsWith(trimmed(l.text), "--")) l.text = h; }
    else if (!h.empty()) { Part n; n.lines.push_back({h}); parts.insert(here, n); }
    return true;
}

bool addItem(Doc &d, Place at, const Change &c, std::string &error) {
    auto &parts = d.lists[at.list].parts;
    size_t where = parts.size();
    if (c.b >= 0) {
        Place after;
        if (!findItem(d, c.b, after.list, after.part) || after.list != at.list) { error = kNoItem; return false; }
        where = after.part + 1;
    }
    Part n;
    n.isItem = n.about = true;
    n.lines.push_back({"", kNew});
    setItem(n, c.text);
    parts.insert(parts.begin() + long(where), n);
    return true;
}

bool removeItem(Doc &d, Place at, const Change &, std::string &) {
    auto &parts = d.lists[at.list].parts;
    const size_t p = at.part;
    parts.erase(parts.begin() + long(p));
    // A heading with nothing under it any more goes too.
    if (p > 0 && !parts[p - 1].isItem && (p == parts.size() || !parts[p].isItem)) parts.erase(parts.begin() + long(p) - 1);
    d.lists[at.list].about = true;
    return true;
}

bool moveItem(Doc &d, Place at, const Change &c, std::string &) {
    auto &parts = d.lists[at.list].parts;
    parts[at.part].about = true;
    moveBy(parts, at.part, c.b);
    return true;
}

bool changeList(Doc &d, Place at, const Change &c, std::string &) {
    setHead(d.lists[at.list], c.text);
    d.lists[at.list].about = true;
    return true;
}

bool addList(Doc &d, Place, const Change &c, std::string &) {
    List n;
    n.about = true;
    n.head.push_back({"["});
    setHead(n, c.text);
    n.tail.push_back({""});
    const size_t at = c.a < 0 || c.a >= int(d.lists.size()) ? d.lists.size() : size_t(c.a) + 1;
    if (at) {
        List &up = d.lists[at - 1];         // a blank line between them, as between the others
        if (!endsBlank(!up.tail.empty() ? up.tail : !up.parts.empty() ? up.parts.back().lines : up.head)) up.tail.push_back({""});
    }
    d.lists.insert(d.lists.begin() + long(at), n);
    return true;
}

bool removeList(Doc &d, Place at, const Change &, std::string &) {
    d.lists.erase(d.lists.begin() + long(at.list));
    if (!d.lists.empty()) d.lists[std::min(at.list, d.lists.size() - 1)].about = true;
    return true;
}

bool moveList(Doc &d, Place at, const Change &c, std::string &) {
    d.lists[at.list].about = true;
    if (!endsBlank(d.lists.back().tail)) d.lists.back().tail.push_back({""});
    moveBy(d.lists, at.list, c.b);
    return true;
}

bool changeAbout(Doc &d, Place, const Change &c, std::string &error) {
    std::vector<std::string> old;
    for (const auto &l : d.top) if (isKey(trimmed(l.text), "choices")) old = splitChoices(valueOf(l.text));
    for (const auto &t : c.text) {
        if (isKey(t, "name")) setTop(d.top, "name", valueOf(t));
        if (isKey(t, "aircraft")) setTop(d.top, "aircraft", valueOf(t));
        if (isKey(t, "choices") && !setChoices(d, old, splitChoices(valueOf(t)), error)) return false;
    }
    return true;
}

enum class On { Item, Section, Neither };          // what its first number is
struct Verb { const char *name; On on; bool named; bool (*act)(Doc &, Place, const Change &, std::string &); };     // named: its text starts with a name
const Verb kVerbs[] = {
    {"item", On::Item, true, changeItem},
    {"heading", On::Item, false, changeHeading},
    {"add", On::Section, true, addItem},
    {"remove", On::Item, false, removeItem},
    {"move", On::Item, false, moveItem},
    {"list", On::Section, true, changeList},
    {"add_list", On::Neither, true, addList},
    {"remove_list", On::Section, false, removeList},
    {"move_list", On::Section, false, moveList},
    {"about", On::Neither, false, changeAbout},
};

bool apply(Doc &d, const Change &c, std::string &error) {
    const auto v = std::find_if(std::begin(kVerbs), std::end(kVerbs), [&](const Verb &x) { return c.verb == x.name; });
    if (v == std::end(kVerbs)) { error = "CheckDeck does not know how to do that: " + c.verb; return false; }
    Place at;
    if (v->on == On::Item && !findItem(d, c.a, at.list, at.part)) { error = kNoItem; return false; }
    if (v->on == On::Section) {
        if (c.a < 0 || c.a >= int(d.lists.size())) { error = "That section is not there any more."; return false; }
        at.list = size_t(c.a);
    }
    if (v->named) {
        error = goodName(c.text[0]);
        if (!error.empty()) return false;
    }
    return v->act(d, at, c, error);
}

// ---- and whether the file is right after it

// The numbers in a change are parseProfile's. Were an item another one here, the wrong line would go.
bool sameItems(const Doc &d, const Profile &p) {
    return d.lists.size() == p.sections.size() && d.at.size() == p.items.size() &&
        std::equal(d.at.begin(), d.at.end(), p.items.begin(), [](int line, const Item &i) { return line == i.line; });
}

// A mistake that was in the file may stay in it. A new one is not written.
const Problem *newProblem(const Profile &old, const Profile &now) {
    auto times = [](const Profile &p, const std::string &t) { return std::count_if(p.problems.begin(), p.problems.end(), [&](const Problem &x) { return x.text == t; }); };
    for (auto x = now.problems.rbegin(); x != now.problems.rend(); ++x)
        if (times(now, x->text) > times(old, x->text) || now.problemCount > old.problemCount) return &*x;
    return nullptr;
}

// What the change was about, by its new number. Returns how many items there are.
size_t findAbout(const Doc &d, Edited &out) {
    int item = 0;
    for (size_t l = 0; l < d.lists.size(); ++l) {
        if (d.lists[l].about) out.section = int(l);
        for (const auto &p : d.lists[l].parts) {
            if (p.about) { out.section = int(l); out.item = item; }
            item += p.isItem;
        }
    }
    return size_t(item);
}

bool readsBack(const Profile &old, Edited &out, std::string &error) {
    if (!parseProfile(out.text, out.profile, error)) {
        if (error.find("no items") != std::string::npos) error = "A checklist file needs one item at least.";
        return false;
    }
    if (const Problem *x = newProblem(old, out.profile)) {
        error = "line " + std::to_string(x->line) + ": " + x->text;
        return false;
    }
    return true;
}

bool finish(const Doc &d, const Profile &old, const char *lineEnd, Edited &out, std::string &error) {
    const std::vector<Line> all = writeLines(d);
    for (const auto &l : all) out.text += l.text + lineEnd;
    if (!readsBack(old, out, error)) return false;
    for (const auto &i : out.profile.items) {
        const int had = all[size_t(i.line) - 1].item;
        out.was.push_back(had == kNew ? -1 : had);
    }
    // Something that reads as a different kind of line ("group: x" as the first item).
    if (findAbout(d, out) != out.profile.items.size() || d.lists.size() != out.profile.sections.size()) {
        error = "That name means something else in a checklist file. Try other words.";
        return false;
    }
    return true;
}

} // namespace

bool edit(const std::string &file, const std::string &change, Edited &out, std::string &error) {
    const char *const lineEnd = file.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    const Change asked = readChange(change);
    std::vector<std::string> lines;
    std::istringstream in(file);
    for (std::string l; std::getline(in, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        lines.push_back(l);
    }
    Doc d = readLines(lines);
    Profile old;
    std::string none;
    if (parseProfile(file, old, none) && !sameItems(d, old)) {
        error = "CheckDeck cannot change this file safely. Please use a text editor.";
        return false;
    }
    Edited e;
    if (!apply(d, asked, error) || !finish(d, old, lineEnd, e, error)) return false;
    out = std::move(e);
    return true;
}

std::string newFile(const std::string &name, const std::string &acf) {
    return "checkdeck 1\nname: " + name + "\naircraft: " + acf + "\n\n[Before start]\nParking brake | SET\n";
}
