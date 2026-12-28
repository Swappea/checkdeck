// The checklist with all that is around it: the window, the editor, what reads the aircraft, and
// the datarefs CheckDeck offers, which can be asked by their names here.
#pragma once
#include "Actions.h"
#include "Checker.h"
#include "Editor.h"
#include "MadeUpHangar.h"
#include "MadeUpWindows.h"
#include "Offers.h"

#include <map>

class MadeUpNumbers final : public Numbers {
public:
    size_t list() override { ++lists; return now.size(); }
    void look(std::vector<double> &out) const override { ++looked; out = now; if (clock) *clock += slow; }
    std::string name(size_t i) const override { return "x/" + std::to_string(i); }
    void forget() override { ++forgotten; }

    std::vector<double> now;
    int lists = 0, forgotten = 0;
    mutable int looked = 0;
    double *clock = nullptr, slow = 0;          // how long a look takes
};

class MadeUpOffers final : public Offers {
public:
    void number(const std::string &name, Get get, Set set) override { names.push_back(name); gets[name] = std::move(get); if (set) sets[name] = std::move(set); }
    void numbers(const std::string &name, List get) override { names.push_back(name); lists[name] = std::move(get); }
    void text(const std::string &name, Text get) override { names.push_back(name); texts[name] = std::move(get); }
    void written(const std::string &name, Take take) override { names.push_back(name); takes[name] = std::move(take); }

    std::vector<std::string> names;
    std::map<std::string, Get> gets;
    std::map<std::string, Set> sets;
    std::map<std::string, List> lists;
    std::map<std::string, Text> texts;
    std::map<std::string, Take> takes;
};

inline std::string did;                 // what the editor asked the plugin for
inline std::string keyFile;             // what the keys wrote, while that works
inline bool canSave = true;
inline bool saveKeys(const std::string &text) { if (canSave) keyFile = text; return canSave; }

inline const std::string kKey(32, 'a'), kKeyFile = kKey + "\nK7PM-3XWD\n";

struct Desk : Sim {
    Desk() {
        did.clear();
        keyFile.clear();
        canSave = true;
        keys.read(kKeyFile);
        hangar.put(kFolder + "checkdeck.txt", "checkdeck 1\nname: Desk\naircraft: a.acf\nchoices: ILS | Visual\n[A]\nOne | ON | Left\n  at: -0.5 0.7 -1.6\n  when: x/one = 1\nTwo | ON\n"
            "[B]\nonly for: ILS\nThree | ON\n[C]\nonly for: Visual\nFour | ON\nFive | ON\n  when: x/gone = 1\n[Fire]\ngroup: Emergencies\nSix | ON\n");
        begin();
        offerAll(offers, offered);
    }
    int get(const std::string &name) const { return offers.gets.at("checkdeck/" + name)(); }
    void set(const std::string &name, int v) const { offers.sets.at("checkdeck/" + name)(v); }
    std::string text(const std::string &name) const { return offers.texts.at("checkdeck/" + name)(); }
    void press(const std::string &name) {
        for (const auto &c : commands()) if (c.name == "checkdeck/" + name) { c.run(actions); return; }
        did += "no command " + name;
    }
    // As the page does it. The answer is what edit_state says.
    std::string ask(const std::string &what, int late = 0, const std::string &key = kKey) {
        const std::string all = "7 " + std::to_string(session.revision() - late) + " " + key + "\n" + what + "\n.\n";
        offers.takes.at("checkdeck/edit")(all.data(), 0, int(all.size()));
        return text("edit_state");
    }
    void second() { hangar.time += 1; checker.everyFrame(hangar.time); }

    std::map<std::string, double> aircraft{{"x/one", 0}};
    MadeUpInside inside;
    MadeUpOutside outside;
    ChecklistWindow window{inside, outside, cockpit, settings, {[] {}, [] {}}};
    Pick pick{cockpit, head, look};
    MadeUpNumbers numbers;
    Finder finder{numbers, cockpit};
    Keys keys{saveKeys};
    Checker checker{list, look, settings, hangar, [this](const Side &s, double &out) {
        const auto a = aircraft.find(s.name);
        if (a != aircraft.end()) out = a->second;
        return a != aircraft.end();
    }};
    Editor editor{session, pick, finder, keys, cockpit, hangar,
        {[](int v) { did += "phone " + std::to_string(v); }, [] { did += "code"; },
         [](double x, double y) { did += "click " + std::to_string(int(x * 100)) + " " + std::to_string(int(y * 100)); }, [] { did += "end"; }}};
    Actions actions{list, look, session, window, settings, hangar};
    Offered offered{list, look, settings, session, actions, editor, checker, window, inside, "v1"};
    MadeUpOffers offers;
};
