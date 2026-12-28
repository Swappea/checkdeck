// An X-Plane for the tests, as far as the checklist session needs one: real files, in a folder
// made for it that has the shape of X-Plane's.
#pragma once
#include "Files.h"
#include "MadeUpCockpit.h"
#include "Session.h"

#include <chrono>
#include <fstream>

namespace fs = std::filesystem;

inline const std::string kShipped = "Resources/plugins/CheckDeck/checklists/", kOwn = "Output/CheckDeck/", kFolder = "Aircraft/F/";

class MadeUpHangar final : public Hangar {
public:
    MadeUpHangar() {
        const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
        root_ = fs::temp_directory_path() / ("checkdeck tests " + std::to_string(now)) / "";
        for (const auto &f : {kShipped, kFolder + "liveries/Air One", kFolder + "liveries/Air One EI-KDG", kFolder + "liveries/Blue"}) fs::create_directories(root_ / fs::u8path(f));
        put(kFolder + "a.acf", "");
    }
    ~MadeUpHangar() override {
        std::error_code ec;
        fs::remove_all(root_, ec);
    }
    Aircraft aircraft() const override { return {acf, root_ / fs::u8path(kFolder)}; }
    std::string title() const override { return "The Aircraft"; }
    std::string livery() const override { return painted; }
    fs::path root() const override { return root_; }
    fs::path shipped() const override { return root_ / fs::u8path(kShipped); }
    double now() const override { return time; }
    void log(const std::string &line) const override { said += line + "\n"; }
    void saveSettings() override { ++saves; }
    void checklistGoes() override { ++gone; }
    void checklistEdited() override { ++edited; }

    void put(const std::string &file, const std::string &text) const {
        const fs::path p = root_ / fs::u8path(file);
        fs::create_directories(p.parent_path());
        std::ofstream(p, std::ios::binary) << text;
    }
    std::string get(const std::string &file) const { return slurp(root_ / fs::u8path(file)); }
    bool there(const std::string &file) const { return fs::exists(root_ / fs::u8path(file)); }
    void drop(const std::string &file) const { fs::remove(root_ / fs::u8path(file)); }

    std::string acf = "a.acf", painted;
    double time = 1000;
    int saves = 0, gone = 0, edited = 0;
    mutable std::string said;

private:
    fs::path root_;
};

inline std::string checklist(const std::string &name, const std::string &acfs = "a.acf") {
    return "checkdeck 1\n# mine\nname: " + name + "\n" + (acfs.empty() ? "" : "aircraft: " + acfs + "\n") + "\n[A]\nOne | ON\n  at: -0.5 0.7 -1.6\nTwo | ON\nThree | ON\n";
}

struct Sim {
    MadeUpHangar hangar;
    MadeUpCockpit cockpit;
    Checklist list;
    Head head{cockpit};
    Look look{cockpit, head, list};
    Settings settings;
    Session session{hangar, list, look, settings};

    const std::string &begin() { session.newAircraft(); return session.file(); }
    const std::string &paint(const std::string &livery) {      // some time later
        hangar.time += 1000;
        hangar.painted = livery;
        session.newLivery();
        session.checkLivery();
        return session.file();
    }
    std::string linkOfLivery(const std::string &livery) const {
        const auto l = settings.links.find({"a.acf", livery});
        return l == settings.links.end() ? "" : l->second;
    }
};
