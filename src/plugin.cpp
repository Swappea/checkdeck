// CheckDeck: a checklist that can look at each control and tick itself.
// Everything X-Plane is in this file; Checklist and Eye know nothing about it.
#include "Checklist.h"
#include "Edit.h"
#include "Eye.h"
#include "Import.h"
#include "Link.h"
#include "Livery.h"
#include "Number.h"
#include "Phone.h"
#include "Settings.h"

#if IBM
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include <XPLMDataAccess.h>
#include <XPLMDisplay.h>
#include <XPLMInstance.h>
#include <XPLMMenus.h>
#include <XPLMPanelGraphics.h>
#include <XPLMPlanes.h>
#include <XPLMPlugin.h>
#include <XPLMProcessing.h>
#include <XPLMScenery.h>
#include <XPLMUtilities.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <cwchar>
#include <deque>
#include <exception>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

constexpr char kPage[] = "page";                 // the folder with what the window shows
constexpr int kCockpit3D = 1026;                // sim/graphics/view/view_type in the 3D cockpit; the SDK has no name for it
constexpr double kMove = 0.6, kMoveFar = 0.9;  // seconds for the view to travel: at least, and at most

Checklist list;
Settings settings, saved;
int revision = int(std::time(nullptr) % 1000000000);       // goes up with every change of the checklist. Not from 0: a phone may still show what was there before X-Plane started again
int editTurn = 0;       // goes up when the editor has something new to show
int liveryTurn = 0;     // and this for the livery
std::string json;        // the checklist, for the page
std::string file;        // where it was read from, below the X-Plane folder
fs::path filePath;       // the same, whole
std::string fileText;    // and what was in it
std::string note;        // what is wrong, when there is no checklist
std::string livery;      // the folder of the one the aircraft has; empty: the aircraft's own paint
std::string kept;        // the checklist that stays although this livery has another, because of the ticks in it
std::string otherName;     // the name of that other one, while the pilot has not said what to do
int silentTold = 0;      // how many items the log says cannot check themselves

void say(const std::string &s) { XPLMDebugString(("CheckDeck: " + s + "\n").c_str()); }

// Whatever goes wrong in here stays in here: an exception that reaches X-Plane ends it.
template <class Do> void safely(const char *what, Do run) {
    try { run(); }
    catch (const std::exception &e) { say(std::string(what) + " failed: " + e.what()); }
    catch (...) { say(std::string(what) + " failed"); }
}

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

// Seconds. X-Plane's own count stops while it is paused and starts again with a flight, so
// it cannot be waited on.
double clockNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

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

// ---- the eye ----

struct View {
    XPLMDataRef x{}, y{}, z{}, psi{}, the{}, fov{}, right{}, up{}, roll{}, type{}, ground{}, vr{};
    mutable double gave = 0;       // the pitch it was last given, and when
    mutable int gaveAt = -9;
    void find() {
        const std::string v = "sim/graphics/view/";
        x = XPLMFindDataRef((v + "pilots_head_x").c_str());
        y = XPLMFindDataRef((v + "pilots_head_y").c_str());
        z = XPLMFindDataRef((v + "pilots_head_z").c_str());
        psi = XPLMFindDataRef((v + "pilots_head_psi").c_str());
        the = XPLMFindDataRef((v + "pilots_head_the").c_str());
        fov = XPLMFindDataRef((v + "field_of_view_deg").c_str());
        right = XPLMFindDataRef((v + "field_of_view_horizontal_deg").c_str());
        up = XPLMFindDataRef((v + "field_of_view_vertical_deg").c_str());
        roll = XPLMFindDataRef((v + "field_of_view_roll_deg").c_str());
        type = XPLMFindDataRef((v + "view_type").c_str());
        ground = XPLMFindDataRef("sim/flightmodel/failures/onground_any");
        vr = XPLMFindDataRef("sim/graphics/VR/enabled");
    }
    // In VR the view is the pilot's own head: nothing of ours may move it.
    bool headset() const {
#ifdef CHECKDECK_AS_IN_VR       // for a try without one
        return true;
#else
        return vr && XPLMGetDatai(vr);
#endif
    }
    bool cockpit() const { return XPLMGetDatai(type) == kCockpit3D; }
    Pose read() const {
        return {XPLMGetDataf(x), XPLMGetDataf(y), XPLMGetDataf(z), XPLMGetDataf(psi), XPLMGetDataf(the), XPLMGetDataf(fov),
                right ? XPLMGetDataf(right) : 0, up ? XPLMGetDataf(up) : 0, roll ? XPLMGetDataf(roll) : 0};
    }
    // The angles only from inside: setting them in an outside view throws the pilot back into the
    // seat, through the head of the figure that sits there. X-Plane comes back looking ahead anyway.
    void write(const Pose &p) const {
        XPLMSetDataf(x, float(p.x)); XPLMSetDataf(y, float(p.y)); XPLMSetDataf(z, float(p.z)); XPLMSetDataf(fov, float(p.fov));
        if (!cockpit()) return;
        XPLMSetDataf(psi, float(p.psi) >= 360 ? 0 : float(p.psi)); XPLMSetDataf(the, float(p.the));
        gave = p.the;
        gaveAt = XPLMGetCycleNumber();
    }
    // X-Plane sways the head with the aircraft: the pitch it tells has that in it, the pitch it is
    // given has not. Put back as it was read, every look would leave the view a little higher. The
    // sway shows from the frame after a write on, so there "home" gets rid of it, once.
    void steady(Pose &home, bool &done) const {
        const int frames = XPLMGetCycleNumber() - gaveAt;
        if (done || frames < 1 || frames > 3 || !cockpit()) return;
        home.the = unswayed(home.the, gave, XPLMGetDataf(the));
        done = true;
    }
} view;

struct Look {
    enum { Off, Waiting, Going, There, Returning } state = Off;
    int item = -1;
    Pose home, from, to;
    double began = 0, arrived = 0, takes = kMove;
    bool inVr = false;         // only the ring, the head stays where it is
    bool steady = false;       // home is without the sway
    double settles = 0;        // seconds until the sway can be told
    bool on() const { return state != Off && state != Returning; }
} look;

double newFlight = -1e9;   // when the last flight began
bool begins = false;       // there is a new aircraft, and its flight is still being made
bool newLivery = false;    // there may be another checklist to use, and nobody has looked yet
bool freshLivery = false;  // and no tick of the pilot's is in the way: it came with the flight
double liveryDue = -1e9;   // since when a new aircraft or flight still has to tell its livery
bool editing = false;      // the page has a checklist open to change it

// The last view from inside. In an outside view the head's angles are those of the camera
// out there, and going home to them would leave the pilot looking sideways.
struct { Pose pose; bool known = false; } inside;

XPLMWindowID ringWindow = nullptr;
XPLMFlightLoopID loop = nullptr;
XPLMFontHandle font = nullptr;
int fontTries = 0;

XPLMFlightLoopID makeLoop = nullptr;       // for windows, the font and the ring in VR: the SDK wants such things made and gone before the flight model

void wake() {
    if (loop) XPLMScheduleFlightLoop(loop, -1, 1);
    if (makeLoop) XPLMScheduleFlightLoop(makeLoop, -1, 1);
}

// Finding out where a control is: the pilot clicks it, the view steps aside, they click it
// again, and the two lines of sight cross at the control.
struct Pick {
    enum { Off, First, Aside, Second, Done, Missed } state = Off;
    Pose start, one, two;      // the view when it began, at the first click, and a step aside
    Vec3 along;                // the first line of sight
    double began = 0;
    std::string name, found;   // the item's name, and what came out, as JSON
    struct { Pose pose; bool known = false; } back;   // where the next look goes home to
    bool steady = false;       // start is without the sway
    bool on() const { return state == First || state == Aside || state == Second; }
} pick;
XPLMWindowID pickWindow = nullptr;

Pose poseFor(int item) {
    const Profile &p = list.profile();
    Pose to = lookAt(p.items[item], p.hasSeat ? p.seat : Vec3{look.home.x, look.home.y, look.home.z});
    const Pose now = view.read();
    to.right = now.right; to.up = now.up; to.roll = now.roll;
    return aimed(to);
}

void travel(const Pose &to, decltype(look.state) state) {
    look.from = view.read();
    look.to = to;
    look.state = state;
    look.began = clockNow();
    look.takes = std::clamp(apart(look.from, look.to) * 0.7, kMove, kMoveFar);
    wake();
}

// Outside there is no way to travel from: straight to the item, without a stop in the seat.
void arriveFromOutside() {
    look.home = view.read();
    look.home.psi = look.home.the = 0;
    if (inside.known) look.home = inside.pose;
    look.steady = !inside.known;
    look.settles = 0.5;       // at first it still tells the outside camera's pitch, then the sway comes in slowly
    look.from = look.to = poseFor(look.item);
    look.state = Look::Going;
    look.began = clockNow();
    look.takes = kMove;
    view.write(look.to);
}

void letGo();

void goLook(int item) {
    if (item < 0 || item >= int(list.profile().items.size()) || list.profile().items[item].at.empty()) return;
    if (view.headset()) {
        letGo();
        if (!view.cockpit()) XPLMCommandOnce(XPLMFindCommand("sim/view/3d_cockpit_cmnd_look"));
        look.item = item;
        look.inVr = true;
        look.state = Look::There;
        wake();
        return;
    }
    look.item = item;
    if (look.state == Look::Waiting) return;
    if (look.state == Look::Off) {
        if (!view.cockpit()) {
            XPLMCommandOnce(XPLMFindCommand("sim/view/3d_cockpit_cmnd_look"));
            look.state = Look::Waiting;
            look.began = clockNow();
            if (view.cockpit()) arriveFromOutside();
            wake();
            return;
        }
        look.home = pick.back.known ? pick.back.pose : view.read();
        look.steady = pick.back.known && pick.steady;
        look.settles = 0;
        inside = {look.home, true};        // also when the pilot leaves for outside before we are back
    }
    pick.back.known = false;
    travel(poseFor(item), Look::Going);
}

void goHome() {
    if (look.state == Look::Waiting || look.inVr) { look.state = Look::Off; look.inVr = false; return; }
    if (look.on()) travel(look.home, Look::Returning);
}

// Stop where the view is. Only the zoom goes back, unless the pilot changed that too.
void letGo() {
    if (look.state != Look::Off && look.state != Look::Waiting && !look.inVr) {
        const double fov = XPLMGetDataf(view.fov);
        const bool ours = look.state != Look::There || std::fabs(fov - look.to.fov) < 0.5;
        if (ours) XPLMSetDataf(view.fov, float(look.home.fov));
    }
    look.state = Look::Off;
    look.inVr = false;
}

// After a step: follow the checklist if we were looking (or were asked to).
void follow(bool wanted) {
    if (!wanted && !look.on()) return;
    const int i = list.current();
    if (i >= 0 && !list.ticks()[i] && !list.profile().items[i].at.empty()) goLook(i);
    else goHome();
}

void moveView() {
    // X-Plane can stand still for seconds, most of all when a flight begins. The view goes on
    // from where it was then, or a look asked for in between would be over before it was seen.
    static double last = 0;
    const double now = clockNow(), still = now - std::max(last, look.began);
    if (still > 0.25 && look.state != Look::Off && look.state != Look::There) look.began += still - 0.25;
    last = now;
    if (look.inVr) {                   // the ring stays until its item is done
        if (!view.headset()) letGo();
        return;
    }
    if (look.state == Look::Off) {
        if (view.cockpit()) inside = {view.read(), true};
        return;
    }
    if (look.state == Look::Waiting) {
        if (view.cockpit()) arriveFromOutside();
        else if (now - look.began > 1) look.state = Look::Off;
        return;
    }
    if (!view.cockpit()) {             // left the cockpit: put the seat back, and that is all
        view.write(look.home);
        look.state = Look::Off;
        return;
    }
    if (look.state == Look::There) {
        // The pilot moved on (a quick look, a big pan): the view is theirs.
        // But X-Plane also puts it in the seat itself, when a flight begins.
        if (apart(view.read(), look.to) > 0.35) {
            if (now - newFlight < 3) travel(look.to, Look::Going); else letGo();
            return;
        }
        if (!XPLMGetDatai(view.ground) && settings.lookBack && now - look.arrived > settings.lookBack) goHome();
        return;
    }
    if (now - look.began >= look.settles) view.steady(look.home, look.steady);
    if (look.state == Look::Returning) look.to = look.home;
    const double t = (now - look.began) / look.takes;
    view.write(blend(look.from, look.to, t));
    if (t < 1) return;
    if (look.state == Look::Returning) look.state = Look::Off;
    else { look.state = Look::There; look.arrived = now; }
}

std::array<XPLMVertex_t, 36> rounded(float l, float b, float r, float t, float radius) {
    std::array<XPLMVertex_t, 36> v;
    const float x[4] = {r - radius, l + radius, l + radius, r - radius}, y[4] = {t - radius, t - radius, b + radius, b + radius};
    for (int i = 0; i < 36; ++i) {      // nine points to a corner, counterclockwise from the right
        const int corner = i / 9;
        const double q = (corner + (i % 9) / 8.0) * 1.570796327;
        v[i].x = float(x[corner] + radius * std::cos(q));
        v[i].y = float(y[corner] + radius * std::sin(q));
    }
    return v;
}
void fillRounded(float l, float b, float r, float t, float radius, uint32_t colour) {
    XPLMPolygon(colour, rounded(l, b, r, t, radius).data(), 36);
}

bool pageBox(Box &o);

// In the middle between l and r, or beside the checklist where that would cover it.
void banner(float l, float r, float y0, const std::string &line, const std::string &small, uint32_t colour) {
    if (!font) return;
    const float need = std::max(XPLMFontMeasureString(font, 24, line.c_str()), XPLMFontMeasureString(font, 15, small.c_str())) / 2 + 30;
    Box o{};
    if (pageBox(o) && float(o.b) < y0 + 76 && float(o.t) > y0 && float(o.l) < (l + r) / 2 + need && float(o.r) > (l + r) / 2 - need) {
        const bool rightOf = r - float(o.r) > float(o.l) - l;
        if (std::max(r - float(o.r), float(o.l) - l) > 220) (rightOf ? l : r) = float(rightOf ? o.r : o.l);
    }
    const float cx = (l + r) / 2, k = std::min(1.0f, (r - l - 20) / 2 / need), half = need * k;      // smaller where it would not fit
    fillRounded(cx - half, y0, cx + half, y0 + 76 * k, 22 * k, XPLMMakeColor(0.082f, 0.098f, 0.102f, 0.95f));
    XPLMFontDrawString(font, colour, 24 * k, cx, y0 + 40 * k, line.c_str(), xplm_JustCenter);
    XPLMFontDrawString(font, XPLMMakeColor(0.64f, 0.68f, 0.71f, 1), 15 * k, cx, y0 + 17 * k, small.c_str(), xplm_JustCenter);
}

void drawRing(XPLMWindowID w, void *) {
    if (!look.on() || look.state == Look::Waiting || !view.cockpit()) return;
    int l, t, r, b;
    XPLMGetWindowGeometry(w, &l, &t, &r, &b);
    const double width = r - l, height = t - b;
    const Item &item = list.profile().items[look.item];
    const Pose p = view.read();
    const bool good = list.met()[look.item] == 1;
    const uint32_t colour = good ? XPLMMakeColor(0.27f, 0.77f, 0.42f, 1) : XPLMMakeColor(1.0f, 0.635f, 0.12f, 1);
    const uint32_t shade = XPLMMakeColor(0, 0, 0, 0.45f);
    const double age = std::clamp((clockNow() - look.began) / (look.takes + 0.3), 0.0, 1.0);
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
    banner(float(l), float(r), float(b + height * 0.07), item.text + (item.action.empty() ? "" : ":  " + item.action), item.panel, colour);
}

// In VR nothing can be drawn over the picture. There the ring is an object in the cockpit.
XPLMObjectRef ringObject = nullptr;
bool ringTried = false;
std::vector<XPLMInstanceRef> rings;
int ringsOf = -1;

void dropRings() {
    for (auto r : rings) XPLMDestroyInstance(r);
    rings.clear();
    ringsOf = -1;
}
void showRings() {
    const bool want = look.inVr && look.on() && view.cockpit();
    if (!want || ringsOf != look.item) dropRings();
    if (!want) return;
    if (!ringTried) {
        ringTried = true;
        ringObject = XPLMLoadObject((pluginFolder() / "ring" / "ring.obj").u8string().c_str());
        if (!ringObject) say("could not load the ring for VR");
    }
    if (!ringObject) return;
    const Item &item = list.profile().items[look.item];
    if (rings.empty()) {
        static const char *names[] = {"checkdeck/ring_shape", nullptr};
        const XPLMInstanceObject_t one = {ringObject, 0, 0, 0, 0, 0, 0};
        XPLMCreateInstance_t p{};
        p.structSize = sizeof(p);
        p.objects = &one;
        p.objectCount = 1;
        p.datarefs = names;
        p.coordinateSpace = xplm_CoordSpace_AircraftInterior;
        for (size_t i = 0; i < item.at.size(); ++i) if (XPLMInstanceRef r = XPLMCreateInstanceEx(&p)) rings.push_back(r);
        ringsOf = look.item;
    }
    const Pose head = view.read();
    const double radius = item.ring > 0 ? item.ring : kRings[0];
    const auto shape = float(ringShape(radius, list.met()[look.item] == 1));
    for (size_t i = 0; i < rings.size() && i < item.at.size(); ++i) {
        const Pose at = ringAt(item.at[i], {head.x, head.y, head.z}, radius);
        const XPLMDrawInfo_t d = {sizeof(d), float(at.x), float(at.y), float(at.z), float(at.the), float(at.psi), 0};
        XPLMInstanceSetPosition(rings[i], &d, &shape);
    }
}

int passClick(XPLMWindowID, int, int, XPLMMouseStatus, void *) { return 0; }
void passKey(XPLMWindowID w, char key, XPLMKeyFlags flags, char, void *browser, int losing) {
    if (losing || !browser || !(flags & xplm_DownFlag)) return;       // the page types it, if the browser did not
    XPLMWindowInjectScript(w, ("window.typed&&typed(" + std::to_string(int((unsigned char)key)) + ")").c_str());
}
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

void pickAt(double x, double y, double w, double h) {
    if (pick.state == Pick::First) {
        pick.one = view.read();
        pick.along = rayAt(pick.one, x, y, w, h);
        pick.two = aside(pick.one, pick.along);
        pick.began = clockNow();
        pick.state = Pick::Aside;
    } else if (pick.state == Pick::Second) {
        const Pose now = view.read();
        Vec3 at;
        double miss = 0;
        if (meet(pick.one, pick.along, now, rayAt(now, x, y, w, h), at, miss) && miss < 0.04) {
            auto three = [](double x, double y, double z) { return "\"" + withPlaces(x, 3) + " " + withPlaces(y, 3) + " " + withPlaces(z, 3) + "\""; };
            pick.found = "\"at\":" + three(at.x, at.y, at.z) + ",\"eye\":" + three(pick.one.x, pick.one.y, pick.one.z) + ",\"zoom\":" + withPlaces(pick.one.fov, 0);
            pick.state = Pick::Done;
            pick.back = {pick.start, true};
        } else pick.state = Pick::Missed;
        view.write(pick.one);
        ++editTurn;
    }
}

void endPick(bool home) {
    if (pick.on() && home && view.cockpit()) view.write(pick.start);
    pick.state = Pick::Off;
    pick.back.known = false;
    ++editTurn;
}

void startPick(const std::string &name) {
    const bool looking = look.state != Look::Off && look.state != Look::Waiting;
    pick.start = looking ? look.home : view.read();
    pick.steady = looking && look.steady;
    letGo();
    view.gaveAt = -9;
    pick.name = name;
    pick.found.clear();
    pick.state = Pick::First;
    wake();
}

void drawPick(XPLMWindowID w, void *) {
    if (!pick.on()) return;
    int l, t, r, b;
    XPLMGetWindowGeometry(w, &l, &t, &r, &b);
    const bool again = pick.state != Pick::First;
    banner(float(l), float(r), float(t - (t - b) * 0.2), again ? "Click the same control once more" : "Click the control: " + pick.name,
        again ? "From the side as well, CheckDeck knows how far away it is" : "Move the view first if you cannot see it. Your click will not move the switch.", XPLMMakeColor(1.0f, 0.635f, 0.12f, 1));
}

int clickPick(XPLMWindowID w, int x, int y, XPLMMouseStatus mouse, void *) {
    int l, t, r, b;
    XPLMGetWindowGeometry(w, &l, &t, &r, &b);
    if (mouse == xplm_MouseDown) pickAt(x - l, y - b, r - l, t - b);
    return 1;
}

void runPick() {
    if (pick.on() && !view.cockpit()) endPick(false);
    if (pick.state == Pick::First && !pick.steady) {       // given here, in the frames, so that the next one tells the sway
        view.steady(pick.start, pick.steady);
        if (!pick.steady) view.write(pick.start);
    }
    if (pick.state == Pick::Aside) {
        const double t = (clockNow() - pick.began) / 0.45;
        view.write(blend(pick.one, pick.two, t));
        if (t >= 1) { pick.state = Pick::Second; ++editTurn; }
    }
}

void showPick() {
    if (pick.on() && !pickWindow) {
        XPLMCreateWindow_t p = windowParams();
        screen(p.left, p.top, p.right, p.bottom);
        p.visible = 1;
        p.drawWindowFunc = drawPick;
        p.handleMouseClickFunc = clickPick;
        p.decorateAsFloatingWindow = xplm_WindowDecorationNone;
        p.layer = xplm_WindowLayerFlightOverlay;
        p.contentType = xplm_WindowContentTypePanelGraphics;
        pickWindow = XPLMCreateWindowEx(&p);
    } else if (!pick.on() && pickWindow) {
        XPLMDestroyWindow(pickWindow);
        pickWindow = nullptr;
    }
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
    const bool want = look.on() && look.state != Look::Waiting && !look.inVr;
    // Until the view is home: the yoke must not come back in front of a camera on its way.
    // And while a control is being placed, which may be behind it.
    setLooking(want || look.state == Look::Returning || pick.on());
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

// ---- the key ----

std::string shortPath(const fs::path &p) {
    const std::string full = p.generic_u8string(), root = fs::u8path(systemPath()).generic_u8string();
    return full.compare(0, root.size(), root) == 0 ? full.substr(root.size()) : full;
}

// Never half a file: written beside it, under a name nobody else gives a file, then put in its place.
bool writeFile(const fs::path &to, const std::string &text) {
    std::error_code ec, none;
    const fs::path real = fs::is_symlink(to, none) ? fs::canonical(to, ec) : to;      // the file itself, not the link to it
    const fs::file_status had = fs::status(real, none);
    if (fs::exists(had) && (had.permissions() & fs::perms::owner_write) == fs::perms::none) ec = std::make_error_code(std::errc::permission_denied);
    fs::path half = real;
    half += ".checkdeck-new";
    if (!ec) {
        std::ofstream f(half, std::ios::binary | std::ios::trunc);
        f << text;
        f.close();
        if (!f) ec = std::make_error_code(std::errc::io_error);
        else if (fs::exists(had)) fs::permissions(half, had.permissions(), none);
    }
    if (!ec) fs::rename(half, real, ec);
    if (!ec) return true;
    std::error_code gone;
    fs::remove(half, gone);
    say("could not write " + shortPath(to) + ": " + ec.message());
    return false;
}

// Any web page open on this PC can write datarefs: X-Plane's web server does not ask who it is.
// The rest of ours only does what the pilot could in a moment undo, but a change is written to
// a file. So a change needs the key, which our own windows get and which lies in a file, where
// a web page cannot read it.
std::string key;
std::string code;          // and the one for a phone, which lets it tick and look: see Phone.h

fs::path keyFile() { return fs::u8path(systemPath()) / "Output" / "preferences" / "CheckDeck.key"; }
bool saveKey() { return writeFile(keyFile(), key + "\n" + code + "\n"); }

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

XPLMWindowID page = nullptr;          // inside X-Plane
XPLMAvionicsID away = nullptr;        // outside it, in a window of its own

std::string fileUrl(const fs::path &p) {
    static const char hex[] = "0123456789ABCDEF";
    std::string out = "file:///";
    for (unsigned char c : p.generic_u8string()) {
        if (std::isalnum(c) || std::strchr("/:-_.~", c)) out += char(c);
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

Phone phone;               // the checklist on a phone or in a browser, while the pilot wants that

// What our windows get in their address, and nobody else: neither is in a dataref or in the log.
std::string forPage() {
    return "key=" + key + "&code=" + code + "&phone=" + std::to_string(settings.phone) + "&at=" + phone.address();
}
std::string forOutside(const std::string &open = "") {        // the same, for outside.html
    std::string s = forPage() + open;
    std::replace(s.begin(), s.end(), '&', ',');
    return s;
}

int madeOwn = 0;           // the frame the window was made with
bool madeInVr = false;
int wantOwn() { return settings.ownFrame && !view.headset(); }       // in VR X-Plane's frame is what one takes hold of
double settled = 0;        // just moved out: until then its place means nothing

fs::path settingsFile() { return fs::u8path(systemPath()) / "Output" / "preferences" / "CheckDeck.prf"; }

bool insideShown() { return page && XPLMGetWindowIsVisible(page); }
bool awayShown() { return away && XPLMIsAvionicsPopupVisible(away); }
bool pageShown() { return insideShown() || awayShown(); }

// The pilot's place for the window and the size X-Plane had then; and where the window is now, if
// that place did not fit. In a larger X-Plane it goes back there.
struct {
    Box want{}, got{};
    int wantWide = 0, wantHigh = 0, wide = 0, high = 0;
    double changed = 0;        // when X-Plane's size did
} placed;

bool ourPlace() { return insideShown() && !XPLMWindowIsInVR(page) && !XPLMWindowIsPoppedOut(page); }

bool pageBox(Box &o) {
    if (!ourPlace()) return false;
    XPLMGetWindowGeometry(page, &o.l, &o.t, &o.r, &o.b);
    return true;
}

// The window's place, counted from the corner of X-Plane's, and how large that is.
Box placeNow(int &wide, int &high) {
    int l, t, r, b;
    XPLMGetScreenBoundsGlobal(&l, &t, &r, &b);
    wide = r - l; high = t - b;
    Box o;
    XPLMGetWindowGeometry(page, &o.l, &o.t, &o.r, &o.b);
    return {o.l - l, o.t - b, o.r - l, o.b - b};
}
void putPage(const Box &o) {
    int l, t, r, b;
    XPLMGetScreenBoundsGlobal(&l, &t, &r, &b);
    XPLMSetWindowGeometry(page, o.l + l, o.t + b, o.r + l, o.b + b);
}

// X-Plane was made smaller or larger: the whole window has to stay in reach.
void fitPage() {
    if (!ourPlace()) return;
    int wide, high;
    Box now = placeNow(wide, high);
    if (wide == placed.wide && high == placed.high) { placed.changed = 0; return; }
    if (!placed.changed) placed.changed = clockNow();
    if (clockNow() - placed.changed < 0.4) return;            // while somebody drags its edge
    placed.changed = 0;
    // X-Plane keeps windows as far from its top as they were. Beyond that, the pilot moved it.
    const Box moved{placed.got.l, placed.got.t + high - placed.high, placed.got.r, placed.got.b + high - placed.high};
    if (!(now == placed.got) && !(now == moved)) {
        placed.want = {now.l, now.t - high + placed.high, now.r, now.b - high + placed.high};
        placed.wantWide = placed.wide; placed.wantHigh = placed.high;
    }
    placed.got = wide == placed.wantWide && high == placed.wantHigh ? placed.want : placeOn(placed.want, placed.wantHigh, wide, high);
    placed.wide = wide; placed.high = high;
    putPage(placed.got);
}

void saveSettings() {
    if (ourPlace()) {
        int wide, high;
        const Box now = placeNow(wide, high);
        if (wide == placed.wide && high == placed.high) {
            const bool ours = now == placed.got;
            const Box &o = ours ? placed.want : now;
            settings.left = o.l; settings.top = o.t; settings.right = o.r; settings.bottom = o.b;
            settings.screenWide = ours ? placed.wantWide : wide; settings.screenHigh = ours ? placed.wantHigh : high;
        }
    }
    if (awayShown() && XPLMIsAvionicsPoppedOut(away) && clockNow() > settled) {
        int l, t, r, b;
        XPLMGetAvionicsGeometryOS(away, &l, &t, &r, &b);
        if (l > -30000 && r - l >= 200 && t - b >= 200) {       // not while it is minimised
            settings.outLeft = l; settings.outTop = t; settings.outRight = r; settings.outBottom = b;
        }
    }
    if (settings == saved) return;
    if (writeFile(settingsFile(), settings.text())) saved = settings;
}

// Without X-Plane's frame nothing moves the window for us: from the page's "drag" to its
// "drop" the window follows the mouse. The first few steps do not count, or a click on a
// button up there would move the window. The corner and the edges change its size.
constexpr int kStill = 4;
struct {
    int hold = Drop, x = 0, y = 0;
    bool moved = false;
    Box from{}, to{};
} drag;

// X-Plane stretches the last picture of a page to a new size until the page has drawn itself
// again, some frames later. So a pull only moves an outline. The window gets its size once,
// and a plain panel covers it until the page says that it fits.
struct { double since = 0, fits = 0; Box box{}; } cover;            // since 0: none
XPLMWindowID outline = nullptr;

bool ownFrame() { return insideShown() && madeOwn && !XPLMWindowIsPoppedOut(page); }
bool pulling() { return drag.hold > Drag && drag.moved; }

void drawOutline(XPLMWindowID, void *) {
    if (!pulling() && !cover.since) return;
    const Box &o = pulling() ? drag.to : cover.box;
    const float l = float(o.l), t = float(o.t), r = float(o.r), b = float(o.b), round = 22;       // as in app.css
    fillRounded(l, b, r, t, round, XPLMMakeColor(0.082f, 0.098f, 0.102f, pulling() ? 0.45f : 1));
    XPLMLineLoopWithWidth(pulling() ? XPLMMakeColor(0.486f, 0.765f, 0.894f, 1) : XPLMMakeColor(0.282f, 0.322f, 0.337f, 1), pulling() ? 3.0f : 1.0f, rounded(l, b, r, t, round).data(), 36);
}

void showOutline() {
    if (cover.since && ((cover.fits && clockNow() - cover.fits > 0.1) || clockNow() - cover.since > 0.7)) cover = {};
    const bool want = pulling() || cover.since;
    if (want && !outline) {
        XPLMCreateWindow_t p{};               // it takes no clicks: the page has to hear when the button is let go
        p.structSize = sizeof(p);
        XPLMGetScreenBoundsGlobal(&p.left, &p.top, &p.right, &p.bottom);
        p.visible = 1;
        p.drawWindowFunc = drawOutline;
        p.decorateAsFloatingWindow = xplm_WindowDecorationNone;
        p.layer = xplm_WindowLayerGrowlNotifications;
        p.contentType = xplm_WindowContentTypePanelGraphics;
        outline = XPLMCreateWindowEx(&p);
    } else if (!want && outline) {
        XPLMDestroyWindow(outline);
        outline = nullptr;
    }
}

void dragPage(int hold) {
    if (hold > Drop && ownFrame()) {
        XPLMGetMouseLocationGlobal(&drag.x, &drag.y);
        XPLMGetWindowGeometry(page, &drag.from.l, &drag.from.t, &drag.from.r, &drag.from.b);
        drag.to = drag.from;
        drag.hold = hold;
        drag.moved = false;
        wake();
    } else if (hold == Drop && drag.hold) {
        if (pulling() && ownFrame() && !(drag.to == drag.from)) {
            cover = {clockNow(), 0, drag.to};
            XPLMSetWindowGeometry(page, drag.to.l, drag.to.t, drag.to.r, drag.to.b);
        }
        drag.hold = Drop;
        saveSettings();
    }
}

// The page says so itself. Once, X-Plane made a page without this function; such a page writes
// checkdeck/window_drag instead, which takes a frame or two longer.
const char *onFrame(XPLMWindowID, const char *word, void *) {
    safely("moving the window", [&] {
        const int what = windowWord(word ? word : "");
        if (what == Fits) { if (cover.since && !cover.fits) cover.fits = clockNow(); }
        else if (what >= 0) dragPage(what);
    });
    return XPLMReturnString("null");
}

void movePage() {
    if (!drag.hold) return;
    if (!ownFrame()) { drag.hold = Drop; return; }
    int x, y, l, t, r, b;
    XPLMGetMouseLocationGlobal(&x, &y);
    if (!drag.moved) {
        if (std::abs(x - drag.x) <= kStill && std::abs(y - drag.y) <= kStill) return;
        drag.moved = true;
        XPLMWindowInjectScript(page, "window.carried&&carried()");         // so that letting go is no click
    }
    if (drag.hold > Drag) { drag.to = pulled(drag.from, drag.hold, x - drag.x, y - drag.y); return; }
    XPLMGetScreenBoundsGlobal(&l, &t, &r, &b);
    // Never so far that there is nothing left to take hold of.
    const Box &o = drag.from;
    const int dx = std::clamp(x - drag.x, l + 140 - o.r, std::max(l + 140 - o.r, r - 140 - o.l));
    const int dy = std::clamp(y - drag.y, b + 60 - o.t, std::max(b + 60 - o.t, t - o.t));
    XPLMSetWindowGeometry(page, o.l + dx, o.t + dy, o.r + dx, o.b + dy);
}

// ---- the window outside X-Plane ----

// X-Plane 12.4.5 draws a browser window that is moved out as if it were as large as the sim:
// stretched, and most of it cut off. It draws a cockpit device right, so outside we are one.

// Closing a window outside can quit X-Plane without asking (12.4.5 on Windows). So we
// catch it before X-Plane does, and only close the checklist.
bool closeAsked = false;
#if IBM
HWND caught = nullptr;
WNDPROC theirs = nullptr;

LRESULT CALLBACK onOutside(HWND h, UINT message, WPARAM w, LPARAM l) {
    if (message == WM_CLOSE || (message == WM_SYSCOMMAND && (w & 0xFFF0) == SC_CLOSE)) { closeAsked = true; return 0; }
    return CallWindowProcW(theirs, h, message, w, l);
}
void letCloseBox() {
    if (caught && IsWindow(caught) && GetWindowLongPtrW(caught, GWLP_WNDPROC) == LONG_PTR(onOutside)) SetWindowLongPtrW(caught, GWLP_WNDPROC, LONG_PTR(theirs));
    caught = nullptr;
    closeAsked = false;
}
void catchCloseBox() {
    if (caught && IsWindow(caught) && GetWindowLongPtrW(caught, GWLP_WNDPROC) == LONG_PTR(onOutside)) return;
    caught = nullptr;
    EnumWindows([](HWND h, LPARAM) -> BOOL {
        DWORD process = 0;
        wchar_t title[32] = L"";
        GetWindowThreadProcessId(h, &process);
        if (process != GetCurrentProcessId() || !IsWindowVisible(h)) return TRUE;
        GetWindowTextW(h, title, 32);
        if (std::wcscmp(title, L"CheckDeck") != 0) return TRUE;
        caught = h;
        return FALSE;
    }, 0);
    if (caught) theirs = WNDPROC(SetWindowLongPtrW(caught, GWLP_WNDPROC, LONG_PTR(onOutside)));
}
#else
void letCloseBox() {}
void catchCloseBox() {}
#endif

using Monitors = std::map<int, Box>;
void addMonitor(int i, int l, int t, int r, int b, void *m) { (*static_cast<Monitors *>(m))[i] = {l, t, r, b}; }

// Pixels to one of X-Plane's units: its own size of text, that the pilot chose.
double pixels() {
    int l, t, r, b;
    XPLMGetScreenBoundsGlobal(&l, &t, &r, &b);
    XPLMDataRef wide = XPLMFindDataRef("sim/graphics/view/window_width");
    const double s = wide && r > l ? double(XPLMGetDatai(wide)) / (r - l) : 1;
    return s >= 0.5 && s <= 4 ? s : 1;
}

// Where it was, if there still is a monitor there. Otherwise a monitor X-Plane is not on, if
// there is one: over the sim it would be gone behind it at the first click.
Box placeOutside() {
    Monitors all, sim;
    XPLMGetAllMonitorBoundsOS(addMonitor, &all);
    XPLMGetAllMonitorBoundsGlobal(addMonitor, &sim);
    const Box was{settings.outLeft, settings.outTop, settings.outRight, settings.outBottom};
    const int x = was.l + 60, y = was.t;
    if (was.r - was.l >= 200 && was.t - was.b >= 200)
        for (const auto &m : all)
            if (x >= m.second.l && x <= m.second.r && y >= std::min(m.second.t, m.second.b) && y <= std::max(m.second.t, m.second.b)) return was;
    Box o{0, 1080, 1920, 0};
    if (!all.empty()) o = all.begin()->second;
    for (const auto &m : all) if (!sim.count(m.first)) { o = m.second; break; }
    const int w = int((settings.right > settings.left ? settings.right - settings.left : 500) * pixels());
    const int h = std::min(int((settings.top > settings.bottom ? settings.top - settings.bottom : 800) * pixels()), std::abs(o.t - o.b) - 160);
    return {o.l + 80, o.t - 80, o.l + 80 + w, o.t - 80 - h};
}

void showInside();
void takeKeys(bool on);
bool haveKeys();

int awayWide = 0, awayHigh = 0;       // the device
int fitWide = 0, fitHigh = 0;         // the size its page was last told

// A device keeps its size, and X-Plane stretches it to its window. Told how large the window
// is, the page undoes that.
std::string shownSize(int wide, int high) {
    return std::to_string(int(wide / pixels())) + "," + std::to_string(int(high / pixels()));
}
void fitAway() {
    int l, t, r, b;
    XPLMGetAvionicsGeometryOS(away, &l, &t, &r, &b);
    if (l < -30000 || r - l < 200 || t - b < 200 || (r - l == fitWide && t - b == fitHigh)) return;
    fitWide = r - l;
    fitHigh = t - b;
    XPLMAvionicsInjectScript(away, ("fit(" + shownSize(fitWide, fitHigh) + ")").c_str());
}

// The device's page is as many pixels as its window, or its text would not be sharp.
bool makeAway(int wide, int high) {
    fitWide = wide;
    fitHigh = high;
    if (away && awayWide == wide && awayHigh == high) {
        XPLMAvionicsInjectScript(away, ("fit(" + shownSize(wide, high) + ")").c_str());
        return true;
    }
    if (away) XPLMDestroyAvionics(away);
    XPLMCreateAvionics_t p{};
    p.structSize = sizeof(p);
    p.screenWidth = p.bezelWidth = awayWide = wide;
    p.screenHeight = p.bezelHeight = awayHigh = high;
    p.drawOnDemand = 1;               // 0 crashed X-Plane 12.4.4 with the avionics off
    p.brightnessCallback = [](float, float, float, void *) { return 1.0f; };
    p.deviceID = "checkdeck_window";
    p.deviceName = "CheckDeck";
    p.contentType = xplm_WindowContentTypeBrowser;
    away = XPLMCreateAvionicsEx(&p);
    if (!away) { say("X-Plane could not open the window outside"); return false; }
    XPLMAvionicsSetURL(away, (fileUrl(pluginFolder() / kPage / "outside.html") + "?" + shownSize(wide, high) + "," + forOutside()).c_str());
    return true;
}

void hideAway() {
    letCloseBox();
    if (away) XPLMSetAvionicsPopupVisible(away, 0);
}
void goOut() {
    const Box o = placeOutside();
    if (!makeAway(o.r - o.l, o.t - o.b)) { settings.outside = 0; showInside(); return; }
    settings.outside = 1;
    settled = clockNow() + 1;
    if (page) XPLMSetWindowIsVisible(page, 0);
    XPLMSetAvionicsPopupVisible(away, 1);
    XPLMPopOutAvionics(away);
    XPLMSetAvionicsGeometryOS(away, o.l, o.t, o.r, o.b);
}
void goIn() {
    settings.outside = 0;
    hideAway();
    showInside();
}

void showPage(bool show) {
    if (show == pageShown()) return;
    if (show) { if (settings.outside && !view.headset()) goOut(); else showInside(); return; }
    saveSettings();
    if (pick.on()) endPick(true);              // or clicks in the cockpit would still go to it
    if (haveKeys()) takeKeys(false);
    if (page) XPLMSetWindowIsVisible(page, 0);
    hideAway();
}

void showInside() {
    if (page) { XPLMSetWindowIsVisible(page, 1); return; }
    int l, t, r, b;
    XPLMGetScreenBoundsGlobal(&l, &t, &r, &b);
    XPLMCreateWindow_t p = windowParams();
    placed = {};
    placed.wide = placed.wantWide = r - l;
    placed.high = placed.wantHigh = t - b;
    placed.want = {60, placed.high - 90, 560, std::max(60, placed.high - 890)};
    if (settings.right - settings.left >= 400 && settings.top - settings.bottom >= 320) {        // where it was last time
        placed.want = {settings.left, settings.top, settings.right, settings.bottom};
        if (settings.screenWide > 0 && settings.screenHigh > 0) { placed.wantWide = settings.screenWide; placed.wantHigh = settings.screenHigh; }
    }
    const bool same = settings.screenWide == placed.wide && settings.screenHigh == placed.high;
    placed.got = same ? placed.want : placeOn(placed.want, placed.wantHigh, placed.wide, placed.high);
    p.left = placed.got.l + l; p.top = placed.got.t + b; p.right = placed.got.r + l; p.bottom = placed.got.b + b;
    p.visible = 1;
    p.decorateAsFloatingWindow = wantOwn() ? xplm_WindowDecorationSelfDecorated : xplm_WindowDecorationRoundRectangle;
    p.layer = xplm_WindowLayerFloatingWindows;
    p.contentType = xplm_WindowContentTypeBrowser;
    static int browser = 1;
    p.refcon = &browser;
    p.browserLoadErrorFunc = [](XPLMWindowID, const char *url, const char *e, void *) {
        const std::string from = url ? url : "";
        say("the page did not load: " + from.substr(0, from.find('?')) + " " + (e ? e : ""));       // not the key
    };
    page = XPLMCreateWindowEx(&p);
    madeOwn = wantOwn();
    madeInVr = view.headset();
    if (!page) { say("X-Plane could not open the checklist window"); return; }
    XPLMSetWindowTitle(page, "CheckDeck");
    XPLMSetWindowResizingLimits(page, kLeastWide, kLeastHigh, kMostWide, kMostHigh);
    XPLMWindowAddBrowserFunction(page, "frame", onFrame, nullptr);
    if (madeInVr) {
        XPLMSetWindowPositioningMode(page, xplm_WindowVR, -1);
        XPLMSetWindowGeometryVR(page, 500, 760);
    }
    XPLMWindowSetURL(page, (fileUrl(pluginFolder() / kPage / "index.html") + "?" + forPage()).c_str());
}

void moveOutOrIn() {
    if (page && XPLMWindowIsInVR(page)) return;
    if (!pageShown()) { showPage(true); return; }
    saveSettings();
    if (settings.outside) goIn(); else goOut();
}

// Both windows again, with what is new in their address, and on the page where it was asked for.
void tellPages() {
    const std::string open = "&open=phone";
    if (page) XPLMWindowSetURL(page, (fileUrl(pluginFolder() / kPage / "index.html") + "?" + forPage() + open).c_str());
    if (away) XPLMAvionicsSetURL(away, (fileUrl(pluginFolder() / kPage / "outside.html") + "?" + shownSize(fitWide, fitHigh) + "," + forOutside(open)).c_str());
}

double openAt = 0;         // when to open it for the aircraft that was just loaded

void watchPage() {
    const double now = clockNow();
    if (openAt && now >= openAt) { openAt = 0; showPage(true); }
    if (awayShown()) catchCloseBox();
    if (closeAsked) { closeAsked = false; showPage(false); return; }
    if (now < settled) return;
    if (awayShown() && !XPLMIsAvionicsPoppedOut(away)) { goIn(); return; }
    if (awayShown()) fitAway();
    if (!drag.hold) fitPage();
    // A window stays behind on the screen when the pilot puts the headset on, and the other way round.
    if (page && madeInVr != view.headset()) {
        const bool shown = insideShown();
        if (!madeInVr) saveSettings();
        XPLMDestroyWindow(page);
        page = nullptr;
        if (shown) showInside();
        return;
    }
    if (!insideShown() || XPLMWindowIsInVR(page)) return;
    if (XPLMWindowIsPoppedOut(page)) {               // with the button in X-Plane's own frame
        XPLMSetWindowPositioningMode(page, xplm_WindowPositionFree, -1);
        putPage(placed.got);
        goOut();
        return;
    }
    // X-Plane decides on the frame when a window is made, so another frame is another window.
    if (madeOwn != wantOwn() && !drag.hold) {
        saveSettings();
        XPLMDestroyWindow(page);
        page = nullptr;
        showInside();
    }
}

// ---- finding the checklist for this aircraft ----

// Empty for one of those names that are not text, which Windows allows.
std::string nameOf(const fs::path &p) {
    try { return p.filename().u8string(); } catch (const std::exception &) { return ""; }
}

// The pilot's own, where neither an update of the aircraft nor one of CheckDeck comes. What is
// in the plugin's folder belongs to CheckDeck and is never written.
fs::path ownFolder() { return fs::u8path(systemPath()) / "Output" / "CheckDeck"; }
fs::path shippedFolder() { return pluginFolder() / "checklists"; }

// Empty for the aircraft's own paint. X-Plane calls this dataref slow: only read it when told of a change.
std::string liveryNow() {
    static const XPLMDataRef path = XPLMFindDataRef("sim/aircraft/view/acf_livery_path");
    char p[1024] = "";
    if (path) XPLMGetDatab(path, p, 0, sizeof p - 1);
    std::string s = p;
    std::replace(s.begin(), s.end(), '\\', '/');
    while (!s.empty() && s.back() == '/') s.pop_back();
    return s.substr(s.rfind('/') + 1);
}

// This aircraft's file, then the others in its folder: they share the liveries.
std::vector<std::string> aircraftIn(const fs::path &folder, const std::string &acf) {
    std::vector<std::string> all;
    std::error_code ec;
    for (fs::directory_iterator i(folder, ec), end; !ec && i != end; i.increment(ec))
        if (i->path().extension() == ".acf" && nameOf(i->path()) != acf && !nameOf(i->path()).empty()) all.push_back(nameOf(i->path()));
    std::sort(all.begin(), all.end());
    all.insert(all.begin(), acf);
    return all;
}

// In the order they count. First the one with ticks in it that the livery may not take away,
// the livery's own, and the one the pilot picked for the aircraft. The aircraft's folder:
// my_checkdeck.txt for my.acf (a folder can hold several aircraft), checkdeck.txt, then any
// other with "checkdeck" in its name that names my.acf. CheckDeck's: my.txt, then any file that
// names my.acf, in the pilot's own folder and then in the plugin's.
struct Place { fs::path file; bool mustName = true; };

void addOthers(std::vector<Place> &to, const fs::path &folder, const char *with) {
    std::error_code ec;
    std::vector<fs::path> rest;
    for (fs::directory_iterator i(folder, ec), end; !ec && i != end; i.increment(ec))
        if (i->path().extension() == ".txt" && nameOf(i->path()).find(with) != std::string::npos &&
            std::none_of(to.begin(), to.end(), [&](const Place &p) { return p.file == i->path(); })) rest.push_back(i->path());
    std::sort(rest.begin(), rest.end());
    for (const auto &f : rest) to.push_back({f, true});
}

std::vector<Place> places(const fs::path &aircraft, const std::string &acf, bool forLivery = true) {
    const std::string stem = fs::u8path(acf).stem().u8string();
    std::vector<Place> a = {{aircraft / fs::u8path(stem + "_checkdeck.txt"), false}, {aircraft / "checkdeck.txt", false}};
    std::vector<Place> p;
    addOthers(a, aircraft, "checkdeck");
    for (const auto &folder : {ownFolder(), shippedFolder()}) {
        p.push_back({folder / fs::u8path(stem + ".txt"), false});
        addOthers(p, folder, "");
    }
    auto &first = settings.aircraftFolderFirst ? a : p, &second = settings.aircraftFolderFirst ? p : a;
    first.insert(first.end(), second.begin(), second.end());
    std::vector<std::string> wishes;
    if (forLivery) wishes.push_back(kept);
    std::set<std::string> theirs;              // made for some liveries: the others only get one of these when there is nothing else
    if (!settings.links.empty()) {
        const auto all = aircraftIn(aircraft, acf);
        for (const auto &a : all) if (const auto l = settings.links.find({a, livery}); forLivery && l != settings.links.end()) wishes.push_back(l->second);
        for (const auto &l : settings.links) if (std::find(all.begin(), all.end(), l.first.first) != all.end()) theirs.insert(l.second);
    }
    if (const auto used = settings.used.find(acf); used != settings.used.end()) wishes.push_back(used->second);
    std::stable_partition(first.begin(), first.end(), [&](const Place &i) { return !theirs.count(shortPath(i.file)); });
    for (auto w = wishes.rbegin(); w != wishes.rend(); ++w)
        for (auto &i : first) if (shortPath(i.file) == *w) {
            i.mustName = false;            // the pilot said it is for this one, so a mistake in it gets told
            std::rotate(first.begin(), first.begin() + (&i - first.data()), first.begin() + (&i - first.data()) + 1);
            break;
        }
    return first;
}

struct Aircraft { std::string acf; fs::path folder; };
Aircraft userAircraft() {
    char acf[512] = "", path[1024] = "";
    XPLMGetNthAircraftModel(XPLM_USER_AIRCRAFT, acf, path);
    return {acf, fs::u8path(path).parent_path()};
}

struct Undo { std::string text; std::vector<int> was; };   // was: how the items moved in the change to take back
std::vector<Undo> undo;

// A file in one of those places can be another aircraft's. One with a mistake counts where the pilot chose it.
bool fits(const Place &place, const std::string &acf, Profile &p, std::string &error) {
    return parseProfile(slurp(place.file), p, error) ? isFor(p, acf) && !(place.mustName && p.aircraft.empty()) : !place.mustName;
}

struct Found { fs::path file; std::string text, note; Profile profile; };      // no file: the note says why

Found findChecklist(bool forLivery = true) {
    const auto [acf, folder] = userAircraft();
    Found f;
    f.note = acf.empty() ? "No aircraft yet" : "No checklist for " + acf;
    std::error_code ec;
    if (!acf.empty()) for (const auto &place : places(folder, acf, forLivery)) {
        if (!fs::is_regular_file(place.file, ec)) continue;
        Profile p;
        std::string error;
        std::string text = slurp(place.file);
        if (!parseProfile(text, p, error)) {
            say(shortPath(place.file) + ", " + error);
            if (place.mustName) continue;      // some other aircraft's file, as far as we can tell
            f.note = shortPath(place.file) + ", " + error;   // yours, with a mistake in it: say so, do not hide it
            break;
        }
        if (!isFor(p, acf) || (place.mustName && p.aircraft.empty())) continue;
        f.file = place.file;
        f.text = std::move(text);
        f.note.clear();
        f.profile = std::move(p);
        break;
    }
    return f;
}

void loadForAircraft() {
    // A view on its way home gets there: it needs nothing of the old checklist.
    if (look.state != Look::Returning) { letGo(); setLooking(false); }
    refs.clear();
    list.clear();
    json.clear();
    undo.clear();
    livery = liveryNow();
    Found f = findChecklist();
    file = f.file.empty() ? "" : shortPath(f.file);
    filePath = f.file;
    fileText = std::move(f.text);
    note = std::move(f.note);
    if (file.empty()) say(note);
    else {
        say("using " + file + ": " + std::to_string(f.profile.items.size()) + " items for " + userAircraft().acf + (livery.empty() ? "" : ", " + livery));
        for (const auto &x : f.profile.problems) say("left out, line " + std::to_string(x.line) + ": " + x.text);
        json = toJson(f.profile);
        list.load(std::move(f.profile));
        silentTold = 0;
    }
    ++revision;
    ++liveryTurn;
}

// ---- a checklist for some liveries ----

void listFiles();

// The one this livery should have, whatever is ticked.
void changeChecklist() {
    kept.clear();
    otherName.clear();
    goHome();
    loadForAircraft();
    listFiles();
    ++editTurn;
}
void stayWithChecklist() {              // until the livery changes again, or the flight
    otherName.clear();
    ++liveryTurn;
}

// After another livery, or a change to which one uses what. Ticks are never lost here: then the
// checklist stays, and the page asks.
void checkLivery(bool fresh) {
    newLivery = false;
    livery = liveryNow();
    kept.clear();
    otherName.clear();
    const Found f = findChecklist();
    const auto &t = list.ticks();
    if (list.loaded() && !f.file.empty() && shortPath(f.file) == file) {}
    // With a new flight, what has ticked itself in these few seconds does not count.
    else if (!list.loaded() || std::none_of(t.begin(), t.end(), [&](int x) { return x == Checklist::ByHand || (x && !fresh); })) { changeChecklist(); return; }
    else {
        kept = file;
        if (!f.file.empty()) otherName = f.profile.name.empty() ? shortPath(f.file) : f.profile.name;
    }
    listFiles();
    ++liveryTurn;
    ++editTurn;
}

// Reset, or read again: nothing left to lose. Whoever said to stay, stays.
void restartChecklist() {
    goHome();
    if (otherName.empty()) list.restart(); else changeChecklist();
}
void readAgain() {
    if (!otherName.empty()) { changeChecklist(); return; }
    goHome();
    loadForAircraft();
}

// ---- editing: the page asks for one change at a time ----

bool writeOwn(const fs::path &to, const std::string &text, std::string &error) {
    if (writeFile(to, text)) return true;
    error = "X-Plane may not write in " + shortPath(to.parent_path()) + ".";
    return false;
}

struct { int id = 0, of = 0, section = -1, item = -1; std::string error; } answer;      // of: the revision it left
std::set<fs::path> backedUp;     // as they were before the first change since X-Plane started, in <file>.bak
std::string files = "[]";        // the checklists there are for this aircraft, for the page that lists them
std::string others = "[]";       // and those for Xchecklist, which can be made into one
std::string liveries = "[]";     // the aircraft's liveries, and which checklist they use
std::set<std::string> similar;      // those with a name like the ones of the checklist the page asked about
struct Uses { Links links; std::map<std::string, std::string> used; };
std::vector<Uses> linkedBefore;  // to take back which livery uses what

// "my.txt" in there, or "my_2.txt" when there is one.
fs::path freeName(const fs::path &folder, const std::string &stem, const std::string &then = "_") {
    std::error_code ec;
    fs::path to = folder / fs::u8path(stem + ".txt");
    for (int n = 2; fs::exists(to, ec); ++n) to = folder / fs::u8path(stem + then + std::to_string(n) + ".txt");
    return to;
}

bool putInPlace(Edited &e) {
    fs::path to = filePath;
    if (slurp(filePath) != fileText) {
        loadForAircraft();
        answer.error = "The file was changed outside this window, and has been read again. Please do that once more.";
        return false;
    }
    std::error_code same;
    fs::path real = fs::canonical(filePath, same);           // a link may lead there too
    if (same) real = filePath;
    if (fs::equivalent(real.parent_path(), shippedFolder(), same)) {         // came with CheckDeck: from here on the pilot has their own
        std::error_code ec;
        fs::create_directories(ownFolder(), ec);
        to = freeName(ownFolder(), filePath.stem().u8string());
    } else if (!backedUp.count(filePath)) {
        std::error_code ec;
        fs::path bak = filePath;
        bak += ".bak";
        fs::copy_file(filePath, bak, fs::copy_options::overwrite_existing, ec);
        if (ec) {
            say("could not copy " + file + ": " + ec.message());
            answer.error = "CheckDeck could not make a copy of the file first, so nothing was changed.";
            return false;
        }
        backedUp.insert(filePath);
    }
    const bool aircrafts = to != filePath && findChecklist(false).file == filePath;      // before the copy is there to be found
    if (!writeOwn(to, e.text, answer.error)) return false;
    if (to != filePath) {
        backedUp.insert(to);
        // Whoever used the one that came with CheckDeck goes along: the other liveries, and the
        // aircraft if this was its checklist and not only this livery's.
        const auto [acf, folder] = userAircraft();
        const std::string old = file;
        filePath = to;
        file = shortPath(to);
        for (const auto &a : aircraftIn(folder, acf)) for (auto &l : settings.links) if (l.first.first == a && l.second == old) l.second = file;
        if (aircrafts || settings.links.empty()) settings.used[acf] = file;
        if (kept == old) kept = file;
        linkedBefore.clear();
        saveSettings();
        listFiles();
    }
    if (look.on()) goHome();
    fileText = e.text;
    json = toJson(e.profile);
    list.replace(std::move(e.profile), e.was);
    refs.clear();
    ++revision;
    answer.section = e.section;
    answer.item = e.item;
    return true;
}

void change(const std::string &what) {
    Edited e;
    if (!list.loaded()) { answer.error = "There is no checklist to change."; return; }
    if (!edit(fileText, what, e, answer.error)) return;
    if (e.text == fileText) { answer.section = e.section; answer.item = e.item; return; }
    Undo u{fileText, std::vector<int>(list.profile().items.size(), -1)};
    for (size_t i = 0; i < e.was.size(); ++i) if (e.was[i] >= 0 && size_t(e.was[i]) < u.was.size()) u.was[size_t(e.was[i])] = int(i);
    if (!putInPlace(e)) return;
    undo.push_back(std::move(u));
    if (undo.size() > 100) undo.erase(undo.begin());
}

void takeBack() {
    if (undo.empty()) return;
    Edited e;
    e.text = undo.back().text;
    e.was = undo.back().was;
    if (!parseProfile(e.text, e.profile, answer.error) || !putInPlace(e)) return;
    undo.pop_back();
}

// Where Xchecklist looks: my_clist.txt for my.acf, then clist.txt.
std::vector<fs::path> xchecklists(const fs::path &folder, const std::string &acf) {
    std::vector<fs::path> there;
    std::error_code ec;
    if (!acf.empty()) for (const auto &f : {folder / fs::u8path(fs::u8path(acf).stem().u8string() + "_clist.txt"), folder / "clist.txt"})
        if (fs::is_regular_file(f, ec)) there.push_back(f);
    return there;
}

// The folders with liveries. A name that cannot go into a line of text is left out.
std::vector<std::string> liveriesIn(const fs::path &folder) {
    std::vector<std::string> all;
    std::error_code ec, not_one;
    for (fs::directory_iterator i(folder / "liveries", ec), end; !ec && i != end; i.increment(ec)) {
        const std::string name = nameOf(i->path());
        if (i->is_directory(not_one) && !name.empty() && name[0] != '.' && std::none_of(name.begin(), name.end(), [](char c) { return (unsigned char)c < 0x20; })) all.push_back(name);
    }
    std::sort(all.begin(), all.end(), [](const std::string &a, const std::string &b) {
        return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) { return std::tolower((unsigned char)x) < std::tolower((unsigned char)y); });
    });
    return all;
}

// X-Plane's own small picture of it, below the X-Plane folder. Empty when there is none.
std::string pictureOf(const fs::path &folder, const std::vector<std::string> &acfs, const std::string &name) {
    std::error_code ec;
    for (const auto &a : acfs) {
        const fs::path p = (name.empty() ? folder : folder / "liveries" / fs::u8path(name)) / fs::u8path(fs::u8path(a).stem().u8string() + "_icon11_thumb.png");
        if (fs::is_regular_file(p, ec)) return shortPath(p);
    }
    return "";
}

// What the main view says about the livery.
const std::string &liveryInfo() {
    static std::string text;
    static int made = -1;
    if (made == liveryTurn) return text;
    made = liveryTurn;
    const auto [acf, folder] = userAircraft();
    const auto acfs = aircraftIn(folder, acf);
    return text = "{\"name\":" + ::quoted(livery) + ",\"picture\":" + ::quoted(pictureOf(folder, acfs, livery)) + ",\"liveries\":" + std::to_string(liveriesIn(folder).size()) + "}";
}

void listFiles() {
    const auto [acf, folder] = userAircraft();
    others = "[";
    for (const auto &f : xchecklists(folder, acf)) others += (others.size() > 1 ? "," : "") + ::quoted(shortPath(f));
    others += "]";
    std::error_code ec;
    files = "[";
    struct One { std::string start; int liveries = 0; };
    std::map<std::string, One> found;
    std::vector<std::string> order;
    std::set<std::string> usable;
    if (!acf.empty()) for (const auto &place : places(folder, acf)) {
        if (!fs::is_regular_file(place.file, ec)) continue;
        Profile p;
        std::string error;
        if (!fits(place, acf, p, error)) continue;
        const std::string f = shortPath(place.file);
        order.push_back(f);
        usable.insert(f);
        found[f] = {"{\"name\":" + ::quoted(p.name) + ",\"file\":" + ::quoted(f) + ",\"items\":" + std::to_string(p.items.size()) +
            ",\"error\":" + ::quoted(error) + ",\"used\":" + (place.file == filePath ? "true" : "false"), 0};
    }
    const std::string aircrafts = acf.empty() ? "" : shortPath(findChecklist(false).file);
    const auto acfs = aircraftIn(folder, acf);
    auto names = acf.empty() ? std::vector<std::string>() : liveriesIn(folder);
    if (!names.empty()) names.insert(names.begin(), "");
    liveries = "[";
    for (const auto &n : names) {
        const std::string f = linkOf(settings.links, acfs, n, usable);
        if (!f.empty()) ++found[f].liveries;
        liveries += (liveries.size() > 1 ? "," : "") + ("{\"name\":" + ::quoted(n)) + ",\"picture\":" + ::quoted(pictureOf(folder, acfs, n)) + ",\"file\":" + ::quoted(f) + ",\"near\":" + (similar.count(n) ? "true" : "false") + "}";
    }
    liveries += "]";
    // As they are called, so that none moves when another gets picked
    std::sort(order.begin(), order.end());
    for (const auto &f : order) files += (files.size() > 1 ? "," : "") + found[f].start + ",\"liveries\":" + std::to_string(found[f].liveries) + ",\"aircrafts\":" + (f == aircrafts ? "true" : "false") + "}";
    files += "]";
}

// The checklists there are for this aircraft: those the page lists.
std::set<std::string> usableFiles() {
    const auto [acf, folder] = userAircraft();
    std::set<std::string> all;
    std::error_code ec;
    if (!acf.empty()) for (const auto &place : places(folder, acf)) {
        Profile p;
        std::string error;
        if (fs::is_regular_file(place.file, ec) && fits(place, acf, p, error)) all.insert(shortPath(place.file));
    }
    return all;
}

// With the first link the aircraft's own checklist is settled: the other liveries keep it,
// whatever files come and go beside it.
void settleOthers() {
    const std::string acf = userAircraft().acf;
    if (!settings.used.count(acf)) if (const Found f = findChecklist(false); !f.file.empty()) settings.used[acf] = shortPath(f.file);
}

// Which livery uses what, changed by "how" and kept in case the pilot takes it back.
template <class How> void relink(How how) {
    const auto [acf, folder] = userAircraft();
    Uses before{settings.links, settings.used};
    settleOthers();
    how(acf, aircraftIn(folder, acf), usableFiles());
    if (settings.links == before.links && settings.used == before.used) return;
    linkedBefore.push_back(std::move(before));
    if (linkedBefore.size() > 100) linkedBefore.erase(linkedBefore.begin());
    saveSettings();
}

// The livery's own when it has one, else the aircraft's. forLivery: from now on it has one.
void useFile(const std::string &which, bool forLivery = false) {
    const auto [acf, folder] = userAircraft();
    const auto usable = usableFiles();
    if (!usable.count(which)) {
        answer.error = "That checklist is not there any more.";
        listFiles();
        return;
    }
    if (forLivery || !linkOf(settings.links, aircraftIn(folder, acf), livery, usable).empty())
        relink([&](const std::string &, const std::vector<std::string> &acfs, const std::set<std::string> &there) { link(settings.links, acfs, livery, which, there); });
    else { settings.used[acf] = which; linkedBefore.clear(); saveSettings(); }
    changeChecklist();
}

// "=" and a name in each line: "=" alone is the aircraft's own paint.
void linkLiveries(const std::string &which, const std::string &lines, bool on) {
    if (!usableFiles().count(which)) { answer.error = "That checklist is not there any more."; listFiles(); return; }
    relink([&](const std::string &, const std::vector<std::string> &acfs, const std::set<std::string> &there) {
        const auto all = liveriesIn(userAircraft().folder);
        std::istringstream in(lines);
        for (std::string n; std::getline(in, n);) {
            if (n.empty() || n[0] != '=') continue;
            n.erase(0, 1);
            if (!n.empty() && std::find(all.begin(), all.end(), n) == all.end()) continue;      // only what is there goes into the settings
            if (on || linkOf(settings.links, acfs, n, there) == which) link(settings.links, acfs, n, on ? which : "", there);
        }
    });
    checkLivery(false);
}
void useForOthers(const std::string &which) {
    if (!usableFiles().count(which)) { answer.error = "That checklist is not there any more."; listFiles(); return; }
    relink([&](const std::string &acf, const std::vector<std::string> &, const std::set<std::string> &) { settings.used[acf] = which; });
    checkLivery(false);
}
void unlinkAgain() {
    if (linkedBefore.empty()) return;
    settings.links = std::move(linkedBefore.back().links);
    settings.used = std::move(linkedBefore.back().used);
    linkedBefore.pop_back();
    saveSettings();
    checkLivery(false);
}

// For the page about one checklist. What is alike stays as it is while the page is open: rows
// must not move under the pilot's finger.
void askLiveries(const std::string &which) {
    const auto [acf, folder] = userAircraft();
    const auto acfs = aircraftIn(folder, acf);
    const auto usable = usableFiles();
    const auto all = liveriesIn(folder);
    Profile p;
    std::string error;
    std::vector<std::string> these;
    if (usable.count(which) && parseProfile(slurp(fs::u8path(systemPath()) / fs::u8path(which)), p, error)) these.push_back(p.name);
    for (const auto &n : all) if (linkOf(settings.links, acfs, n, usable) == which) these.push_back(n);
    similar = alike(these, all);
    listFiles();
}

int madeItems = 0, madeLinks = 0, madeLeft = 0;      // what became of the last import

// A checklist of the pilot's own, beside any there are. "aircraft": in its folder. "checkdeck":
// in the pilot's own, where an update of the aircraft leaves it alone.
// "from": "empty", "copy", or the place of a checklist for Xchecklist.
void createFile(const std::string &where, const std::string &from, std::string name, bool forLivery) {
    const bool copy = from == "copy";
    const auto [acf, folder] = userAircraft();
    if (acf.empty()) { answer.error = "Load an aircraft first."; return; }
    if (copy && !list.loaded()) { answer.error = "There is no checklist to copy."; return; }
    const std::string stem = fs::u8path(acf).stem().u8string();
    const bool with = where == "aircraft";
    std::error_code ec;
    int aircraft = 0;
    for (fs::directory_iterator i(folder, ec), end; !ec && i != end; i.increment(ec)) aircraft += i->path().extension() == ".acf";
    fs::path to = with && aircraft == 1 ? folder / "checkdeck.txt" : freeName(with ? folder : ownFolder(), stem + (with ? "_checkdeck" : ""));
    if (fs::exists(to, ec)) to = freeName(folder, stem + "_checkdeck");
    fs::create_directories(to.parent_path(), ec);
    if (name.empty()) {
        char title[260] = "";
        if (XPLMDataRef r = XPLMFindDataRef("sim/aircraft/view/acf_ui_name")) XPLMGetDatab(r, title, 0, sizeof title - 1);
        name = *title ? title : stem;
    }
    for (char &c : name) if ((unsigned char)c < 0x20) c = ' ';
    std::string text = newFile(name, acf);
    if (!copy && from != "empty") {
        const auto there = xchecklists(folder, acf);      // one of these, not any file on the disk
        const auto it = std::find_if(there.begin(), there.end(), [&](const fs::path &f) { return shortPath(f) == from; });
        if (it == there.end()) { answer.error = "That Xchecklist file is not there any more."; return; }
        Imported made;
        if (!importXchecklist(slurp(*it), name, acf, made, answer.error)) return;
        text = made.text;
        madeItems = made.items; madeLinks = made.linked; madeLeft = made.left;
    }
    if (copy) {
        std::string names;
        for (const auto &a : list.profile().aircraft) names += a + ", ";
        if (list.profile().aircraft.empty() || !isFor(list.profile(), acf)) names += acf + ", ";
        Edited e;
        if (!edit(fileText, "about\nname: " + name + "\naircraft: " + names.substr(0, names.size() - 2), e, answer.error)) return;
        text = e.text;
    }
    if (forLivery) settleOthers();             // before there is another file to find
    if (!writeOwn(to, text, answer.error)) return;
    backedUp.insert(to);
    useFile(shortPath(to), forLivery);
    answer.section = 0;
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

// The first line is "id" and "revision" of the page that asks, and the key. The rest is the
// change (Edit.h) or one of ours. The answer, with the same id, is in checkdeck/edit_state.
// ---- the phone ----

bool oldCode = false;      // a new code could not be saved: the file still has the one before, which is to be good no more

void startPhone() {
    phone.stop();
    if (!settings.phone || oldCode) return;
    const std::string html = "text/html; charset=utf-8", css = "text/css; charset=utf-8", js = "text/javascript; charset=utf-8";
    const std::vector<std::array<std::string, 3>> files = {{"/", "index.html", html}, {"/app.css", "app.css", css}, {"/typing.js", "typing.js", js},
        {"/edit.js", "edit.js", js}, {"/app.js", "app.js", js}, {"/link.js", "remote.js", js}};      // out there the line goes to us, not to X-Plane
    Page p;
    for (const auto &f : files) p[f[0]] = {f[2], slurp(pluginFolder() / kPage / f[1])};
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
        if (p.of != revision && p.name.compare(0, 9, "settings/") != 0) continue;       // pressed in a checklist that is gone: it would tick something else
        if (!p.number) runCommand("checkdeck/" + p.name);
        else if (XPLMDataRef r = XPLMFindDataRef(("checkdeck/" + p.name).c_str())) XPLMSetDatai(r, p.value);
    }
    static int of = -1;
    if (of != revision) { of = revision; phone.tell("list", json.empty() ? "null" : json); }
    phone.tell("state", "{\"revision\":" + std::to_string(revision) + ",\"name\":" + ::quoted(list.profile().name) + ",\"note\":" + ::quoted(note) +
        ",\"ticks\":" + numbers(list.ticks()) + ",\"met\":" + numbers(list.met()) + ",\"current\":" + std::to_string(list.current()) +
        ",\"current_has_view\":" + std::to_string(int(item() && !item()->at.empty())) + ",\"section\":" + std::to_string(section()) +
        ",\"choice\":" + std::to_string(list.choice()) + ",\"look_at\":" + std::to_string(look.on() ? look.item : -1) +
        ",\"settings/self_tick\":" + std::to_string(settings.selfTick) + ",\"settings/look_back_seconds\":" + std::to_string(settings.lookBack) +
        ",\"settings/auto_next\":" + std::to_string(settings.autoNext) + ",\"livery_offer\":" + ::quoted(otherName) + "}");
}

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
    answer.error.clear();
    answer.section = answer.item = -1;
    std::istringstream words(what.substr(0, what.find('\n')));
    std::string rest;
    words >> word;
    std::getline(words, rest);
    if (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
    if (word == "pick" && view.headset()) answer.error = "Take the headset off for this: it needs clicks on the screen.";
    else if (word == "pick") { if (view.cockpit()) startPick(rest); else answer.error = "Go to the 3D cockpit first."; }
    else if (word == "pick_click") {           // as a click there would, in parts of the screen's width and height
        double x = 0.5, y = 0.5;
        std::istringstream(rest) >> x >> y;
        int l = 0, t = 0, r = 0, b = 0;
        screen(l, t, r, b);
        pickAt(x * (r - l), y * (t - b), r - l, t - b);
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
    else if (word == "files") listFiles();
    else if (word == "use") useFile(rest);
    else if (word == "liveries") askLiveries(rest);
    else if (word == "link" || word == "unlink") linkLiveries(rest, what.substr(std::min(what.find('\n'), what.size())), word == "link");
    else if (word == "others") useForOthers(rest);
    else if (word == "undo_links") unlinkAgain();
    else if (word == "create") {               // where, and from what; its name in the next line, and "livery" in one more if it is only for this one
        const auto line = what.find('\n'), next = line == std::string::npos ? line : what.find('\n', line + 1);
        const auto space = rest.find(' ');
        createFile(rest.substr(0, space), space == std::string::npos ? "empty" : rest.substr(space + 1), line == std::string::npos ? "" : what.substr(line + 1, next - line - 1),
            next != std::string::npos && what.substr(next + 1) == "livery");
    }
    else if (of != revision) answer.error = "The checklist changed in the meantime. Please do that once more.";
    else if (word == "undo") takeBack();
    else change(what);
    answer.of = revision;
    ++editTurn;
}

const std::string &editState() {
    static std::string text;
    static int made = -1;
    if (made == editTurn) return text;
    made = editTurn;
    static const char *const picks[] = {"", "first", "aside", "second", "done", "missed"}, *const watches[] = {"", "quiet", "ready", "reading", "found"};
    return text = "{\"id\":" + std::to_string(answer.id) + ",\"revision\":" + std::to_string(answer.of) + ",\"error\":" + ::quoted(answer.error) + ",\"section\":" + std::to_string(answer.section) +
        ",\"item\":" + std::to_string(answer.item) + ",\"undo\":" + std::to_string(undo.size()) +
        ",\"pick\":{\"step\":\"" + picks[pick.state] + "\"" + (pick.found.empty() ? "" : "," + pick.found) + "},\"watch\":{\"step\":\"" + watches[watch.state] +
        "\",\"again\":" + (watch.knowOn ? "true" : "false") + (watch.found.empty() ? "" : "," + watch.found) + "},\"files\":" + files + ",\"others\":" + others + ",\"liveries\":" + liveries + ",\"undo_links\":" + std::to_string(linkedBefore.size()) +
        ",\"made\":[" + std::to_string(madeItems) + "," + std::to_string(madeLinks) + "," + std::to_string(madeLeft) + "]}";
}

// ---- typing ----

// X-Plane's keys go to the page only while a text field there wants them. Afterwards its own
// keys must work again: X-Plane takes them back from a window, but not from a device outside.
void takeKeys(bool on) {
    if (!on) XPLMTakeKeyboardFocus(nullptr);
    else if (insideShown()) XPLMTakeKeyboardFocus(page);
    else if (awayShown()) XPLMTakeAvionicsKeyboardFocus(away);
}
bool haveKeys() { return (insideShown() && XPLMHasKeyboardFocus(page)) || (awayShown() && XPLMHasAvionicsKeyboardFocus(away)); }

// ---- commands ----

int inRange(int v, int low, int high) { return std::clamp(v, low, high); }

void setSetting(const Setting &s, int v) {
    v = inRange(v, s.low, s.high);
    if (settings.*s.value == v) return;
    settings.*s.value = v;
    if (s.value == &Settings::aircraftFolderFirst) settings.used.erase(userAircraft().acf);      // or it would seem to do nothing
    saveSettings();
    if (s.value == &Settings::aircraftFolderFirst) { linkedBefore.clear(); kept.clear(); otherName.clear(); goHome(); loadForAircraft(); }
}

int section() { return list.sectionOf(list.current()); }
void pickChoice(int c) {
    const int before = list.current();
    list.setChoice(c);
    if (list.current() != before) follow(false);         // it went to the other approach: the eye does not stay at this one
}
void lookToggle() { if (look.on()) goHome(); else goLook(list.current()); }

// X-Plane's lists of commands for keys and joysticks make headings out of what comes before the
// last slash, and sort by name below it. So: the everyday ones on top, the others in groups.
struct Command { const char *name, *text; void (*run)(); XPLMCommandRef ref; } commands[] = {
    {"checkdeck/next_and_look", "Tick this item, then look at the next one", [] { list.next(settings.autoNext); follow(true); }, nullptr},
    {"checkdeck/next", "Tick this item and go to the next", [] { list.next(settings.autoNext); follow(false); }, nullptr},
    {"checkdeck/back", "Untick the last item and return to it", [] { list.back(); follow(false); }, nullptr},
    {"checkdeck/look", "Look at this item, press again to look back", lookToggle, nullptr},
    {"checkdeck/show_or_hide", "Show or hide the checklist window", [] { showPage(!pageShown()); }, nullptr},
    {"checkdeck/item/next", "Go to the next item, ticking nothing", [] { list.step(1); follow(false); }, nullptr},
    {"checkdeck/item/previous", "Go to the previous item, ticking nothing", [] { list.step(-1); follow(false); }, nullptr},
    {"checkdeck/item/toggle", "Tick or untick this item", [] { list.toggle(list.current(), settings.autoNext); follow(false); }, nullptr},
    {"checkdeck/item/look_back", "Look back to where you were", goHome, nullptr},
    {"checkdeck/section/next", "Go to the next section", [] { list.moveSection(1); follow(false); }, nullptr},
    {"checkdeck/section/previous", "Go to the previous section", [] { list.moveSection(-1); follow(false); }, nullptr},
    {"checkdeck/section/next_choice", "Pick the next choice, such as the approach", [] {
        const int n = int(list.profile().choices.size());
        if (n) pickChoice((list.choice() + 1) % n);
    }, nullptr},
    {"checkdeck/section/reset", "Reset this section", [] { list.resetSection(section()); follow(false); }, nullptr},
    {"checkdeck/checklist/reset", "Reset the whole checklist", restartChecklist, nullptr},
    {"checkdeck/checklist/reload", "Read the checklist file again", readAgain, nullptr},
    {"checkdeck/checklist/change", "Change to the checklist this livery uses, when CheckDeck asks", [] { if (!otherName.empty()) changeChecklist(); }, nullptr},
    {"checkdeck/checklist/stay", "Stay with this checklist, when CheckDeck asks", [] { if (!otherName.empty()) stayWithChecklist(); }, nullptr},
    {"checkdeck/checklist/self_tick", "Turn ticking by itself on or off", [] { setSetting(kSettings[0], !settings.selfTick); }, nullptr},
    {"checkdeck/checklist/auto_next", "Turn going on to the next section by itself on or off", [] { setSetting(kSettings[6], !settings.autoNext); }, nullptr},
    {"checkdeck/window/toggle", "Show the checklist window, or hide it when it shows", [] { showPage(!pageShown()); }, nullptr},
    {"checkdeck/window/show", "Show the checklist window", [] { showPage(true); }, nullptr},
    {"checkdeck/window/hide", "Hide the checklist window", [] { showPage(false); }, nullptr},
    {"checkdeck/window/pop_out", "Move the checklist out of X-Plane, or back in", moveOutOrIn, nullptr},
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
    if (of == revision && now - made < 0.4) return text;
    made = now;
    of = revision;
    text = "[";
    const auto &items = list.profile().items;
    for (size_t i = 0; i < items.size(); ++i) {
        if (items[i].when.empty()) continue;
        text += std::string(text.size() > 1 ? "," : "") + "{\"item\":" + std::to_string(i) + ",\"when\":[";
        for (size_t c = 0; c < items[i].when.size(); ++c) {
            const Condition &w = items[i].when[c];
            double v = 0;
            const std::string number = readSide(w.a.name.empty() ? w.b : w.a, v) && std::isfinite(v) ? withDigits(v, 6) : "null";
            text += std::string(c ? "," : "") + "{\"text\":" + quoted(w.text) + ",\"now\":" + number + "}";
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

void offerAll() {
    offerInt("checkdeck/revision", [](void *) { return revision; });          // goes up when a checklist is read
    offerText("checkdeck/version", []() -> const std::string & { static const std::string v = CHECKDECK_VERSION; return v; });
    offerText("checkdeck/name", []() -> const std::string & { return list.profile().name; });
    offerText("checkdeck/file", []() -> const std::string & { return file; });
    offerText("checkdeck/note", []() -> const std::string & { return note; });
    offerText("checkdeck/livery", []() -> const std::string & { return livery; });              // its folder; empty: the aircraft's own paint
    offerText("checkdeck/livery_offer", []() -> const std::string & { return otherName; });       // the name of its checklist, while the ticks in another one are in the way
    offerText("checkdeck/livery_info", liveryInfo);
    offerInt("checkdeck/editing", [](void *) { return int(editing); }, [](void *, int v) { editing = v != 0; });       // the page's: no other checklist now
    offerText("checkdeck/json", []() -> const std::string & { return json; });
    offerText("checkdeck/links", links);
    offerInts("checkdeck/ticks", [](void *, int *o, int at, int max) { return ints(list.ticks(), o, at, max); });
    offerInts("checkdeck/met", [](void *, int *o, int at, int max) { return ints(list.met(), o, at, max); });
    offerInt("checkdeck/items", [](void *) { return doneInFlight(true); });
    offerInt("checkdeck/items_done", [](void *) { return doneInFlight(false); });

    offerInt("checkdeck/current", [](void *) { return list.current(); }, [](void *, int i) { list.setCurrent(i); follow(false); });
    offerText("checkdeck/current_text", []() -> const std::string & { return item() ? item()->text : kNone; });
    offerText("checkdeck/current_action", []() -> const std::string & { return item() ? item()->action : kNone; });
    offerText("checkdeck/current_panel", []() -> const std::string & { return item() ? item()->panel : kNone; });
    offerInt("checkdeck/current_tick", [](void *) { return item() ? list.ticks()[list.current()] : 0; });
    offerInt("checkdeck/current_met", [](void *) { return item() ? list.met()[list.current()] : -1; });
    offerInt("checkdeck/current_has_view", [](void *) { return int(item() && !item()->at.empty()); });

    offerInt("checkdeck/section", [](void *) { return section(); }, [](void *, int s) { list.setSection(s); follow(false); });
    offerText("checkdeck/section_name", []() -> const std::string & { return section() < 0 ? kNone : list.profile().sections[section()].name; });
    offerInt("checkdeck/section_items", [](void *) { return section() < 0 ? 0 : list.profile().sections[section()].count; });
    offerInt("checkdeck/section_done", [](void *) { return list.ticked(section()); });
    offerInt("checkdeck/sections", [](void *) { return int(list.profile().sections.size()); });

    offerInt("checkdeck/choice", [](void *) { return list.choice(); }, [](void *, int i) { pickChoice(i); });
    offerText("checkdeck/choice_name", []() -> const std::string & {
        return list.choice() < int(list.profile().choices.size()) ? list.profile().choices[list.choice()] : kNone;
    });
    // Write an item's number to look at it, -1 to look back.
    offerInt("checkdeck/look_at", [](void *) { return look.on() ? look.item : -1; }, [](void *, int i) {
        if (i < 0) goHome();
        else goLook(i);
    });
    offerInt("checkdeck/window_open", [](void *) { return int(pageShown()); }, [](void *, int v) { showPage(v != 0); });
    offerInt("checkdeck/window_popped_out", [](void *) { return int(awayShown()); });
    offerInt("checkdeck/window_own_frame", [](void *) { return int(ownFrame()); });
    offerInt("checkdeck/window_drag", [](void *) { return drag.hold; }, [](void *, int v) { dragPage(std::clamp(v, int(Drop), int(Left))); });
    offerInt("checkdeck/keyboard", [](void *) { return int(haveKeys()); }, [](void *, int v) { takeKeys(v != 0); });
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
    offerInt("checkdeck/toggle", [](void *) { return -1; }, [](void *, int i) { list.toggle(i, settings.autoNext); follow(false); });
    offerInt("checkdeck/reset_section", [](void *) { return -1; }, [](void *, int i) { list.resetSection(i); follow(false); });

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
        if (look.on() && look.item == before && list.current() != before) follow(true);
        else if (!done && look.on() && look.item == before && list.sectionDone(list.sectionOf(before))) goHome();
    }
    if (newLivery && !look.on() && !pick.on() && !(editing && pageShown())) { checkLivery(freshLivery); freshLivery = false; }
    runPhone();
    moveView();
    runPick();
    runWatch();
}

// Before it: whatever makes or removes a window or an object.
void everyWindow() {
    if (between()) return;
    loadFont();
    showPick();
    showRing();
    showRings();
    movePage();
    showOutline();
    watchPage();
}

float pace() { return look.state == Look::Off && !drag.hold && !cover.since && !pick.on() && rings.empty() ? (phone.on() ? 0.05f : 0.2f) : -1.0f; }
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
    if (look.state != Look::Off && look.state != Look::Waiting && !look.inVr) view.write(look.home);
    look.state = Look::Off;
    look.inVr = false;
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
    view.find();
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
        told = newLivery = freshLivery = editing = false;
        kept.clear();
        otherName.clear();
        similar.clear();
        linkedBefore.clear();
        watch = Watch();
        loading = 0;
        startPhone();
        loadForAircraft();
    });
    return 1;
}

PLUGIN_API void XPluginDisable() {
    phone.stop();
    lookBackNow();
    showPick();
    saveSettings();
    if (outline) { XPLMDestroyWindow(outline); outline = nullptr; }
    drag.hold = Drop;
    cover = {};
    if (page) { XPLMDestroyWindow(page); page = nullptr; }
    letCloseBox();
    if (away) { XPLMDestroyAvionics(away); away = nullptr; }
    if (loop) { XPLMDestroyFlightLoop(loop); loop = nullptr; }
    if (makeLoop) { XPLMDestroyFlightLoop(makeLoop); makeLoop = nullptr; }
    dropRings();
    for (auto &c : commands) XPLMUnregisterCommandHandler(c.ref, onCommand, 1, &c);
}

PLUGIN_API void XPluginStop() {
    if (ringObject) XPLMUnloadObject(ringObject);
    if (font) XPLMDestroyFont(font);
    for (auto r : offered) XPLMUnregisterDataAccessor(r);
    offered.clear();
    if (menu) XPLMDestroyMenu(menu);
    if (menuItem >= 0) XPLMRemoveMenuItem(XPLMFindPluginsMenu(), menuItem);
}

PLUGIN_API void XPluginReceiveMessage(XPLMPluginID, int message, void *param) {
    // Nothing of the old aircraft is read, written or drawn while X-Plane takes it apart.
    if (message == XPLM_MSG_PLANE_UNLOADED && intptr_t(param) == XPLM_USER_AIRCRAFT) safely("leaving an aircraft", [] {
        letGo();
        endPick(false);
        showPick();
        showRing();
        dropRings();
        setLooking(false);
        watch = Watch();
        refs.clear();
        openAt = 0;
        loading = clockNow();
    });
    if (message == XPLM_MSG_PLANE_LOADED && intptr_t(param) == XPLM_USER_AIRCRAFT) safely("loading a checklist", [] {
        loading = 0;
        begins = true;
        liveryDue = clockNow();
        inside.known = false;
        endPick(false);
        watch = Watch();
        ++editTurn;
        kept.clear();
        otherName.clear();
        similar.clear();
        linkedBefore.clear();
        loadForAircraft();
        if (settings.openWithAircraft && list.loaded()) openAt = clockNow() + 2;
    });
    // Comes once for each change, after the aircraft and after a new flight. While an eye is on or
    // something is being edited it waits: see everyFrame.
    if (message == XPLM_MSG_LIVERY_LOADED && intptr_t(param) == XPLM_USER_AIRCRAFT) {
        newLivery = true;
        if (clockNow() - liveryDue < 180) freshLivery = true;
        liveryDue = -1e9;
    }
    // The head is the pilot's from here on: whatever was moving the view is over.
    if (message == XPLM_MSG_ENTERED_VR) safely("going into VR", [] { lookBackNow(); showPick(); });
    // X-Plane keeps the zoom in its preferences: ours must not be the one it finds there.
    if (message == XPLM_MSG_WILL_WRITE_PREFS) safely("saving", [] { lookBackNow(); saveSettings(); });
    // A new flight. With a new aircraft this comes some seconds after it: whoever pressed an eye
    // in between still wants to look.
    if (message == XPLM_MSG_AIRPORT_LOADED && list.loaded()) safely("a new flight", [] {
        newFlight = clockNow();
        if (!begins) letGo();
        if (!begins) liveryDue = clockNow();       // a new aircraft has told it by now
        begins = false;
        newLivery = freshLivery = true;
        kept.clear();
        otherName.clear();
        list.restart();
        ++revision;                            // nothing pressed or typed before counts in this one
    });
}
