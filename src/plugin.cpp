// CheckDeck: a checklist that can look at each control and tick itself.
// Everything X-Plane is in this file; Checklist and Eye know nothing about it.
#include "Checklist.h"
#include "Eye.h"

#include <XPLMDataAccess.h>
#include <XPLMDisplay.h>
#include <XPLMMenus.h>
#include <XPLMPanelGraphics.h>
#include <XPLMPlanes.h>
#include <XPLMPlugin.h>
#include <XPLMProcessing.h>
#include <XPLMUtilities.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

constexpr char kApp[] = "com.checkdeck.efb";   // the page's folder
constexpr int kCockpit3D = 1026;                // sim/graphics/view/view_type in the 3D cockpit; the SDK has no name for it
constexpr double kMove = 0.6;                  // seconds for the view to travel
constexpr double kAirborneLook = 5;            // in flight the view comes back by itself after this long

Checklist list;
int revision = 0;
std::string note;        // why there is no checklist, for the menu and the page

void say(const std::string &s) { XPLMDebugString(("CheckDeck: " + s + "\n").c_str()); }

std::string systemPath() { char p[1024] = ""; XPLMGetSystemPath(p); return p; }
fs::path pluginFolder() {
    char p[1024] = "";
    XPLMGetPluginInfo(XPLMGetMyID(), nullptr, p, nullptr, nullptr);
    return fs::u8path(p).parent_path().parent_path();
}
std::string slurp(const fs::path &p) {
    std::ifstream f(p, std::ios::binary);
    std::ostringstream o;
    o << f.rdbuf();
    return o.str();
}

// ---- datarefs we read ----

struct Ref { XPLMDataRef ref = nullptr; int type = 0; double asked = -1e9; };
std::map<std::string, Ref> refs;

bool readSide(const Side &s, double &out) {
    Ref &r = refs[s.name];
    if (!r.ref) {
        const double now = XPLMGetElapsedTime();   // an aircraft may publish its own a little late
        if (now - r.asked < 5) return false;
        r.asked = now;
        r.ref = XPLMFindDataRef(s.name.c_str());
        if (!r.ref) return false;
        r.type = XPLMGetDataRefTypes(r.ref);
    }
    if (s.index >= 0) {
        float f = 0; int i = 0;
        if (r.type & xplmType_FloatArray) { if (XPLMGetDatavf(r.ref, &f, s.index, 1) != 1) return false; out = f; return true; }
        if (r.type & xplmType_IntArray) { if (XPLMGetDatavi(r.ref, &i, s.index, 1) != 1) return false; out = i; return true; }
        return false;
    }
    if (r.type & xplmType_Double) out = XPLMGetDatad(r.ref);
    else if (r.type & xplmType_Float) out = XPLMGetDataf(r.ref);
    else if (r.type & xplmType_Int) out = XPLMGetDatai(r.ref);
    else return false;
    return true;
}

// ---- the eye ----

struct View {
    XPLMDataRef x, y, z, psi, the, fov, seatX, seatY, seatZ, type, ground;
    void find() {
        const std::string v = "sim/graphics/view/", a = "sim/aircraft/view/acf_pe";
        x = XPLMFindDataRef((v + "pilots_head_x").c_str());
        y = XPLMFindDataRef((v + "pilots_head_y").c_str());
        z = XPLMFindDataRef((v + "pilots_head_z").c_str());
        psi = XPLMFindDataRef((v + "pilots_head_psi").c_str());
        the = XPLMFindDataRef((v + "pilots_head_the").c_str());
        fov = XPLMFindDataRef((v + "field_of_view_deg").c_str());
        type = XPLMFindDataRef((v + "view_type").c_str());
        seatX = XPLMFindDataRef((a + "X").c_str());
        seatY = XPLMFindDataRef((a + "Y").c_str());
        seatZ = XPLMFindDataRef((a + "Z").c_str());
        ground = XPLMFindDataRef("sim/flightmodel/failures/onground_any");
    }
    bool cockpit() const { return XPLMGetDatai(type) == kCockpit3D; }
    Pose read() const {
        return {XPLMGetDataf(x), XPLMGetDataf(y), XPLMGetDataf(z), XPLMGetDataf(psi), XPLMGetDataf(the), XPLMGetDataf(fov)};
    }
    void write(const Pose &p) const {
        XPLMSetDataf(x, float(p.x)); XPLMSetDataf(y, float(p.y)); XPLMSetDataf(z, float(p.z));
        XPLMSetDataf(psi, float(p.psi)); XPLMSetDataf(the, float(p.the)); XPLMSetDataf(fov, float(p.fov));
    }
    Vec3 seat() const { return {XPLMGetDataf(seatX), XPLMGetDataf(seatY), XPLMGetDataf(seatZ)}; }
} view;

struct Look {
    enum { Off, Waiting, Going, There, Returning } state = Off;
    int item = -1;
    Pose home, from, to;
    Vec3 seat;                     // X-Plane's own value follows the head, so keep the one from loading
    double began = 0, arrived = 0;
    bool on() const { return state != Off && state != Returning; }
} look;

XPLMWindowID ringWindow = nullptr;
XPLMFlightLoopID loop = nullptr;
XPLMFontHandle font = nullptr;
int fontTries = 0;

void wake() { if (loop) XPLMScheduleFlightLoop(loop, -1, 1); }

void goLook(int item) {
    if (item < 0 || item >= int(list.profile().items.size()) || list.profile().items[item].at.empty()) return;
    const double now = XPLMGetElapsedTime();
    if (look.state == Look::Off) {
        if (!view.cockpit()) {        // one frame later the head is where the cockpit view wants it
            XPLMCommandOnce(XPLMFindCommand("sim/view/3d_cockpit_cmnd_look"));
            look.state = Look::Waiting;
            look.item = item;
            look.began = now;
            wake();
            return;
        }
        look.home = view.read();
    } else if (look.state == Look::Waiting) {
        look.item = item;
        return;
    }
    look.item = item;
    look.from = view.read();
    look.to = lookAt(list.profile().items[item], list.profile().hasSeat ? list.profile().seat : look.seat);
    look.state = Look::Going;
    look.began = now;
    wake();
}

void goHome() {
    if (look.state == Look::Waiting) { look.state = Look::Off; return; }
    if (!look.on()) return;
    look.from = view.read();
    look.to = look.home;
    look.state = Look::Returning;
    look.began = XPLMGetElapsedTime();
    wake();
}

// Stop where the view is. Only the zoom goes back, unless the pilot changed that too.
void letGo() {
    if (look.state != Look::Off && look.state != Look::Waiting) {
        const double fov = XPLMGetDataf(view.fov);
        const bool ours = look.state != Look::There || std::fabs(fov - look.to.fov) < 0.5;
        if (ours) XPLMSetDataf(view.fov, float(look.home.fov));
    }
    look.state = Look::Off;
}

// After a step: follow the checklist if we were looking (or were asked to).
void follow(bool wanted) {
    if (!wanted && !look.on()) return;
    const int i = list.current();
    if (i >= 0 && !list.ticks()[i] && !list.profile().items[i].at.empty()) goLook(i);
    else goHome();
}

void moveView() {
    const double now = XPLMGetElapsedTime();
    if (look.state == Look::Off) return;
    if (look.state == Look::Waiting) {
        if (now - look.began < 0.1 && now >= look.began) return;
        look.state = Look::Off;
        if (view.cockpit()) goLook(look.item);
        return;
    }
    if (!view.cockpit()) {             // left the cockpit: put the seat back, and that is all
        view.write(look.home);
        look.state = Look::Off;
        return;
    }
    if (look.state == Look::There) {
        // The pilot moved on (a quick look, a big pan): the view is theirs.
        if (apart(view.read(), look.to) > 0.35) { letGo(); return; }
        if (!XPLMGetDatai(view.ground) && now - look.arrived > kAirborneLook) goHome();
        return;
    }
    const double t = (now - look.began) / kMove;
    view.write(blend(look.from, look.to, t));
    if (t < 1) return;
    if (look.state == Look::Returning) look.state = Look::Off;
    else { look.state = Look::There; look.arrived = now; }
}

void drawRing(XPLMWindowID w, void *) {
    if (!look.on() || look.state == Look::Waiting || !view.cockpit()) return;
    int l, t, r, b;
    XPLMGetWindowGeometry(w, &l, &t, &r, &b);
    const double width = r - l, height = t - b;
    const Item &item = list.profile().items[look.item];
    const Pose p = view.read();
    const bool good = list.met()[look.item] == 1;
    const uint32_t colour = good ? XPLMMakeColor(0.35f, 0.88f, 0.48f, 1) : XPLMMakeColor(1.0f, 0.42f, 0.10f, 1);
    const uint32_t shade = XPLMMakeColor(0, 0, 0, 0.45f);
    const double age = std::clamp((XPLMGetElapsedTime() - look.began) / (kMove + 0.3), 0.0, 1.0);
    for (const auto &a : item.at) {
        double x, y, scale;
        if (!project(p, a, width, height, x, y, scale)) continue;
        const double radius = std::max((item.ring > 0 ? item.ring : 0.021) * scale, height * 0.022) * (1 + 1.6 * (1 - age));
        XPLMVertex_t v[64];
        for (int i = 0; i < 64; ++i) {
            const double q = i * 6.283185307 / 64;
            v[i].x = float(l + x + radius * std::cos(q));
            v[i].y = float(b + y + radius * std::sin(q));
        }
        XPLMLineLoopWithWidth(shade, 9, v, 64);
        XPLMLineLoopWithWidth(colour, 5, v, 64);
    }
    if (!font) return;
    const std::string line = item.text + (item.set.empty() ? "" : ":  " + item.set);
    const float half = std::max(XPLMFontMeasureString(font, 24, line.c_str()), XPLMFontMeasureString(font, 15, item.where.c_str())) / 2 + 22;
    const float cx = float(l + width / 2), y0 = float(b + height * 0.07);
    const XPLMVertex_t box[4] = {{cx - half, y0}, {cx + half, y0}, {cx + half, y0 + 72}, {cx - half, y0 + 72}};
    XPLMPolygon(XPLMMakeColor(0.06f, 0.08f, 0.12f, 0.88f), box, 4);
    XPLMFontDrawString(font, colour, 24, cx, y0 + 39, line.c_str(), xplm_JustCenter);
    XPLMFontDrawString(font, XPLMMakeColor(0.78f, 0.82f, 0.88f, 1), 15, cx, y0 + 15, item.where.c_str(), xplm_JustCenter);
}

int passClick(XPLMWindowID, int, int, XPLMMouseStatus, void *) { return 0; }
void passKey(XPLMWindowID, char, XPLMKeyFlags, char, void *, int) {}
XPLMCursorStatus passCursor(XPLMWindowID, int, int, void *) { return xplm_CursorDefault; }
int passWheel(XPLMWindowID, int, int, int, int, void *) { return 0; }
void drawNothing(XPLMWindowID, void *) {}

void screen(int &l, int &t, int &r, int &b) {
    bool found = false;               // several full-screen monitors: the first one X-Plane names
    auto take = [&](int, int L, int T, int R, int B) { if (!found) { l = L; t = T; r = R; b = B; found = true; } };
    XPLMGetAllMonitorBoundsGlobal([](int i, int L, int T, int R, int B, void *f) { (*static_cast<decltype(take) *>(f))(i, L, T, R, B); }, &take);
    if (!found) XPLMGetScreenBoundsGlobal(&l, &t, &r, &b);
}

XPLMCreateWindow_t windowParams() {
    XPLMCreateWindow_t p{};
    p.structSize = sizeof(p);
    p.drawWindowFunc = drawNothing;
    p.handleMouseClickFunc = passClick;
    p.handleRightClickFunc = passClick;
    p.handleKeyFunc = passKey;
    p.handleCursorFunc = passCursor;
    p.handleMouseWheelFunc = passWheel;
    return p;
}

// What the checklist wants different while we look (the yoke out of the way), and as it was after.
std::vector<std::pair<XPLMDataRef, double>> changed;
bool looking = false;

double readNumber(XPLMDataRef r) { return XPLMGetDataRefTypes(r) & xplmType_Int ? XPLMGetDatai(r) : XPLMGetDataf(r); }
void writeNumber(XPLMDataRef r, double v) {
    if (XPLMGetDataRefTypes(r) & xplmType_Int) XPLMSetDatai(r, int(v)); else XPLMSetDataf(r, float(v));
}
void setLooking(bool on) {
    if (on == looking) return;
    looking = on;
    if (on) {
        for (const auto &c : list.profile().looking) {
            XPLMDataRef r = c.a.index < 0 ? XPLMFindDataRef(c.a.name.c_str()) : nullptr;
            if (!r || !XPLMCanWriteDataRef(r)) continue;
            changed.emplace_back(r, readNumber(r));
            writeNumber(r, c.b.number);
        }
    } else {
        for (auto i = changed.rbegin(); i != changed.rend(); ++i) writeNumber(i->first, i->second);
        changed.clear();
    }
}

// The ring's window covers the screen but takes no clicks, and only exists on
// screen while there is a ring in it.
void showRing() {
    const bool want = look.on() && look.state != Look::Waiting;
    setLooking(want);
    if (want && !ringWindow) {
        XPLMCreateWindow_t p = windowParams();
        screen(p.left, p.top, p.right, p.bottom);
        p.visible = 1;
        p.drawWindowFunc = drawRing;
        p.decorateAsFloatingWindow = xplm_WindowDecorationNone;
        p.layer = xplm_WindowLayerFlightOverlay;
        p.contentType = xplm_WindowContentTypePanelGraphics;
        ringWindow = XPLMCreateWindowEx(&p);
    } else if (!want && ringWindow) {
        XPLMDestroyWindow(ringWindow);
        ringWindow = nullptr;
    }
}

// ---- the checklist window ----

XPLMWindowID page = nullptr;

std::string fileUrl(const fs::path &p) {
    static const char hex[] = "0123456789ABCDEF";
    std::string out = "file:///";
    for (unsigned char c : p.generic_u8string()) {
        if (std::isalnum(c) || std::strchr("/:-_.~", c)) out += char(c);
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

void togglePage() {
    if (page) {
        XPLMSetWindowIsVisible(page, !XPLMGetWindowIsVisible(page));
        return;
    }
    int l, t, r, b;
    XPLMGetScreenBoundsGlobal(&l, &t, &r, &b);
    XPLMCreateWindow_t p = windowParams();
    p.left = l + 60;
    p.top = t - 90;
    p.right = p.left + 460;
    p.bottom = std::max(b + 60, p.top - 760);
    p.visible = 1;
    p.decorateAsFloatingWindow = xplm_WindowDecorationRoundRectangle;
    p.layer = xplm_WindowLayerFloatingWindows;
    p.contentType = xplm_WindowContentTypeBrowser;
    p.browserLoadErrorFunc = [](XPLMWindowID, const char *url, const char *e, void *) {
        say("the page did not load: " + std::string(url ? url : "") + " " + (e ? e : ""));
    };
    page = XPLMCreateWindowEx(&p);
    if (!page) { say("X-Plane could not open the checklist window"); return; }
    XPLMSetWindowTitle(page, "CheckDeck");
    XPLMSetWindowResizingLimits(page, 340, 320, 1100, 1600);
    XPLMWindowSetURL(page, fileUrl(pluginFolder() / kApp / "index.html").c_str());
}

// ---- finding the checklist for this aircraft ----

std::string lower(std::string s) { for (auto &c : s) c = char(std::tolower((unsigned char)c)); return s; }

void loadForAircraft() {
    char file[512] = "", path[1024] = "";
    XPLMGetNthAircraftModel(XPLM_USER_AIRCRAFT, file, path);
    const fs::path folder = fs::u8path(systemPath()) / "Output" / "checkdeck";
    std::error_code ec;
    fs::create_directories(folder, ec);
    if (look.state == Look::Off || look.state == Look::Waiting) look.seat = view.seat();
    letGo();
    setLooking(false);
    refs.clear();
    list.clear();
    note = std::string("No checklist for ") + file;
    std::vector<fs::path> files;
    for (fs::directory_iterator i(folder, ec), end; !ec && i != end; i.increment(ec))
        if (lower(i->path().extension().u8string()) == ".json") files.push_back(i->path());
    std::sort(files.begin(), files.end());
    for (const auto &f : files) {
        Profile p;
        std::string error;
        if (!parseProfile(slurp(f), p, error)) {
            note = f.filename().u8string() + ": " + error;
            say(note);
            continue;
        }
        const bool mine = std::any_of(p.aircraft.begin(), p.aircraft.end(), [&](const std::string &a) { return lower(a) == lower(file); });
        if (!mine) continue;
        note = p.name;
        say("using " + f.filename().u8string() + ": " + std::to_string(p.items.size()) + " items for " + file);
        list.load(std::move(p));
        break;
    }
    if (!list.loaded()) say(note);
    ++revision;
}

// ---- commands ----

enum Do { Next, NextLook, Back, LookNow, Window, SectionNext, SectionBack, Restart, Reload };
struct Command { const char *name, *text; Do what; XPLMCommandRef ref; } commands[] = {
    {"checkdeck/next", "Tick this item and go to the next", Next, nullptr},
    {"checkdeck/next_and_look", "Tick this item, then look at the next one", NextLook, nullptr},
    {"checkdeck/back", "Untick the last item", Back, nullptr},
    {"checkdeck/look", "Look at this item, press again to look back", LookNow, nullptr},
    {"checkdeck/window", "Show or hide the checklist window", Window, nullptr},
    {"checkdeck/next_section", "Go to the next checklist", SectionNext, nullptr},
    {"checkdeck/previous_section", "Go to the previous checklist", SectionBack, nullptr},
    {"checkdeck/restart", "Untick everything", Restart, nullptr},
    {"checkdeck/reload", "Read the checklist files again", Reload, nullptr},
};

void run(Do what) {
    switch (what) {
    case Next: list.next(); follow(false); break;
    case NextLook: list.next(); follow(true); break;
    case Back: list.back(); follow(false); break;
    case LookNow: look.on() ? goHome() : goLook(list.current()); break;
    case Window: togglePage(); break;
    case SectionNext: list.moveSection(1); follow(false); break;
    case SectionBack: list.moveSection(-1); follow(false); break;
    case Restart: goHome(); list.restart(); break;
    case Reload: goHome(); loadForAircraft(); break;
    }
}

int onCommand(XPLMCommandRef, XPLMCommandPhase phase, void *c) {
    if (phase == xplm_CommandBegin) run(static_cast<Command *>(c)->what);
    return 0;
}

// ---- datarefs we offer: how the pages follow and steer us ----

int ints(const std::vector<int> &v, int *out, int offset, int max) {
    if (!out) return int(v.size());
    int n = 0;
    for (; n < max && offset + n < int(v.size()); ++n) out[n] = v[offset + n];
    return n;
}
int bytes(const std::string &s, void *out, int offset, int max) {
    if (!out) return int(s.size());
    const int n = std::max(0, std::min(max, int(s.size()) - offset));
    std::memcpy(out, s.data() + offset, size_t(n));
    return n;
}

std::vector<XPLMDataRef> offered;
using GetInt = int (*)(void *);
using SetInt = void (*)(void *, int);

void offerInt(const char *name, GetInt get, SetInt set = nullptr) {
    offered.push_back(XPLMRegisterDataAccessor(name, xplmType_Int, set != nullptr, get, set, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr));
}
void offerInts(const char *name, XPLMGetDatavi_f get) {
    offered.push_back(XPLMRegisterDataAccessor(name, xplmType_IntArray, 0, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, get, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr));
}
void offerText(const char *name, XPLMGetDatab_f get) {
    offered.push_back(XPLMRegisterDataAccessor(name, xplmType_Data, 0, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, get, nullptr, nullptr, nullptr));
}

void offerAll() {
    offerInt("checkdeck/revision", [](void *) { return revision; });
    offerText("checkdeck/profile", [](void *, void *o, int at, int max) { return bytes(list.profile().json, o, at, max); });
    offerText("checkdeck/note", [](void *, void *o, int at, int max) { return bytes(note, o, at, max); });
    offerInts("checkdeck/ticks", [](void *, int *o, int at, int max) { return ints(list.ticks(), o, at, max); });
    offerInts("checkdeck/met", [](void *, int *o, int at, int max) { return ints(list.met(), o, at, max); });
    offerInt("checkdeck/current", [](void *) { return list.current(); }, [](void *, int i) { list.setCurrent(i); follow(false); });
    offerInt("checkdeck/choice", [](void *) { return list.choice(); }, [](void *, int i) { list.setChoice(i); });
    // Write an item's number to look at it, -1 to look back.
    offerInt("checkdeck/look_at", [](void *) { return look.on() ? look.item : -1; }, [](void *, int i) {
        if (i < 0) goHome();
        else goLook(i);
    });
    // Write only: they do something once and read -1.
    offerInt("checkdeck/toggle", [](void *) { return -1; }, [](void *, int i) { list.toggle(i); follow(false); });
    offerInt("checkdeck/reset_section", [](void *) { return -1; }, [](void *, int i) { list.resetSection(i); follow(false); });
}

// ---- running ----

void loadFont() {
    if (font || fontTries >= 10) return;
    ++fontTries;
    font = XPLMCreateFont(xplm_CharSetUnicode);
    if (font && !XPLMFontAddFace(font, (systemPath() + "Resources/fonts/Roboto-Regular.ttf").c_str())) {
        XPLMDestroyFont(font);
        font = nullptr;
    }
}

double lastCheck = 0;

float tick(float, float, int, void *) {
    loadFont();
    const double now = XPLMGetElapsedTime();
    if (list.loaded() && (now - lastCheck >= 0.2 || now < lastCheck)) {
        const int before = list.current();
        list.update(readSide, std::clamp(now - lastCheck, 0.0, 0.5));
        lastCheck = now;
        // The switch was just set while we looked at it: on to the next one.
        if (look.on() && look.item == before && list.current() != before) follow(true);
        else if (look.on() && look.item == before && list.sectionDone(list.sectionOf(before))) goHome();
    }
    moveView();
    showRing();
    return look.state == Look::Off ? 0.2f : -1.0f;
}

XPLMMenuID menu = nullptr;
int menuItem = -1;

} // namespace

PLUGIN_API int XPluginStart(char *name, char *sig, char *desc) {
    std::strcpy(name, "CheckDeck");
    std::strcpy(sig, "com.checkdeck.xplane");
    std::strcpy(desc, "A checklist that shows you each control and ticks itself.");
    XPLMEnableFeature("XPLM_USE_NATIVE_PATHS", 1);
    XPLMEnableFeature("XPLM_USE_NATIVE_WIDGET_WINDOWS", 1);
    view.find();
    for (auto &c : commands) c.ref = XPLMCreateCommand(c.name, c.text);
    offerAll();
    menuItem = XPLMAppendMenuItem(XPLMFindPluginsMenu(), "CheckDeck", nullptr, 0);
    menu = XPLMCreateMenu("CheckDeck", XPLMFindPluginsMenu(), menuItem, nullptr, nullptr);
    const std::pair<const char *, const char *> entries[] = {
        {"Show or hide the checklist", "checkdeck/window"}, {"Look at this item", "checkdeck/look"},
        {"Tick and look at the next", "checkdeck/next_and_look"}, {"Untick everything", "checkdeck/restart"},
        {"Read the checklist files again", "checkdeck/reload"}};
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
    XPLMScheduleFlightLoop(loop, 0.2f, 1);
    loadForAircraft();
    return 1;
}

PLUGIN_API void XPluginDisable() {
    if (look.state != Look::Off && look.state != Look::Waiting) view.write(look.home);
    look.state = Look::Off;
    showRing();
    if (page) { XPLMDestroyWindow(page); page = nullptr; }
    if (loop) { XPLMDestroyFlightLoop(loop); loop = nullptr; }
    for (auto &c : commands) XPLMUnregisterCommandHandler(c.ref, onCommand, 1, &c);
}

PLUGIN_API void XPluginStop() {
    if (font) XPLMDestroyFont(font);
    for (auto r : offered) XPLMUnregisterDataAccessor(r);
    offered.clear();
    if (menu) XPLMDestroyMenu(menu);
    if (menuItem >= 0) XPLMRemoveMenuItem(XPLMFindPluginsMenu(), menuItem);
}

PLUGIN_API void XPluginReceiveMessage(XPLMPluginID, int message, void *param) {
    if (message == XPLM_MSG_PLANE_LOADED && intptr_t(param) == XPLM_USER_AIRCRAFT) loadForAircraft();
    if (message == XPLM_MSG_AIRPORT_LOADED && list.loaded()) { letGo(); list.restart(); }  // a new flight
}
