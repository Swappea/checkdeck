// CheckDeck: a checklist that can look at each control and tick itself.
// Everything in this folder talks to X-Plane; what is in src/ itself knows nothing about it.
#include "Banner.h"
#include "Basics.h"
#include "Checklist.h"
#include "ChecklistWindow.h"
#include "Files.h"
#include "Link.h"
#include "Number.h"
#include "Phone.h"
#include "Pick.h"
#include "PickWindow.h"
#include "PlainWindow.h"
#include "RealCockpit.h"
#include "RealHangar.h"
#include "RealInside.h"
#include "RealOutside.h"
#include "Ring.h"
#include "Session.h"
#include "WhileLooking.h"

#include <XPLMDataAccess.h>
#include <XPLMDisplay.h>
#include <XPLMMenus.h>
#include <XPLMPlanes.h>
#include <XPLMPlugin.h>
#include <XPLMProcessing.h>
#include <XPLMUtilities.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <iterator>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

Checklist list;
Settings settings, saved;
int editTurn = 0;       // goes up when placing a control or finding a dataref has something new for the editor
int silentTold = 0;      // how many items the log says cannot check themselves

// ---- datarefs we read ----

struct Ref { XPLMDataRef ref = nullptr; int type = 0; double asked = -1e9, last = 0, checked = -1e9; bool there = false; };
std::map<std::string, Ref> refs;

bool answered(XPLMDataRef r) {             // by a plugin that is there and turned on
    XPLMDataRefInfo_t info{};
    info.structSize = sizeof info;
    if (!XPLMIsDataRefGood(r)) return false;
    XPLMGetDataRefInfo(r, &info);
    return info.owner <= XPLM_PLUGIN_XPLANE || XPLMIsPluginEnabled(info.owner);
}

// When the plugin behind a dataref goes away, X-Plane gives 0 for it from then on, and
// "Generator OFF" would tick itself. Asking is slow, so only at a new 0, and then now and then.
bool lost(Ref &r, double value) {
    const double now = clockNow();
    if (value == 0 && (r.last != 0 || now - r.checked > 2)) { r.there = answered(r.ref); r.checked = now; }
    else if (value != 0) r.there = true;
    r.last = value;
    return !r.there;
}

bool readSide(const Side &s, double &out) {
    Ref &r = refs[s.name];
    if (!r.ref) {
        const double now = clockNow();   // an aircraft may publish its own a little late
        if (now - r.asked < 5) return false;
        r.asked = now;
        r.ref = XPLMFindDataRef(s.name.c_str());
        if (!r.ref) return false;
        r.type = XPLMGetDataRefTypes(r.ref);
    }
    // An array without [0] behind it means its first, as in Xchecklist.
    if (s.index >= 0 || !(r.type & (xplmType_Double | xplmType_Float | xplmType_Int))) {
        const int at = std::max(0, s.index);
        float f = 0; int i = 0;
        if (r.type & xplmType_FloatArray) { if (XPLMGetDatavf(r.ref, &f, at, 1) != 1) return false; out = f; return !lost(r, out); }
        if (r.type & xplmType_IntArray) { if (XPLMGetDatavi(r.ref, &i, at, 1) != 1) return false; out = i; return !lost(r, out); }
        return false;
    }
    if (r.type & xplmType_Double) out = XPLMGetDatad(r.ref);
    else if (r.type & xplmType_Float) out = XPLMGetDataf(r.ref);
    else if (r.type & xplmType_Int) out = XPLMGetDatai(r.ref);
    else return false;
    return !lost(r, out);
}

// ---- the view: looking at a control, and placing one ----

bool editing = false;      // the page has a checklist open to change it

XPLMFlightLoopID loop = nullptr;
XPLMFlightLoopID makeLoop = nullptr;       // for windows, the font and the ring in VR: the SDK wants such things made and gone before the flight model

void wake() {
    if (loop) XPLMScheduleFlightLoop(loop, -1, 1);
    if (makeLoop) XPLMScheduleFlightLoop(makeLoop, -1, 1);
}

std::optional<Box> pageBox();
void saveSettings();
void checklistGoes();
void clickPick(double x, double y, double width, double height);

RealCockpit cockpit(wake);
Head head(cockpit);
Look look(cockpit, head, list);
Pick pick(cockpit, head, look);

Banner banner(pageBox);
RingWindow ringWindow(cockpit, look, list, banner);
RingInVr ringInVr(cockpit, look, list);
PickWindow pickWindow(pick, banner, clickPick);
WhileLooking whileLooking;

RealHangar hangar({saveSettings, checklistGoes, [] { refs.clear(); }});
Session session(hangar, list, look, settings);

// A view on its way home gets there first: see showRing.
void checklistGoes() {
    if (!look.returning()) whileLooking.set(false, list.profile());
    refs.clear();
    silentTold = 0;
}

void clickPick(double x, double y, double width, double height) {
    if (pick.click(x, y, width, height)) ++editTurn;
}
void endPick(bool home) {
    pick.end(home);
    ++editTurn;
}

// Until the view is home: the yoke must not come back in front of a camera on its way. And while
// a control is being placed, which may be behind it.
void showRing() {
    const bool ring = look.onScreen();        // first: an aircraft may answer a change of its datarefs with a command of ours
    whileLooking.set(ring || look.returning() || pick.on(), list.profile());
    ringWindow.show(ring);
}

// ---- the key ----

// Any web page open on this PC can write datarefs: X-Plane's web server does not ask who it is.
// The rest of ours only does what the pilot could in a moment undo, but a change is written to
// a file. So a change needs the key, which our own windows get and which lies in a file, where
// a web page cannot read it.
std::string key;
std::string code;          // and the one for a phone, which lets it tick and look: see Phone.h

fs::path keyFile() { return fs::u8path(systemPath()) / "Output" / "preferences" / "CheckDeck.key"; }
bool saveKey() { return save(keyFile(), key + "\n" + code + "\n"); }

void findKey() {
    std::istringstream had(slurp(keyFile()));
    key.clear();
    code.clear();
    had >> key >> code;
    const bool goodKey = key.size() == 32 && key.find_first_not_of("0123456789abcdef") == std::string::npos;
    const bool goodCode = code.size() == 9 && code[4] == '-' && std::all_of(code.begin(), code.end(), [](unsigned char c) { return std::isalnum(c) || c == '-'; });
    if (goodKey && goodCode) return;
    if (!goodCode) code = newCode();
    if (!goodKey) {
        std::random_device chance;
        key.clear();
        for (int i = 0; i < 32; ++i) key += "0123456789abcdef"[chance() & 15];
    }
    saveKey();              // or they are new ones next time
}

// ---- the checklist window ----

Phone phone;               // the checklist on a phone or in a browser, while the pilot wants that

// What our windows get in their address, and nobody else: neither is in a dataref or in the log.
std::string forPage() {
    return "key=" + key + "&code=" + code + "&phone=" + std::to_string(settings.phone) + "&at=" + phone.address();
}

RealInside inside(settings, {saveSettings, wake, forPage});
RealOutside outside(settings, forPage);
ChecklistWindow window(inside, outside, cockpit, settings, {saveSettings, [] { if (pick.on()) endPick(true); }});       // or clicks in the cockpit would still go to it

std::optional<Box> pageBox() { return inside.box(); }

fs::path settingsFile() { return fs::u8path(systemPath()) / "Output" / "preferences" / "CheckDeck.prf"; }

void saveSettings() {
    window.remember();
    if (settings == saved) return;
    if (save(settingsFile(), settings.text())) saved = settings;
}

// Both windows again, with what is new in their address, and on the page where it was asked for.
void tellPages() {
    inside.tell("&open=phone");
    outside.tell("&open=phone");
}

// ---- finding the dataref behind a switch ----

// Everything the simulator and the aircraft publish, read before and after the pilot moves the
// switch. What moved with it, and with nothing else, is what we are after.
struct Watch {
    enum { Off, Quiet, Ready, Reading, Found } state = Off;
    struct Slot { XPLMDataRef ref; int type, first, count; };
    std::vector<Slot> slots;
    std::vector<double> off, on, last;    // the switch not set, set, and the last look
    std::vector<char> in;                 // still a candidate
    std::string words, found;
    double next = 0;
    int looks = 0;
    bool set = false, knowOn = false;     // which way we are reading; "on" has been seen
} watch;

void lookAround(std::vector<double> &out) {
    static std::vector<int> i;
    static std::vector<float> f;
    for (const auto &s : watch.slots) {
        if (!XPLMIsDataRefGood(s.ref)) continue;
        double *to = &out[size_t(s.first)];
        if (s.type == xplmType_Double) *to = XPLMGetDatad(s.ref);
        else if (s.type == xplmType_Float) *to = XPLMGetDataf(s.ref);
        else if (s.type == xplmType_Int) *to = XPLMGetDatai(s.ref);
        else if (s.type == xplmType_FloatArray) { f.assign(size_t(s.count), 0); XPLMGetDatavf(s.ref, f.data(), 0, s.count); std::copy(f.begin(), f.end(), to); }
        else { i.assign(size_t(s.count), 0); XPLMGetDatavi(s.ref, i.data(), 0, s.count); std::copy(i.begin(), i.end(), to); }
    }
}

std::string slotName(const Watch::Slot &s, int k) {
    XPLMDataRefInfo_t info{};
    info.structSize = sizeof info;
    XPLMGetDataRefInfo(s.ref, &info);
    const std::string n = info.name ? info.name : "";
    return s.type == xplmType_FloatArray || s.type == xplmType_IntArray ? n + "[" + std::to_string(k) + "]" : n;
}

void startWatch(const std::string &words) {
    watch = Watch();
    std::vector<XPLMDataRef> all(size_t(std::max(0, XPLMCountDataRefs())));
    if (!all.empty()) XPLMGetDataRefsByIndex(0, int(all.size()), all.data());
    int n = 0;
    for (XPLMDataRef r : all) {
        XPLMDataRefInfo_t info{};
        info.structSize = sizeof info;
        XPLMGetDataRefInfo(r, &info);
        if (!info.name || !worthWatching(info.name)) continue;
        Watch::Slot s{r, 0, n, 1};
        for (int type : {xplmType_Double, xplmType_Float, xplmType_Int, xplmType_FloatArray, xplmType_IntArray}) if (!s.type && (info.type & type)) s.type = type;
        if (!s.type) continue;
        if (s.type == xplmType_FloatArray) s.count = XPLMGetDatavf(r, nullptr, 0, 0);
        if (s.type == xplmType_IntArray) s.count = XPLMGetDatavi(r, nullptr, 0, 0);
        s.count = std::min(s.count, 64);
        if (s.count < 1) continue;
        n += s.count;
        watch.slots.push_back(s);
    }
    watch.words = words;
    watch.off.assign(size_t(n), 0);
    watch.on = watch.last = watch.off;
    watch.in.assign(size_t(n), 1);
    watch.state = Watch::Quiet;
    watch.next = clockNow();
}

void readWatch(bool set) {
    if (watch.state != Watch::Ready && watch.state != Watch::Found) return;
    watch.state = Watch::Reading;
    watch.set = set;
    watch.looks = 0;
    watch.next = clockNow() + 0.3;
}

void listFound() {
    struct Hit { int points = 0; std::string name; double was = 0, now = 0; };
    std::vector<Hit> hits;
    for (const auto &s : watch.slots) for (int k = 0; k < s.count; ++k) {
        const size_t i = size_t(s.first) + size_t(k);
        if (!watch.in[i]) continue;
        const std::string n = slotName(s, k);
        hits.push_back({likely(n, watch.words, watch.off[i], watch.on[i]), n, watch.off[i], watch.on[i]});
    }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b) { return a.points > b.points; });
    watch.found = "\"count\":" + std::to_string(hits.size()) + ",\"found\":[";
    for (size_t i = 0; i < hits.size() && i < 12; ++i) {
        const std::string v = "\"was\":" + withDigits(hits[i].was, 4) + ",\"now\":" + withDigits(hits[i].now, 4);
        watch.found += std::string(i ? "," : "") + "{\"name\":" + ::quoted(hits[i].name) + "," + v + ",\"when\":" + ::quoted(conditionFor(hits[i].name, hits[i].was, hits[i].now)) + "}";
    }
    watch.found += "]";
}

// A few looks, a moment apart: what changes between them changes by itself.
void runWatch() {
    if ((watch.state != Watch::Quiet && watch.state != Watch::Reading) || clockNow() < watch.next) return;
    std::vector<double> now = watch.last;
    lookAround(now);
    if (watch.looks) for (size_t i = 0; i < now.size(); ++i) if (!same(now[i], watch.last[i]) || !std::isfinite(now[i])) watch.in[i] = 0;
    watch.last = std::move(now);
    watch.next = clockNow() + 0.4;
    if (++watch.looks < 3) return;
    if (watch.state == Watch::Quiet) { watch.off = watch.last; watch.state = Watch::Ready; ++editTurn; return; }
    for (size_t i = 0; i < watch.last.size(); ++i) {
        if (!watch.in[i]) continue;
        const double v = watch.last[i];
        if (!watch.set) watch.in[i] = same(v, watch.off[i]);
        else watch.in[i] = watch.knowOn ? same(v, watch.on[i]) : !same(v, watch.off[i]);
    }
    if (watch.set && !watch.knowOn) { watch.on = watch.last; watch.knowOn = true; }
    if (watch.set) { listFound(); watch.state = Watch::Found; }
    else watch.state = Watch::Ready;
    ++editTurn;
}

// ---- the phone ----

bool oldCode = false;      // a new code could not be saved: the file still has the one before, which is to be good no more

void startPhone() {
    phone.stop();
    if (!settings.phone || oldCode) return;
    const std::string html = "text/html; charset=utf-8", css = "text/css; charset=utf-8", js = "text/javascript; charset=utf-8";
    const std::vector<std::array<std::string, 3>> files = {{"/", "index.html", html}, {"/app.css", "app.css", css}, {"/typing.js", "typing.js", js},
        {"/edit.js", "edit.js", js}, {"/app.js", "app.js", js}, {"/link.js", "remote.js", js}};      // out there the line goes to us, not to X-Plane
    Page p;
    for (const auto &f : files) p[f[0]] = {f[2], slurp(pageFolder() / f[1])};
    for (const char *f : {"Roboto-Regular", "Roboto-Bold", "RobotoCondensed-Regular"}) {       // X-Plane's, where app.css looks for them
        std::string data = slurp(fs::u8path(systemPath()) / "Resources" / "fonts" / (std::string(f) + ".ttf"));
        if (!data.empty()) p["/fonts/" + std::string(f) + ".ttf"] = {"font/ttf", std::move(data)};
    }
    if (!phone.start(settings.phone == 2, code, std::move(p))) { say("could not start the page for a phone"); return; }
    say(settings.phone == 2 ? "the checklist can be opened in the home network" : "the checklist can be opened in a browser on this PC");
}
void setPhone(int v) {
    if (v && oldCode) { code = newCode(); oldCode = !saveKey(); }
    if (oldCode) v = 0;
    settings.phone = v;
    saveSettings();
    startPhone();
    tellPages();
}

std::string numbers(const std::vector<int> &v) {
    std::string out = "[";
    for (int n : v) out += (out.size() > 1 ? "," : "") + std::to_string(n);
    return out + "]";
}
const Item *item();
int section();
bool runCommand(const std::string &name);

// What was pressed out there, and what there is to see. Phone.h only lets through what is on its list.
void runPhone() {
    if (!phone.on()) return;
    for (const auto &p : phone.pressed()) {
        if (p.of != session.revision() && p.name.compare(0, 9, "settings/") != 0) continue;       // pressed in a checklist that is gone: it would tick something else
        if (!p.number) runCommand("checkdeck/" + p.name);
        else if (XPLMDataRef r = XPLMFindDataRef(("checkdeck/" + p.name).c_str())) XPLMSetDatai(r, p.value);
    }
    static int of = -1;
    if (of != session.revision()) { of = session.revision(); phone.tell("list", session.json().empty() ? "null" : session.json()); }
    phone.tell("state", "{\"revision\":" + std::to_string(session.revision()) + ",\"name\":" + ::quoted(list.profile().name) + ",\"note\":" + ::quoted(session.note()) +
        ",\"ticks\":" + numbers(list.ticks()) + ",\"met\":" + numbers(list.met()) + ",\"current\":" + std::to_string(list.current()) +
        ",\"current_has_view\":" + std::to_string(int(item() && !item()->at.empty())) + ",\"section\":" + std::to_string(section()) +
        ",\"choice\":" + std::to_string(list.choice()) + ",\"look_at\":" + std::to_string(look.on() ? look.item() : -1) +
        ",\"settings/self_tick\":" + std::to_string(settings.selfTick) + ",\"settings/look_back_seconds\":" + std::to_string(settings.lookBack) +
        ",\"settings/auto_next\":" + std::to_string(settings.autoNext) + ",\"livery_offer\":" + ::quoted(session.offer()) + "}");
}

// What the page last asked for, and what came of it.
struct { int id = 0, of = 0; Answer came; } answer;      // of: the revision it left

// The first line is "id" and "revision" of the page that asks, and the key. The rest is the
// change (Edit.h) or one of ours. The answer, with the same id, is in checkdeck/edit_state.
// NOLINTNEXTLINE(readability-function-*): from before the limits
void onEdit(const std::string &asked) {
    std::istringstream in(asked);
    std::string first, word, given;
    int id = 0, of = -1;
    in >> id >> of >> given;
    if (key.empty() || given != key) { say("a change without the right key was refused"); return; }
    std::getline(in, first);
    std::string what((std::istreambuf_iterator<char>(in)), {});
    while (!what.empty() && (what.back() == '\0' || what.back() == '\n')) what.pop_back();
    answer.id = id;
    answer.came = {};
    const auto line = what.find('\n');
    std::istringstream words(what.substr(0, line));
    const std::string more = line == std::string::npos ? "" : what.substr(line + 1);
    std::string rest;
    words >> word;
    std::getline(words, rest);
    if (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
    if (word == "pick" && cockpit.headset()) answer.came.error = "Take the headset off for this: it needs clicks on the screen.";
    else if (word == "pick") { if (cockpit.inside()) pick.start(rest); else answer.came.error = "Go to the 3D cockpit first."; }
    else if (word == "pick_click") {           // as a click there would, in parts of the screen's width and height
        double x = 0.5, y = 0.5;
        std::istringstream(rest) >> x >> y;
        const Box all = screenBox();
        const double width = all.r - all.l, height = all.t - all.b;
        clickPick(x * width, y * height, width, height);
    }
    else if (word == "pick_end") endPick(true);
    else if (word == "watch") startWatch(rest);
    else if (word == "watch_set") readWatch(true);
    else if (word == "watch_back") readWatch(false);
    else if (word == "watch_end") watch = Watch();
    else if (word == "phone") setPhone(rest == "2" ? 2 : rest == "1");
    else if (word == "phone_code") {
        code = newCode();
        oldCode = !saveKey();
        if (!oldCode) { startPhone(); tellPages(); }
        else setPhone(0);                      // the old code would be good again after a restart: so nobody gets in
    }
    else if (word == "files") session.listFiles();
    else if (word == "use") answer.came = session.use(rest);
    else if (word == "liveries") session.askLiveries(rest);
    else if (word == "link" || word == "unlink") answer.came = session.link(rest, more, word == "link");
    else if (word == "others") answer.came = session.useForOthers(rest);
    else if (word == "undo_links") session.takeBackLinks();
    else if (word == "create") answer.came = session.create(readOrder(rest, more));
    else if (of != session.revision()) answer.came.error = "The checklist changed in the meantime. Please do that once more.";
    else if (word == "undo") answer.came = session.takeBack();
    else answer.came = session.change(what);
    answer.of = session.revision();
    ++editTurn;
}

const std::string &editState() {
    static std::string text;
    static std::pair<int, int> made{-1, -1};
    const std::pair<int, int> turn{editTurn, session.turn()};
    if (made == turn) return text;
    made = turn;
    static const char *const picks[] = {"", "first", "aside", "second", "done", "missed"}, *const watches[] = {"", "quiet", "ready", "reading", "found"};
    return text = "{\"id\":" + std::to_string(answer.id) + ",\"revision\":" + std::to_string(answer.of) + ",\"error\":" + ::quoted(answer.came.error) + ",\"section\":" + std::to_string(answer.came.section) +
        ",\"item\":" + std::to_string(answer.came.item) + ",\"undo\":" + std::to_string(session.steps()) +
        ",\"pick\":{\"step\":\"" + picks[int(pick.state())] + "\"" + (pick.found().empty() ? "" : "," + pick.found()) + "},\"watch\":{\"step\":\"" + watches[watch.state] +
        "\",\"again\":" + (watch.knowOn ? "true" : "false") + (watch.found.empty() ? "" : "," + watch.found) + "},\"files\":" + session.overview().files() + ",\"others\":" + session.overview().others() +
        ",\"liveries\":" + session.overview().liveries() + ",\"undo_links\":" + std::to_string(session.linkSteps()) +
        ",\"made\":[" + std::to_string(session.made().items) + "," + std::to_string(session.made().linked) + "," + std::to_string(session.made().left) + "]}";
}

// ---- commands ----

int inRange(int v, int low, int high) { return std::clamp(v, low, high); }

void setSetting(const Setting &s, int v) {
    v = inRange(v, s.low, s.high);
    if (settings.*s.value == v) return;
    settings.*s.value = v;
    if (s.value == &Settings::aircraftFolderFirst) session.otherFolderFirst(); else saveSettings();
}

int section() { return list.sectionOf(list.current()); }
void pickChoice(int c) {
    const int before = list.current();
    list.setChoice(c);
    if (list.current() != before) look.follow(false);         // it went to the other approach: the eye does not stay at this one
}
void lookToggle() { if (look.on()) look.goHome(); else look.lookAt(list.current()); }

// X-Plane's lists of commands for keys and joysticks make headings out of what comes before the
// last slash, and sort by name below it. So: the everyday ones on top, the others in groups.
struct Command { const char *name, *text; void (*run)(); XPLMCommandRef ref; } commands[] = {
    {"checkdeck/next_and_look", "Tick this item, then look at the next one", [] { list.next(settings.autoNext); look.follow(true); }, nullptr},
    {"checkdeck/next", "Tick this item and go to the next", [] { list.next(settings.autoNext); look.follow(false); }, nullptr},
    {"checkdeck/back", "Untick the last item and return to it", [] { list.back(); look.follow(false); }, nullptr},
    {"checkdeck/look", "Look at this item, press again to look back", lookToggle, nullptr},
    {"checkdeck/show_or_hide", "Show or hide the checklist window", [] { window.show(!window.shown()); }, nullptr},
    {"checkdeck/item/next", "Go to the next item, ticking nothing", [] { list.step(1); look.follow(false); }, nullptr},
    {"checkdeck/item/previous", "Go to the previous item, ticking nothing", [] { list.step(-1); look.follow(false); }, nullptr},
    {"checkdeck/item/toggle", "Tick or untick this item", [] { list.toggle(list.current(), settings.autoNext); look.follow(false); }, nullptr},
    {"checkdeck/item/look_back", "Look back to where you were", [] { look.goHome(); }, nullptr},
    {"checkdeck/section/next", "Go to the next section", [] { list.moveSection(1); look.follow(false); }, nullptr},
    {"checkdeck/section/previous", "Go to the previous section", [] { list.moveSection(-1); look.follow(false); }, nullptr},
    {"checkdeck/section/next_choice", "Pick the next choice, such as the approach", [] {
        const int n = int(list.profile().choices.size());
        if (n) pickChoice((list.choice() + 1) % n);
    }, nullptr},
    {"checkdeck/section/reset", "Reset this section", [] { list.resetSection(section()); look.follow(false); }, nullptr},
    {"checkdeck/checklist/reset", "Reset the whole checklist", [] { session.restart(); }, nullptr},
    {"checkdeck/checklist/reload", "Read the checklist file again", [] { session.readAgain(); }, nullptr},
    {"checkdeck/checklist/change", "Change to the checklist this livery uses, when CheckDeck asks", [] { session.takeOffer(); }, nullptr},
    {"checkdeck/checklist/stay", "Stay with this checklist, when CheckDeck asks", [] { session.stay(); }, nullptr},
    {"checkdeck/checklist/self_tick", "Turn ticking by itself on or off", [] { setSetting(kSettings[0], !settings.selfTick); }, nullptr},
    {"checkdeck/checklist/auto_next", "Turn going on to the next section by itself on or off", [] { setSetting(kSettings[6], !settings.autoNext); }, nullptr},
    {"checkdeck/window/toggle", "Show the checklist window, or hide it when it shows", [] { window.show(!window.shown()); }, nullptr},
    {"checkdeck/window/show", "Show the checklist window", [] { window.show(true); }, nullptr},
    {"checkdeck/window/hide", "Hide the checklist window", [] { window.show(false); }, nullptr},
    {"checkdeck/window/pop_out", "Move the checklist out of X-Plane, or back in", [] { window.moveOutOrIn(); }, nullptr},
};

bool runCommand(const std::string &name) {
    for (const auto &c : commands) if (name == c.name) { safely(c.name, c.run); return true; }
    return false;
}

int onCommand(XPLMCommandRef, XPLMCommandPhase phase, void *c) {
    const Command *command = static_cast<Command *>(c);
    if (phase == xplm_CommandBegin) safely(command->name, command->run);
    return 0;
}

// ---- datarefs we offer: for the page, and for keys, displays and other plugins ----

int ints(const std::vector<int> &v, int *out, int offset, int max) {
    if (!out) return int(v.size());
    int n = 0;
    if (offset < 0) return 0;
    for (; n < max && offset + n < int(v.size()); ++n) out[n] = v[offset + n];
    return n;
}
int bytes(const std::string &s, void *out, int offset, int max) {
    if (!out) return int(s.size());
    const int n = offset < 0 ? 0 : std::max(0, std::min(max, int(s.size()) - offset));
    if (!n) return 0;
    std::memcpy(out, s.data() + offset, size_t(n));
    return n;
}

std::vector<XPLMDataRef> offered;
using GetInt = int (*)(void *);
using SetInt = void (*)(void *, int);
using Text = const std::string &(*)();

struct Int { GetInt get; SetInt set; void *ref; };
std::deque<Int> offeredInts;           // X-Plane keeps their addresses

void offerInt(const char *name, GetInt get, SetInt set = nullptr, void *ref = nullptr) {
    offeredInts.push_back({get, set, ref});
    Int *i = &offeredInts.back();
    offered.push_back(XPLMRegisterDataAccessor(name, xplmType_Int, set != nullptr,
        [](void *r) { const Int *x = static_cast<Int *>(r); return x->get(x->ref); },
        [](void *r, int v) { const Int *x = static_cast<Int *>(r); if (x->set) safely("a dataref", [&] { x->set(x->ref, v); }); },
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, i, i));
}
void offerInts(const char *name, XPLMGetDatavi_f get) {
    offered.push_back(XPLMRegisterDataAccessor(name, xplmType_IntArray, 0, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, get, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr));
}
void offerText(const char *name, Text text) {
    offered.push_back(XPLMRegisterDataAccessor(name, xplmType_Data, 0, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr,
        [](void *t, void *o, int at, int max) {
            int n = 0;
            safely("a dataref", [&] { n = bytes(reinterpret_cast<Text>(t)(), o, at, max); });
            return n;
        }, nullptr,
        reinterpret_cast<void *>(text), nullptr));
}

const std::string kNone;
constexpr int kLongestEdit = 65536;    // bytes in one change
const Item *item() { return list.current() < 0 ? nullptr : &list.profile().items[list.current()]; }

// Every linked item with its conditions and what the aircraft says now, for the page that
// shows them: [{"item":3,"when":[{"text":"a/b = 1","now":0}]}]. "now" is null without a dataref.
const std::string &links() {
    static std::string text;
    static double made = -1;
    static int of = -1;
    const double now = clockNow();
    if (of == session.revision() && now - made < 0.4) return text;
    made = now;
    of = session.revision();
    text = "[";
    const auto &items = list.profile().items;
    for (size_t i = 0; i < items.size(); ++i) {
        if (items[i].when.empty()) continue;
        text += std::string(text.size() > 1 ? "," : "") + "{\"item\":" + std::to_string(i) + ",\"when\":[";
        for (size_t c = 0; c < items[i].when.size(); ++c) {
            const Condition &w = items[i].when[c];
            double v = 0;
            const std::string number = readSide(w.a.name.empty() ? w.b : w.a, v) && std::isfinite(v) ? withDigits(v, 6) : "null";
            text += std::string(c ? "," : "") + "{\"text\":" + ::quoted(w.text) + ",\"now\":" + number + "}";
        }
        text += "]}";
    }
    return text += "]";
}

int doneInFlight(bool count) {      // items ticked, or items there are, in the checklists of this flight
    int n = 0;
    const auto &p = list.profile();
    for (int s = 0; s < int(p.sections.size()); ++s)
        if (list.inFlow(s)) n += count ? p.sections[s].count : list.ticked(s);
    return n;
}

// NOLINTNEXTLINE(readability-function-*): from before the limits
void offerAll() {
    offerInt("checkdeck/revision", [](void *) { return session.revision(); });          // goes up when a checklist is read
    offerText("checkdeck/version", []() -> const std::string & { static const std::string v = CHECKDECK_VERSION; return v; });
    offerText("checkdeck/name", []() -> const std::string & { return list.profile().name; });
    offerText("checkdeck/file", []() -> const std::string & { return session.file(); });
    offerText("checkdeck/note", []() -> const std::string & { return session.note(); });
    offerText("checkdeck/livery", []() -> const std::string & { return session.livery(); });              // its folder; empty: the aircraft's own paint
    offerText("checkdeck/livery_offer", []() -> const std::string & { return session.offer(); });       // the name of its checklist, while the ticks in another one are in the way
    offerText("checkdeck/livery_info", []() -> const std::string & { return session.liveryInfo(); });
    offerInt("checkdeck/editing", [](void *) { return int(editing); }, [](void *, int v) { editing = v != 0; });       // the page's: no other checklist now
    offerText("checkdeck/json", []() -> const std::string & { return session.json(); });
    offerText("checkdeck/links", links);
    offerInts("checkdeck/ticks", [](void *, int *o, int at, int max) { return ints(list.ticks(), o, at, max); });
    offerInts("checkdeck/met", [](void *, int *o, int at, int max) { return ints(list.met(), o, at, max); });
    offerInt("checkdeck/items", [](void *) { return doneInFlight(true); });
    offerInt("checkdeck/items_done", [](void *) { return doneInFlight(false); });

    offerInt("checkdeck/current", [](void *) { return list.current(); }, [](void *, int i) { list.setCurrent(i); look.follow(false); });
    offerText("checkdeck/current_text", []() -> const std::string & { return item() ? item()->text : kNone; });
    offerText("checkdeck/current_action", []() -> const std::string & { return item() ? item()->action : kNone; });
    offerText("checkdeck/current_panel", []() -> const std::string & { return item() ? item()->panel : kNone; });
    offerInt("checkdeck/current_tick", [](void *) { return item() ? list.ticks()[list.current()] : 0; });
    offerInt("checkdeck/current_met", [](void *) { return item() ? list.met()[list.current()] : -1; });
    offerInt("checkdeck/current_has_view", [](void *) { return int(item() && !item()->at.empty()); });

    offerInt("checkdeck/section", [](void *) { return section(); }, [](void *, int s) { list.setSection(s); look.follow(false); });
    offerText("checkdeck/section_name", []() -> const std::string & { return section() < 0 ? kNone : list.profile().sections[section()].name; });
    offerInt("checkdeck/section_items", [](void *) { return section() < 0 ? 0 : list.profile().sections[section()].count; });
    offerInt("checkdeck/section_done", [](void *) { return list.ticked(section()); });
    offerInt("checkdeck/sections", [](void *) { return int(list.profile().sections.size()); });

    offerInt("checkdeck/choice", [](void *) { return list.choice(); }, [](void *, int i) { pickChoice(i); });
    offerText("checkdeck/choice_name", []() -> const std::string & {
        return list.choice() < int(list.profile().choices.size()) ? list.profile().choices[list.choice()] : kNone;
    });
    // Write an item's number to look at it, -1 to look back.
    offerInt("checkdeck/look_at", [](void *) { return look.on() ? look.item() : -1; }, [](void *, int i) {
        if (i < 0) look.goHome();
        else look.lookAt(i);
    });
    offerInt("checkdeck/window_open", [](void *) { return int(window.shown()); }, [](void *, int v) { window.show(v != 0); });
    offerInt("checkdeck/window_popped_out", [](void *) { return int(outside.shown()); });
    offerInt("checkdeck/window_own_frame", [](void *) { return int(inside.movable()); });
    offerInt("checkdeck/window_drag", [](void *) { return inside.hold(); }, [](void *, int v) { inside.drag(std::clamp(v, int(Drop), int(Left))); });
    offerInt("checkdeck/keyboard", [](void *) { return int(window.hasKeys()); }, [](void *, int v) { window.takeKeys(v != 0); });
    offerText("checkdeck/edit_state", editState);
    // The page's changes to the checklist: text, see onEdit. It can come in several pieces.
    offered.push_back(XPLMRegisterDataAccessor("checkdeck/edit", xplmType_Data, 1, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        [](void *, void *o, int at, int max) { return bytes(kNone, o, at, max); }, [](void *, void *in, int at, int n) {
            static std::string text;
            if (at <= 0) text.clear();
            if (!in || n <= 0 || at < 0 || size_t(at) != text.size() || n > kLongestEdit - at) { text.clear(); return; }     // not the next piece
            text.append(static_cast<const char *>(in), size_t(n));
            const auto end = text.find("\n.\n");             // a line with only a dot ends it
            if (end == std::string::npos) return;
            const std::string whole = text.substr(0, end);
            text.clear();
            safely("a change", [&] { onEdit(whole); });
        }, nullptr, nullptr));
    offerInt("checkdeck/ring_shape", [](void *) { return 0; });               // for ring.obj, which gets its number another way
    // Write only: they do something once and read -1.
    offerInt("checkdeck/toggle", [](void *) { return -1; }, [](void *, int i) { list.toggle(i, settings.autoNext); look.follow(false); });
    offerInt("checkdeck/reset_section", [](void *) { return -1; }, [](void *, int i) { list.resetSection(i); look.follow(false); });

    for (int i = 0; i < kPilotSettings; ++i) {       // the window's place is ours alone
        static std::string names[kPilotSettings];
        names[i] = std::string("checkdeck/settings/") + kSettings[i].name;
        offerInt(names[i].c_str(), [](void *s) { return settings.*static_cast<const Setting *>(s)->value; },
            [](void *s, int v) { setSetting(*static_cast<const Setting *>(s), v); }, const_cast<Setting *>(&kSettings[i]));
    }
}

// DataRefTool and DataRefEditor list a plugin's datarefs when told their names.
void tellDatarefTools() {
    for (const char *tool : {"com.leecbaker.datareftool", "xplanesdk.examples.DataRefEditor"}) {
        const XPLMPluginID id = XPLMFindPluginBySignature(tool);
        if (id == XPLM_NO_PLUGIN_ID) continue;
        for (XPLMDataRef r : offered) {
            XPLMDataRefInfo_t info{};
            info.structSize = sizeof(info);
            XPLMGetDataRefInfo(r, &info);
            if (info.name) XPLMSendMessageToPlugin(id, 0x01000000, const_cast<char *>(info.name));
        }
    }
}

// ---- running ----

double lastCheck = 0;
bool told = false;

// For the log: what this aircraft does not have, after an update of it for instance.
void tellSilent() {
    const auto &met = list.met();
    const int silent = int(std::count(met.begin(), met.end(), -2));
    if (silent == silentTold) return;
    silentTold = silent;
    if (!silent) return;
    std::set<std::string> names;
    for (size_t i = 0; i < met.size(); ++i) {
        if (met[i] != -2) continue;
        double v = 0;
        for (const auto &w : list.profile().items[i].when) for (const Side *s : {&w.a, &w.b}) if (!s->name.empty() && !readSide(*s, v)) names.insert(s->name);
    }
    std::string all;
    for (const auto &x : names) all += " " + x;
    say(std::to_string(silent) + " items cannot check themselves." + (all.empty() ? "" : " This aircraft does not have:" + all));
}
double loading = 0;        // since when the old aircraft is gone and the new one not there yet; 0: it is there

bool between() { return loading && clockNow() - loading < 180; }        // two aircraft

// After the flight model: the checklist and the view.
void everyFrame() {
    if (between()) return;
    if (!told) { told = true; tellDatarefTools(); }
    const double now = clockNow();
    if (list.loaded() && now - lastCheck >= 0.2) {
        const int before = list.current();
        const bool done = list.sectionDone(list.sectionOf(before));
        list.update(readSide, std::clamp(now - lastCheck, 0.0, 0.5), settings.selfTick);
        lastCheck = now;
        tellSilent();
        // The switch was just set while we looked at it: on to the next one.
        if (look.on() && look.item() == before && list.current() != before) look.follow(true);
        else if (!done && look.on() && look.item() == before && list.sectionDone(list.sectionOf(before))) look.goHome();
    }
    if (session.liveryWaits() && !look.on() && !pick.on() && !(editing && window.shown())) session.checkLivery();
    runPhone();
    look.everyFrame(settings.lookBack);
    if (pick.everyFrame()) ++editTurn;
    runWatch();
}

// Before it: whatever makes or removes a window or an object.
void everyWindow() {
    if (between()) return;
    banner.loadFont();
    pickWindow.show();
    showRing();
    ringInVr.show();
    inside.everyFrame();
    window.everyFrame();
}

float pace() { return look.idle() && !inside.busy() && !pick.on() && !ringInVr.shown() ? (phone.on() ? 0.05f : 0.2f) : -1.0f; }
float tick(float, float, int, void *) {
    safely("a frame", everyFrame);
    return pace();
}
float makeTick(float, float, int, void *) {
    safely("the windows", everyWindow);
    return pace();
}

void lookBackNow() {
    endPick(true);
    look.endNow();
    showRing();
}

XPLMMenuID menu = nullptr;
int menuItem = -1;

} // namespace

PLUGIN_API int XPluginStart(char *name, char *sig, char *desc) {
    std::snprintf(name, 256, "CheckDeck");            // the SDK gives us 256 for each
    std::snprintf(sig, 256, "com.checkdeck.xplane");
    std::snprintf(desc, 256, "A checklist that shows you each control, and can tick itself.");
    XPLMEnableFeature("XPLM_USE_NATIVE_PATHS", 1);
    XPLMEnableFeature("XPLM_USE_NATIVE_WIDGET_WINDOWS", 1);
    say(std::string("version ") + CHECKDECK_VERSION);
    cockpit.find();
    for (auto &c : commands) c.ref = XPLMCreateCommand(c.name, c.text);
    offerAll();
    menuItem = XPLMAppendMenuItem(XPLMFindPluginsMenu(), "CheckDeck", nullptr, 0);
    menu = XPLMCreateMenu("CheckDeck", XPLMFindPluginsMenu(), menuItem, nullptr, nullptr);
    const std::pair<const char *, const char *> entries[] = {
        {"Show or hide the checklist", "checkdeck/show_or_hide"}, {"Look at this item", "checkdeck/look"},
        {"Done, look at next", "checkdeck/next_and_look"}, {"Reset this section", "checkdeck/section/reset"},
        {"Reset the whole checklist", "checkdeck/checklist/reset"}, {"Read the checklist file again", "checkdeck/checklist/reload"}};
    for (const auto &e : entries) XPLMAppendMenuItemWithCommand(menu, e.first, XPLMFindCommand(e.second));
    return 1;
}

PLUGIN_API int XPluginEnable() {
    for (auto &c : commands) XPLMRegisterCommandHandler(c.ref, onCommand, 1, &c);
    XPLMCreateFlightLoop_t p{};
    p.structSize = sizeof(p);
    p.phase = xplm_FlightLoop_Phase_AfterFlightModel;
    p.callbackFunc = tick;
    loop = XPLMCreateFlightLoop(&p);
    p.phase = xplm_FlightLoop_Phase_BeforeFlightModel;
    p.callbackFunc = makeTick;
    makeLoop = XPLMCreateFlightLoop(&p);
    XPLMScheduleFlightLoop(loop, 0.2f, 1);
    XPLMScheduleFlightLoop(makeLoop, 0.2f, 1);
    safely("starting", [] {
        findKey();
        settings = Settings();                 // nothing of the time before we were turned off
        settings.read(slurp(settingsFile()));
        saved = settings;
        told = editing = false;
        watch = Watch();
        loading = 0;
        session.turnedOn();
        startPhone();
    });
    return 1;
}

PLUGIN_API void XPluginDisable() {
    phone.stop();
    lookBackNow();
    pickWindow.show();
    saveSettings();
    window.notSoon();
    inside.end();
    outside.end();
    if (loop) { XPLMDestroyFlightLoop(loop); loop = nullptr; }
    if (makeLoop) { XPLMDestroyFlightLoop(makeLoop); makeLoop = nullptr; }
    ringInVr.drop();
    for (auto &c : commands) XPLMUnregisterCommandHandler(c.ref, onCommand, 1, &c);
}

PLUGIN_API void XPluginStop() {
    ringInVr.unload();
    banner.unload();
    for (auto r : offered) XPLMUnregisterDataAccessor(r);
    offered.clear();
    if (menu) XPLMDestroyMenu(menu);
    if (menuItem >= 0) XPLMRemoveMenuItem(XPLMFindPluginsMenu(), menuItem);
}

PLUGIN_API void XPluginReceiveMessage(XPLMPluginID, int message, void *param) {
    // Nothing of the old aircraft is read, written or drawn while X-Plane takes it apart.
    if (message == XPLM_MSG_PLANE_UNLOADED && intptr_t(param) == XPLM_USER_AIRCRAFT) safely("leaving an aircraft", [] {
        look.letGo();
        endPick(false);
        pickWindow.show();
        showRing();
        ringInVr.drop();
        whileLooking.set(false, list.profile());
        watch = Watch();
        refs.clear();
        window.notSoon();
        loading = clockNow();
    });
    if (message == XPLM_MSG_PLANE_LOADED && intptr_t(param) == XPLM_USER_AIRCRAFT) safely("loading a checklist", [] {
        loading = 0;
        look.forgetSeat();
        endPick(false);
        watch = Watch();
        session.newAircraft();
        if (settings.openWithAircraft && list.loaded()) window.showSoon();
    });
    // Comes once for each change, after the aircraft and after a new flight. While an eye is on or
    // something is being edited it waits: see everyFrame.
    if (message == XPLM_MSG_LIVERY_LOADED && intptr_t(param) == XPLM_USER_AIRCRAFT) session.newLivery();
    // The head is the pilot's from here on: whatever was moving the view is over.
    if (message == XPLM_MSG_ENTERED_VR) safely("going into VR", [] { lookBackNow(); pickWindow.show(); });
    // X-Plane keeps the zoom in its preferences: ours must not be the one it finds there.
    if (message == XPLM_MSG_WILL_WRITE_PREFS) safely("saving", [] { lookBackNow(); saveSettings(); });
    if (message == XPLM_MSG_AIRPORT_LOADED && list.loaded()) safely("a new flight", [] { session.newFlight(); });
}
