#include "Checklist.h"

#include "Json.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kSettle = 0.5;       // a switch passing through a position does not count
constexpr double kTolerance = 0.005;

std::string trim(const std::string &s) {
    const auto a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

bool parseSide(const std::string &raw, Side &out) {
    const std::string s = trim(raw);
    if (s.empty()) return false;
    char *stop = nullptr;
    out.number = std::strtod(s.c_str(), &stop);
    if (*stop == 0) return true;
    if (s.find('/') == std::string::npos || s.find(' ') != std::string::npos) return false;
    out.name = s;
    const auto open = s.find('[');
    if (open != std::string::npos) {
        out.name = s.substr(0, open);
        out.index = int(std::strtol(s.c_str() + open + 1, &stop, 10));
        if (*stop != ']' || out.index < 0) return false;
    }
    return true;
}

bool vec(const Json &j, Vec3 &v) {
    if (j.list.size() != 3) return false;
    v = {j.list[0].number, j.list[1].number, j.list[2].number};
    return true;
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
    return parseSide(text.substr(0, at), out.a) && parseSide(text.substr(at + len), out.b);
}

bool parseProfile(const std::string &json, Profile &out, std::string &error) {
    Json j;
    if (!JsonReader::parse(json, j, error)) return false;
    if (j["checkdeck"].number != 1) { error = "not a CheckDeck checklist (\"checkdeck\": 1 is missing)"; return false; }
    Profile p;
    p.json = json;
    p.name = j["name"].str();
    for (const auto &a : j["aircraft"].list) p.aircraft.push_back(a.str());
    if (j.has("seat")) {
        if (!vec(j["seat"], p.seat)) { error = "\"seat\" needs [x, y, z]"; return false; }
        p.hasSeat = true;
    }
    for (const auto &w : j["while_looking"].list) {
        Condition c;
        if (!parseCondition(w.str(), c) || c.op != '=' || c.a.name.empty() || !c.b.name.empty()) { error = "\"while_looking\": cannot read \"" + w.str() + "\""; return false; }
        p.looking.push_back(c);
    }
    for (const auto &c : j["choices"].list) p.choices.push_back(c.str());
    for (const auto &s : j["sections"].list) {
        Section sec;
        sec.id = s["id"].str();
        sec.name = s["name"].str();
        sec.choice = s["choice"].str();
        sec.extra = s["extra"].number != 0;
        sec.first = int(p.items.size());
        if (!sec.choice.empty() && std::find(p.choices.begin(), p.choices.end(), sec.choice) == p.choices.end()) {
            error = "section " + sec.id + ": \"" + sec.choice + "\" is not one of the choices";
            return false;
        }
        for (const auto &i : s["items"].list) {
            Item it;
            it.id = i["id"].str();
            it.text = i["do"].str();
            it.set = i["set"].str();
            it.where = i["where"].str();
            it.fov = i["fov"].number;
            it.ring = i["ring"].number;
            for (const auto &a : i["at"].list) {
                Vec3 v;
                if (!vec(a, v)) { error = "item " + it.id + ": \"at\" needs [x, y, z] places"; return false; }
                it.at.push_back(v);
            }
            if (i.has("face")) {
                if (!vec(i["face"], it.face) || (!it.face.x && !it.face.y && !it.face.z)) { error = "item " + it.id + ": \"face\" needs [x, y, z]"; return false; }
                it.hasFace = true;
            }
            if (i.has("eye")) {
                if (!vec(i["eye"], it.eye)) { error = "item " + it.id + ": \"eye\" needs [x, y, z]"; return false; }
                it.hasEye = true;
            }
            for (const auto &w : i["when"].list) {
                Condition c;
                if (!parseCondition(w.str(), c)) { error = "item " + it.id + ": cannot read \"" + w.str() + "\""; return false; }
                it.when.push_back(c);
            }
            p.items.push_back(it);
        }
        sec.count = int(p.items.size()) - sec.first;
        p.sections.push_back(sec);
    }
    if (p.items.empty()) { error = "it has no items"; return false; }
    out = std::move(p);
    return true;
}

void Checklist::load(Profile p) {
    profile_ = std::move(p);
    choice_ = 0;
    restart();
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
    return !q.extra && (q.choice.empty() ||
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
    if (i < 0 && nextSection && !profile_.sections[s].extra)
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
            if (profile_.sections[sectionOf(current_)].extra) return;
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
    if (s < 0 || inFlow(s) || profile_.sections[s].extra) return;
    for (int t = 0; t < int(profile_.sections.size()); ++t)   // was in the other approach: go to this one
        if (profile_.sections[t].choice == profile_.choices[c]) {
            const int i = firstOpen(t, 0);
            current_ = i >= 0 ? i : profile_.sections[t].first;
            return;
        }
}

void Checklist::moveSection(int by) {
    int s = sectionOf(current_);
    if (s < 0) return;
    for (s += by; s >= 0 && s < int(profile_.sections.size()); s += by)
        if (inFlow(s) && profile_.sections[s].count) {
            const int i = firstOpen(s, 0);
            current_ = i >= 0 ? i : profile_.sections[s].first;
            return;
        }
}

void Checklist::resetSection(int s) {
    if (s < 0 || s >= int(profile_.sections.size())) return;
    const auto &q = profile_.sections[s];
    for (int i = q.first; i < q.first + q.count; ++i) { ticks_[i] = Open; since_[i] = 0; refused_[i] = 0; }
    if (q.count) current_ = q.first;
}

// Only the section being worked on ticks itself. "Flaps 0" is true in half the
// flight, and an item three sections ahead must not be done before its time.
void Checklist::update(const Reader &read, double seconds) {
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
    for (int i = q.first; i < q.first + q.count; ++i) {
        if (met_[i] != 1) {
            since_[i] = 0;
            refused_[i] = 0;
            if (ticks_[i] == ByItself) ticks_[i] = Open;
            continue;
        }
        since_[i] += seconds;
        if (!ticks_[i] && !refused_[i] && since_[i] >= kSettle) ticks_[i] = ByItself;
    }
    // Stop at the end of the section: going on to the next one stays the pilot's word.
    if (ticks_[current_] == ByItself) goOn(false);
}
