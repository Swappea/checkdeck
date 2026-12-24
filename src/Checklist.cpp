#include "Checklist.h"
#include "Number.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace {

constexpr double kSettle = 0.5;       // a switch passing through a position does not count
constexpr double kTolerance = 0.005;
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
bool mayWrite(const std::string &dataref) {
    return dataref.compare(0, 4, "sim/") != 0 || dataref.compare(0, 13, "sim/graphics/") == 0;
}

bool holds(const Condition &c, const Reader &read, bool &known) {
    double a = c.a.number, b = c.b.number;
    if (!c.a.name.empty() && !read(c.a, a)) known = false;
    if (!c.b.name.empty() && !read(c.b, b)) known = false;
    switch (c.op) {
    case '=': return std::fabs(a - b) <= kTolerance;
    case '!': return std::fabs(a - b) > kTolerance;
    case '<': return a < b;
    case '>': return a > b;
    case 'l': return a <= b + kTolerance;
    case 'g': return a >= b - kTolerance;
    }
    return false;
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

bool parseProfile(const std::string &file, Profile &out, std::string &error) {
    Profile p;
    std::string raw, key, value, heading;
    int n = 0;
    bool marked = false;
    auto fail = [&](const std::string &why) { error = "line " + std::to_string(n) + ": " + why; return false; };
    if (file.size() > kLargest) return fail("this is far too large for a checklist");
    std::istringstream in(file.compare(0, 3, "\xEF\xBB\xBF") == 0 ? file.substr(3) : file);
    while (std::getline(in, raw)) {
        ++n;
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();
        const std::string line = trim(raw);
        if (line.empty() || line[0] == '#') continue;
        if (!marked) {
            if (lower(line) != "checkdeck 1") return fail("a checklist file starts with \"checkdeck 1\"");
            marked = true;
            continue;
        }
        const bool indented = raw[0] == ' ' || raw[0] == '\t';

        if (line[0] == '[') {
            if (line.back() != ']' || line.size() < 3) return fail("a checklist's name goes in [ ]");
            Section s;
            s.name = trim(line.substr(1, line.size() - 2));
            s.first = int(p.items.size());
            p.sections.push_back(s);
            heading.clear();
            continue;
        }
        if (p.sections.empty()) {          // about the whole file
            if (!keyed(line, {"name", "aircraft", "seat", "while looking", "choices"}, key, value))
                return fail("expected name, aircraft, seat, while looking, choices, or the first [checklist]");
            if (key == "name") p.name = value;
            else if (key == "aircraft") for (const auto &a : split(value, ',')) p.aircraft.push_back(a);
            else if (key == "choices") p.choices = split(value, '|');
            else if (key == "seat") {
                if (!vec(value, p.seat)) return fail("seat needs three numbers");
                p.hasSeat = true;
            } else {
                Condition c;
                if (!parseCondition(value, c) || c.op != '=' || c.a.name.empty() || !c.b.name.empty()) return fail("while looking needs \"dataref = number\"");
                if (!mayWrite(c.a.name)) return fail("while looking may only change what is in sim/graphics/, or the aircraft's own datarefs");
                p.looking.push_back(c);
            }
            continue;
        }
        Section &sec = p.sections.back();
        if (!indented) {
            if (!sec.count && keyed(line, {"group", "only for"}, key, value)) {
                if (key == "group") { sec.group = value; continue; }
                if (std::find(p.choices.begin(), p.choices.end(), value) == p.choices.end()) return fail("\"" + value + "\" is not one of the choices");
                sec.choice = value;
                continue;
            }
            if (line.compare(0, 2, "--") == 0) {
                const auto a = line.find_first_not_of("- "), b = line.find_last_not_of("- ");
                heading = a == std::string::npos ? "" : line.substr(a, b - a + 1);
                continue;
            }
            const auto parts = split(line, '|');
            if (parts.empty() || parts[0].empty()) return fail("an item needs a name: name | action | panel");
            if (parts.size() > 3) return fail("an item has three parts at most: name | action | panel");
            Item it;
            it.text = parts[0];
            if (parts.size() > 1) it.action = parts[1];
            if (parts.size() > 2) it.panel = parts[2];
            it.heading = heading;
            it.line = n;
            heading.clear();
            p.items.push_back(it);
            ++sec.count;
            continue;
        }
        if (!sec.count) return fail("an indented line belongs to an item, and there is none above it");
        Item &it = p.items.back();
        if (!keyed(line, {"when", "at", "face", "eye", "ring", "zoom"}, key, value)) return fail("expected when, at, face, eye, ring or zoom");
        it.lines.push_back(line);
        if (key == "when") {
            Condition c;
            if (!parseCondition(value, c)) return fail("cannot read \"" + value + "\"");
            it.when.push_back(c);
        } else if (key == "at") {
            Vec3 v;
            if (!vec(value, v)) return fail("at needs three numbers");
            it.at.push_back(v);
        } else if (key == "face") {
            if (!vec(value, it.face) || (!it.face.x && !it.face.y && !it.face.z)) return fail("face needs three numbers, not all 0");
            it.hasFace = true;
        } else if (key == "eye") {
            if (!vec(value, it.eye)) return fail("eye needs three numbers");
            it.hasEye = true;
        } else if (!positive(value, key == "ring" ? it.ring : it.fov)) return fail(key + " needs a number above 0");
    }
    if (!marked) return fail("the file is empty");
    if (p.items.empty()) return fail("there are no items");
    out = std::move(p);
    return true;
}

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

std::string toJson(const Profile &p) {
    std::string o = "{\"name\":" + quoted(p.name) + ",\"choices\":[";
    for (size_t i = 0; i < p.choices.size(); ++i) o += (i ? "," : "") + quoted(p.choices[i]);
    o += "],\"sections\":[";
    for (size_t s = 0; s < p.sections.size(); ++s) {
        const Section &q = p.sections[s];
        o += std::string(s ? "," : "") + "{\"name\":" + quoted(q.name) + ",\"choice\":" + quoted(q.choice) + ",\"group\":" + quoted(q.group) + ",\"items\":[";
        for (int i = q.first; i < q.first + q.count; ++i) {
            const Item &it = p.items[i];
            o += std::string(i > q.first ? "," : "") + "{\"text\":" + quoted(it.text) + ",\"action\":" + quoted(it.action) + ",\"panel\":" + quoted(it.panel) +
                 ",\"heading\":" + quoted(it.heading) + ",\"line\":" + std::to_string(it.line) + ",\"view\":" + (it.at.empty() ? "false" : "true");
            for (size_t l = 0; l < it.lines.size(); ++l) o += (l ? "," : ",\"lines\":[") + quoted(it.lines[l]);
            o += it.lines.empty() ? "}" : "]}";
        }
        o += "]}";
    }
    return o + "]}";
}

void Checklist::load(Profile p) {
    profile_ = std::move(p);
    choice_ = 0;
    restart();
}

void Checklist::replace(Profile p, const std::vector<int> &was) {
    const Checklist old = *this;
    load(std::move(p));
    if (old.choice_ < int(profile_.choices.size())) choice_ = old.choice_;
    for (size_t i = 0; i < was.size() && i < profile_.items.size(); ++i) {
        if (!old.valid(was[i])) continue;
        const size_t o = size_t(was[i]);
        ticks_[i] = old.ticks_[o]; met_[i] = old.met_[o]; since_[i] = old.since_[o]; refused_[i] = old.refused_[o];
        if (was[i] <= old.current_) current_ = int(i);      // or, when that one is gone, one before it
    }
    for (size_t i = 0; i < was.size() && i < profile_.items.size(); ++i) if (was[i] == old.current_ && old.current_ >= 0) current_ = int(i);
}

void Checklist::restart() {
    const size_t n = profile_.items.size();
    ticks_.assign(n, Open);
    met_.assign(n, -1);
    since_.assign(n, 0);
    refused_.assign(n, 0);
    current_ = -1;
    for (int s = 0; s < int(profile_.sections.size()) && current_ < 0; ++s)
        if (inFlow(s) && profile_.sections[s].count) current_ = profile_.sections[s].first;
}

int Checklist::sectionOf(int item) const {
    for (int s = 0; s < int(profile_.sections.size()); ++s) {
        const auto &q = profile_.sections[s];
        if (item >= q.first && item < q.first + q.count) return s;
    }
    return -1;
}

bool Checklist::inFlow(int s) const {
    const auto &q = profile_.sections[s];
    return q.group.empty() && (q.choice.empty() ||
        (choice_ < int(profile_.choices.size()) && q.choice == profile_.choices[choice_]));
}

int Checklist::firstOpen(int s, int from) const {
    if (s < 0) return -1;
    const auto &q = profile_.sections[s];
    for (int i = std::max(from, q.first); i < q.first + q.count; ++i) if (!ticks_[i]) return i;
    return -1;
}

bool Checklist::sectionDone(int s) const {
    return s >= 0 && profile_.sections[s].count > 0 && firstOpen(s, 0) < 0;
}

// To the next open item: later in this section, then one that was skipped in it,
// then (when asked) on to the next section that still has something to do.
void Checklist::goOn(bool nextSection) {
    const int s = sectionOf(current_);
    if (s < 0) return;
    int i = firstOpen(s, current_ + 1);
    if (i < 0) i = firstOpen(s, 0);
    if (i < 0 && nextSection && profile_.sections[s].group.empty())
        for (int t = s + 1; t < int(profile_.sections.size()) && i < 0; ++t)
            if (inFlow(t)) i = firstOpen(t, 0);
    if (i >= 0) current_ = i;
}

void Checklist::next() {
    if (!valid(current_)) return;
    if (!ticks_[current_]) ticks_[current_] = ByHand;
    refused_[current_] = 0;
    goOn(true);
}

void Checklist::back() {
    if (!valid(current_)) return;
    // The last one ticked by hand before here; the aircraft would tick its own again at once.
    for (int s = sectionOf(current_), i = current_; s >= 0; --s) {
        if (s != sectionOf(current_)) {
            if (!inFlow(s)) continue;
            i = profile_.sections[s].first + profile_.sections[s].count;
            if (!profile_.sections[sectionOf(current_)].group.empty()) return;
        }
        while (--i >= profile_.sections[s].first)
            if (ticks_[i] == ByHand) { ticks_[i] = Open; since_[i] = 0; refused_[i] = met_[i] == 1; current_ = i; return; }
    }
}

void Checklist::toggle(int i) {
    if (!valid(i)) return;
    if (ticks_[i]) {
        ticks_[i] = Open;
        since_[i] = 0;
        refused_[i] = 1;
        current_ = i;
    } else {
        current_ = i;
        next();
    }
}

void Checklist::setCurrent(int i) { if (valid(i)) current_ = i; }

void Checklist::setChoice(int c) {
    if (c < 0 || c >= int(profile_.choices.size()) || c == choice_) return;
    choice_ = c;
    const int s = sectionOf(current_);
    if (s < 0 || inFlow(s) || !profile_.sections[s].group.empty()) return;
    for (int t = 0; t < int(profile_.sections.size()); ++t)   // was in the other approach: go to this one
        if (profile_.sections[t].choice == profile_.choices[c]) { setSection(t); return; }
}

void Checklist::setSection(int s) {
    if (s < 0 || s >= int(profile_.sections.size()) || !profile_.sections[s].count) return;
    const int i = firstOpen(s, 0);
    current_ = i >= 0 ? i : profile_.sections[s].first;
}

void Checklist::step(int by) {
    const int here = sectionOf(current_);
    if (here < 0 || !by) return;
    for (int i = current_ + by; valid(i); i += by) {
        const int s = sectionOf(i);
        if (s == here || (inFlow(s) && profile_.sections[here].group.empty())) { current_ = i; return; }
    }
}

int Checklist::ticked(int s) const {
    if (s < 0 || s >= int(profile_.sections.size())) return 0;
    const auto b = ticks_.begin() + profile_.sections[s].first;
    return int(std::count_if(b, b + profile_.sections[s].count, [](int t) { return t != Open; }));
}

void Checklist::moveSection(int by) {
    int s = sectionOf(current_);
    if (s < 0) return;
    for (s += by; s >= 0 && s < int(profile_.sections.size()); s += by)
        if (inFlow(s) && profile_.sections[s].count) { setSection(s); return; }
}

void Checklist::resetSection(int s) {
    if (s < 0 || s >= int(profile_.sections.size())) return;
    const auto &q = profile_.sections[s];
    for (int i = q.first; i < q.first + q.count; ++i) { ticks_[i] = Open; since_[i] = 0; refused_[i] = 0; }
    if (q.count) current_ = q.first;
}

// Only the section being worked on ticks itself. "Flaps 0" is true in half the
// flight, and an item three sections ahead must not be done before its time.
void Checklist::update(const Reader &read, double seconds, bool selfTick) {
    const int here = sectionOf(current_);
    for (int i = 0; i < int(profile_.items.size()); ++i) {
        const auto &w = profile_.items[i].when;
        if (w.empty()) continue;
        bool known = true, ok = true;
        for (const auto &c : w) ok = holds(c, read, known) && ok;
        met_[i] = known ? ok : -1;
    }
    if (here < 0) return;
    const auto &q = profile_.sections[here];
    bool just = false;
    for (int i = q.first; i < q.first + q.count; ++i) {
        if (met_[i] != 1) {
            since_[i] = 0;
            refused_[i] = 0;
            if (selfTick && ticks_[i] == ByItself) ticks_[i] = Open;
            continue;
        }
        since_[i] += seconds;
        if (selfTick && !ticks_[i] && !refused_[i] && since_[i] >= kSettle) { ticks_[i] = ByItself; just = just || i == current_; }
    }
    // On from here only at the moment it is done, so that one can go back to a finished item.
    // Stop at the end of the section: going on to the next one stays the pilot's word.
    if (just) goOn(false);
}
