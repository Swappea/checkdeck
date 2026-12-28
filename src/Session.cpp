#include "Session.h"
#include "AircraftFolder.h"
#include "Files.h"

#include <algorithm>
#include <ctime>

namespace fs = std::filesystem;

namespace {
constexpr size_t kMostUndo = 100;
constexpr double kLiveryTakes = 180;       // seconds after an aircraft or a flight in which its livery still comes with it
}

// The revision does not begin at 0: a phone may still show what was there before X-Plane started again.
Session::Session(Hangar &hangar, Checklist &list, Look &look, Settings &settings)
    : hangar_(hangar), list_(list), look_(look), settings_(settings), revision_(int(std::time(nullptr) % 1000000000)) {}

// ---- what X-Plane tells us ----

void Session::forgetChoices() {
    now_.kept.clear();
    offer_.clear();
}

void Session::turnedOn() {
    liveryWaits_ = fresh_ = false;             // nothing of the time before we were turned off
    forgetChoices();
    overview_.forgetAlike();
    uses_.forget();
    load();
}

void Session::newAircraft() {
    begins_ = true;
    due_ = hangar_.now();
    forgetChoices();
    overview_.forgetAlike();
    uses_.forget();
    load();
}

// With a new aircraft this comes some seconds after it: whoever pressed an eye in between still
// wants to look.
void Session::newFlight() {
    look_.flightBegan();
    if (!begins_) {
        look_.letGo();
        due_ = hangar_.now();                  // a new aircraft has told it by now
    }
    begins_ = false;
    liveryWaits_ = fresh_ = true;
    forgetChoices();
    list_.restart();
    ++revision_;                               // nothing pressed or typed before counts in this one
}

// Comes once for each change, after the aircraft and after a new flight.
void Session::newLivery() {
    liveryWaits_ = true;
    if (hangar_.now() - due_ < kLiveryTakes) fresh_ = true;
    due_ = -1e9;
}

void Session::checkLivery() { lookForOther(fresh_); }

// ---- which checklist ----

void Session::load() {
    // A view on its way home gets there: it needs nothing of the old checklist.
    if (!look_.returning()) look_.letGo();
    hangar_.checklistGoes();
    list_.clear();
    json_.clear();
    undo_.clear();
    now_.livery = hangar_.livery();
    Found f = shelf_.findFor(now_);
    file_ = f.file.empty() ? "" : shelf_.shortPath(f.file);
    path_ = f.file;
    text_ = std::move(f.text);
    note_ = std::move(f.note);
    if (file_.empty()) hangar_.log(note_);
    else {
        hangar_.log("using " + file_ + ": " + std::to_string(f.profile.items.size()) + " items for " + hangar_.aircraft().acf + (livery().empty() ? "" : ", " + livery()));
        for (const auto &x : f.profile.problems) hangar_.log("left out, line " + std::to_string(x.line) + ": " + x.text);
        json_ = toJson(f.profile);
        list_.load(std::move(f.profile));
    }
    ++revision_;
    ++turn_;
    overview_.liveryChanged();
}

void Session::changeChecklist() {
    forgetChoices();
    look_.goHome();
    load();
    listFiles();
}

void Session::takeOffer() { if (!offer_.empty()) changeChecklist(); }

void Session::stay() {
    if (offer_.empty()) return;
    offer_.clear();
    overview_.liveryChanged();
}

// After another livery, or a change to which one uses what.
void Session::lookForOther(bool fresh) {
    liveryWaits_ = fresh_ = false;             // also when a new link brought us here: a livery that comes later is another matter
    now_.livery = hangar_.livery();
    forgetChoices();
    const Found f = shelf_.findFor(now_);
    const std::string other = f.file.empty() ? "" : shelf_.shortPath(f.file);
    if (!list_.loaded() || other.empty() || other != file_) {
        // With a new flight, what has ticked itself in these few seconds does not count.
        const auto &t = list_.ticks();
        const bool ticked = std::any_of(t.begin(), t.end(), [&](int x) { return x == Checklist::ByHand || (x && !fresh); });
        if (!list_.loaded() || !ticked) { changeChecklist(); return; }
        now_.kept = file_;
        if (!other.empty()) offer_ = f.profile.name.empty() ? other : f.profile.name;
    }
    listFiles();
    overview_.liveryChanged();
    ++turn_;
}

// Reset, or read again: nothing left to lose. Whoever said to stay, stays.
void Session::restart() {
    look_.goHome();
    if (offer_.empty()) list_.restart(); else changeChecklist();
}

void Session::readAgain() {
    if (!offer_.empty()) { changeChecklist(); return; }
    look_.goHome();
    load();
}

void Session::otherFolderFirst() {
    uses_.forgetAircrafts();                   // or it would seem to do nothing
    uses_.forget();
    forgetChoices();
    look_.goHome();
    load();
}

void Session::listFiles() { overview_.list(now_, path_); }

// ---- changes to the file ----

bool Session::write(const fs::path &to, const std::string &text, Answer &answer) {
    const std::error_code ec = writeWhole(to, text);
    if (!ec) return true;
    hangar_.log("could not write " + shelf_.shortPath(to) + ": " + ec.message());
    answer.error = "X-Plane may not write in " + shelf_.shortPath(to.parent_path()) + ".";
    return false;
}

bool Session::isShipped() const {
    std::error_code ec;
    fs::path real = fs::canonical(path_, ec);              // a link may lead there too
    if (ec) real = path_;
    return fs::equivalent(real.parent_path(), hangar_.shipped(), ec);
}

bool Session::backUp(Answer &answer) {
    if (backedUp_.count(path_)) return true;
    std::error_code ec;
    fs::path bak = path_;
    bak += ".bak";
    fs::copy_file(path_, bak, fs::copy_options::overwrite_existing, ec);
    if (ec) {
        hangar_.log("could not copy " + file_ + ": " + ec.message());
        answer.error = "CheckDeck could not make a copy of the file first, so nothing was changed.";
        return false;
    }
    backedUp_.insert(path_);
    return true;
}

void Session::moveTo(const fs::path &copy, bool aircrafts) {
    backedUp_.insert(copy);
    const std::string old = file_;
    path_ = copy;
    file_ = shelf_.shortPath(copy);
    if (now_.kept == old) now_.kept = file_;
    uses_.moved(old, file_, aircrafts);
    listFiles();
}

bool Session::put(Edited &e, Answer &answer) {
    if (slurp(path_) != text_) {
        load();
        answer.error = "The file was changed outside this window, and has been read again. Please do that once more.";
        return false;
    }
    fs::path to = path_;
    if (isShipped()) {                         // came with CheckDeck: from here on the pilot has their own
        std::error_code ec;
        fs::create_directories(shelf_.ownFolder(), ec);
        to = freeName(shelf_.ownFolder(), path_.stem().u8string());
    } else if (!backUp(answer)) return false;
    const bool aircrafts = to != path_ && shelf_.findForAircraft().file == path_;      // before the copy is there to be found
    if (!write(to, e.text, answer)) return false;
    if (to != path_) moveTo(to, aircrafts);
    if (look_.on()) look_.goHome();
    text_ = e.text;
    json_ = toJson(e.profile);
    list_.replace(std::move(e.profile), e.was);
    hangar_.checklistEdited();
    ++revision_;
    answer.section = e.section;
    answer.item = e.item;
    return true;
}

Answer Session::change(const std::string &what) {
    Answer answer;
    Edited e;
    if (!list_.loaded()) { answer.error = "There is no checklist to change."; return answer; }
    if (!edit(text_, what, e, answer.error)) return answer;
    if (e.text == text_) { answer.section = e.section; answer.item = e.item; return answer; }
    Undo u{text_, std::vector<int>(list_.profile().items.size(), -1)};
    for (size_t i = 0; i < e.was.size(); ++i) if (e.was[i] >= 0 && size_t(e.was[i]) < u.was.size()) u.was[size_t(e.was[i])] = int(i);
    if (!put(e, answer)) return answer;
    undo_.push_back(std::move(u));
    if (undo_.size() > kMostUndo) undo_.erase(undo_.begin());
    return answer;
}

Answer Session::takeBack() {
    Answer answer;
    if (undo_.empty()) return answer;
    Edited e;
    e.text = undo_.back().text;
    e.was = undo_.back().was;
    if (parseProfile(e.text, e.profile, answer.error) && put(e, answer)) undo_.pop_back();
    return answer;
}

// A checklist of the pilot's own, beside any there are.
Answer Session::create(const Order &order) {
    Answer answer;
    const Aircraft a = hangar_.aircraft();
    const bool copy = order.from == "copy";
    if (a.acf.empty()) { answer.error = "Load an aircraft first."; return answer; }
    if (copy && !list_.loaded()) { answer.error = "There is no checklist to copy."; return answer; }
    const fs::path to = order.besideAircraft ? newBeside(a) : freeName(shelf_.ownFolder(), fs::u8path(a.acf).stem().u8string());
    std::error_code ec;
    fs::create_directories(to.parent_path(), ec);
    const std::string name = nameFor(order, hangar_);
    std::string text = newFile(name, a.acf);
    if (copy) {
        if (!copyText(text_, list_.profile(), name, a.acf, text, answer.error)) return answer;
    } else if (order.from != "empty") {
        Imported made;
        if (!importText(hangar_, order.from, name, made, answer.error)) return answer;
        text = made.text;
        made_ = std::move(made);
    }
    if (order.forLivery) uses_.settle();       // before there is another file to find
    if (!write(to, text, answer)) return answer;
    backedUp_.insert(to);
    answer = use(shelf_.shortPath(to), order.forLivery);
    answer.section = 0;
    return answer;
}

// ---- which livery uses what ----

Answer Session::notThere() {
    listFiles();
    Answer answer;
    answer.error = "That checklist is not there any more.";
    return answer;
}

Answer Session::use(const std::string &file, bool forLivery) {
    const auto usable = shelf_.usable(now_);
    if (!usable.count(file)) return notThere();
    if (forLivery || uses_.hasOwn(now_, usable)) uses_.useForLivery(now_, file);
    else uses_.useForAircraft(file);
    changeChecklist();
    return {};
}

Answer Session::link(const std::string &file, const std::string &names, bool on) {
    if (!shelf_.usable(now_).count(file)) return notThere();
    uses_.link(now_, file, names, on);
    lookForOther(false);
    return {};
}

Answer Session::useForOthers(const std::string &file) {
    if (!shelf_.usable(now_).count(file)) return notThere();
    uses_.useForOthers(now_, file);
    lookForOther(false);
    return {};
}

void Session::takeBackLinks() { if (uses_.takeBack()) lookForOther(false); }

void Session::askLiveries(const std::string &file) {
    overview_.markAlike(now_, file);
    listFiles();
}
