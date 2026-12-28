// The checklist that is open: which file it came from, what was changed in it, and which one a
// livery gets. No X-Plane in here.
#pragma once
#include "Create.h"
#include "Edit.h"
#include "Look.h"
#include "Overview.h"
#include "Uses.h"

#include <set>
#include <string>
#include <vector>

// What came of something the page asked for.
struct Answer {
    std::string error;                 // empty: it is done
    int section = -1, item = -1;       // what it was about, by its new number
};

class Session : OnlyOne {
public:
    Session(Hangar &hangar, Checklist &list, Look &look, Settings &settings);

    // What X-Plane tells us
    void turnedOn();
    void newAircraft();
    void newFlight();
    void newLivery();
    // There may be another checklist to use, and nobody has looked yet. It can wait: while an eye
    // is on or something is being edited, nothing changes under the pilot's hands.
    bool liveryWaits() const { return liveryWaits_; }
    void checkLivery();

    // What the pilot does. Ticks are never lost to a livery: then the checklist stays, and offer()
    // has the name of the other one until they said what to do.
    void takeOffer();
    void stay();                       // until the livery changes again, or the flight
    void restart();
    void readAgain();
    void otherFolderFirst();           // the setting for it was changed

    // What the page's editor asks for
    Answer change(const std::string &what);        // see Edit.h
    Answer takeBack();
    Answer create(const Order &order);
    Answer use(const std::string &file, bool forLivery = false);      // for the livery if it has its own, else for the aircraft. forLivery: from now on it has one
    Answer link(const std::string &file, const std::string &names, bool on);
    Answer useForOthers(const std::string &file);
    void takeBackLinks();
    void askLiveries(const std::string &file);     // for the page about one checklist
    void listFiles();

    int revision() const { return revision_; }     // goes up with every change of the checklist
    int turn() const { return turn_; }             // and this when something else of the session is new for the editor: undo, the lists
    const std::string &file() const { return file_; }          // below X-Plane's folder
    const std::string &note() const { return note_; }          // what is wrong, when there is no checklist
    const std::string &json() const { return json_; }          // the checklist, for the page
    const std::string &livery() const { return now_.livery; }
    const std::string &offer() const { return offer_; }
    const std::string &liveryInfo() { return overview_.livery(now_.livery); }
    const Overview &overview() const { return overview_; }
    const Imported &made() const { return made_; }             // the last import
    size_t steps() const { return undo_.size(); }
    size_t linkSteps() const { return uses_.steps(); }

private:
    struct Undo { std::string text; std::vector<int> was; };   // was: how the items moved in the change to take back

    void load();
    void changeChecklist();            // to the one this livery should have, whatever is ticked
    void lookForOther(bool fresh);
    void forgetChoices();
    bool put(Edited &e, Answer &answer);
    bool backUp(Answer &answer);
    void moveTo(const std::filesystem::path &copy, bool aircrafts);
    bool isShipped() const;
    bool write(const std::filesystem::path &to, const std::string &text, Answer &answer);
    Answer notThere();

    Hangar &hangar_;
    Checklist &list_;
    Look &look_;
    Settings &settings_;
    Shelf shelf_{hangar_, settings_};
    Uses uses_{hangar_, shelf_, settings_};
    Overview overview_{hangar_, shelf_, settings_};

    std::filesystem::path path_;       // the file that is open, whole
    std::string file_, text_, json_, note_;        // text_: what was in it
    Now now_;
    std::string offer_;
    std::vector<Undo> undo_;
    std::set<std::filesystem::path> backedUp_;     // as they were before the first change since X-Plane started, in <file>.bak
    Imported made_;

    int revision_;
    int turn_ = 0;
    bool begins_ = false;              // there is a new aircraft, and its flight is still being made
    bool liveryWaits_ = false;
    bool fresh_ = false;               // no tick of the pilot's is in the way: the livery came with the flight
    double due_ = -1e9;                // since when a new aircraft or flight still has to tell its livery
};
