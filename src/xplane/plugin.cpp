// CheckDeck: a checklist that can look at each control and tick itself.
// Everything in this folder talks to X-Plane; what is in src/ itself knows nothing about it.
// Here the parts are put together: what there is of each, start and stop, X-Plane's messages, and
// what happens with every frame.
#include "Actions.h"
#include "AircraftReader.h"
#include "AllDatarefs.h"
#include "Banner.h"
#include "Basics.h"
#include "Checker.h"
#include "Checklist.h"
#include "ChecklistWindow.h"
#include "Editor.h"
#include "Files.h"
#include "Finder.h"
#include "Keys.h"
#include "Offers.h"
#include "Pick.h"
#include "PickWindow.h"
#include "PlainWindow.h"
#include "RealCockpit.h"
#include "RealCommands.h"
#include "RealHangar.h"
#include "RealInside.h"
#include "RealOffers.h"
#include "RealOutside.h"
#include "Remote.h"
#include "Ring.h"
#include "Session.h"
#include "WhileLooking.h"

#include <XPLMDataAccess.h>
#include <XPLMPlanes.h>
#include <XPLMPlugin.h>
#include <XPLMProcessing.h>

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>

namespace fs = std::filesystem;

namespace {

Checklist list;
Settings settings, saved;

// ---- the view: looking at a control, and placing one ----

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
void clickPart(double x, double y);
void endPick(bool home);

RealCockpit cockpit(wake);
Head head(cockpit);
Look look(cockpit, head, list);
Pick pick(cockpit, head, look);

Banner banner(pageBox);
RingWindow ringWindow(cockpit, look, list, banner);
RingInVr ringInVr(cockpit, look, list);
PickWindow pickWindow(pick, banner, clickPick);
WhileLooking whileLooking;

// ---- the checklist, its editor, and what they read ----

AircraftReader reader;
AllDatarefs allDatarefs;
RealHangar hangar({saveSettings, checklistGoes, [] { reader.forget(); }});
Session session(hangar, list, look, settings);
Checker checker(list, look, settings, hangar, [](const Side &s, double &out) { return reader.read(s, out); });
Finder finder(allDatarefs);

fs::path preferences(const char *file) { return fs::u8path(systemPath()) / "Output" / "preferences" / file; }

Keys keys([](const std::string &text) { return save(preferences("CheckDeck.key"), text); });

void press(const std::string &name);
void write(const std::string &name, int value);
void tellPages();

Remote remote(list, look, session, settings, keys, hangar,
    {[] { return readPage(pageFolder(), fs::u8path(systemPath()) / "Resources" / "fonts"); }, tellPages, press, write});
Editor editor(session, pick, finder, keys, cockpit, hangar,
    {[](int v) { remote.set(v); }, [] { remote.newCode(); }, clickPart, [] { endPick(true); }});

// ---- the checklist window ----

// What our windows get in their address, and nobody else: neither is in a dataref or in the log.
std::string forPage() {
    return "key=" + keys.key() + "&code=" + keys.code() + "&phone=" + std::to_string(settings.phone) + "&at=" + remote.address();
}

RealInside inside(settings, {saveSettings, wake, forPage});
RealOutside outside(settings, forPage);
ChecklistWindow window(inside, outside, cockpit, settings, {saveSettings, [] { if (pick.on()) endPick(true); }});       // or clicks in the cockpit would still go to it

// ---- what others see and press ----

Actions actions(list, look, session, window, settings, hangar);
RealCommands ourCommands(actions);
Offered offered{list, look, settings, session, actions, editor, checker, window, inside, CHECKDECK_VERSION};
RealOffers offers;

// ---- what the parts ask of each other ----

std::optional<Box> pageBox() { return inside.box(); }

void saveSettings() {
    window.remember();
    if (settings == saved) return;
    if (save(preferences("CheckDeck.prf"), settings.text())) saved = settings;
}

// Both windows again, with what is new in their address, and on the page where it was asked for.
void tellPages() {
    inside.tell("&open=phone");
    outside.tell("&open=phone");
}

void press(const std::string &name) { ourCommands.run("checkdeck/" + name); }
void write(const std::string &name, int value) {
    if (XPLMDataRef r = XPLMFindDataRef(("checkdeck/" + name).c_str())) XPLMSetDatai(r, value);
}

// A view on its way home gets there first: see showRing.
void checklistGoes() {
    if (!look.returning()) whileLooking.set(false, list.profile());
    reader.forget();
    checker.newChecklist();
}

void clickPick(double x, double y, double width, double height) {
    if (pick.click(x, y, width, height)) editor.touch();
}
void clickPart(double x, double y) {
    const Box all = screenBox();
    const double width = all.r - all.l, height = all.t - all.b;
    clickPick(x * width, y * height, width, height);
}
void endPick(bool home) {
    pick.end(home);
    editor.touch();
}

// Until the view is home: the yoke must not come back in front of a camera on its way. And while
// a control is being placed, which may be behind it.
void showRing() {
    const bool ring = look.onScreen();        // first: an aircraft may answer a change of its datarefs with a command of ours
    whileLooking.set(ring || look.returning() || pick.on(), list.profile());
    ringWindow.show(ring);
}

// ---- running ----

bool told = false;         // the tools that list datarefs
double loading = 0;        // since when the old aircraft is gone and the new one not there yet; 0: it is there

bool between() { return loading && clockNow() - loading < 180; }        // two aircraft

// After the flight model: the checklist and the view.
void everyFrame() {
    if (between()) return;
    if (!told) { told = true; offers.tellTools(); }
    checker.everyFrame(clockNow());
    if (session.liveryWaits() && !look.on() && !pick.on() && !(editor.open() && window.shown())) session.checkLivery();
    remote.everyFrame();
    look.everyFrame(settings.lookBack);
    if (pick.everyFrame()) editor.touch();
    if (finder.everyFrame(clockNow())) editor.touch();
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

float pace() { return look.idle() && !inside.busy() && !pick.on() && !ringInVr.shown() ? (remote.on() ? 0.05f : 0.2f) : -1.0f; }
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

} // namespace

PLUGIN_API int XPluginStart(char *name, char *sig, char *desc) {
    std::snprintf(name, 256, "CheckDeck");            // the SDK gives us 256 for each
    std::snprintf(sig, 256, "com.checkdeck.xplane");
    std::snprintf(desc, 256, "A checklist that shows you each control, and can tick itself.");
    XPLMEnableFeature("XPLM_USE_NATIVE_PATHS", 1);
    XPLMEnableFeature("XPLM_USE_NATIVE_WIDGET_WINDOWS", 1);
    say(std::string("version ") + CHECKDECK_VERSION);
    cockpit.find();
    ourCommands.make();
    offerAll(offers, offered);
    ourCommands.makeMenu();
    return 1;
}

PLUGIN_API int XPluginEnable() {
    ourCommands.listen();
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
        keys.read(slurp(preferences("CheckDeck.key")));
        settings = Settings();                 // nothing of the time before we were turned off
        settings.read(slurp(preferences("CheckDeck.prf")));
        saved = settings;
        told = false;
        editor.setOpen(false);
        finder.stop();
        loading = 0;
        session.turnedOn();
        remote.start();
    });
    return 1;
}

PLUGIN_API void XPluginDisable() {
    remote.stop();
    lookBackNow();
    pickWindow.show();
    saveSettings();
    window.notSoon();
    inside.end();
    outside.end();
    if (loop) { XPLMDestroyFlightLoop(loop); loop = nullptr; }
    if (makeLoop) { XPLMDestroyFlightLoop(makeLoop); makeLoop = nullptr; }
    ringInVr.drop();
    ourCommands.stopListening();
}

PLUGIN_API void XPluginStop() {
    ringInVr.unload();
    banner.unload();
    offers.end();
    ourCommands.endMenu();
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
        finder.stop();
        reader.forget();
        window.notSoon();
        loading = clockNow();
    });
    if (message == XPLM_MSG_PLANE_LOADED && intptr_t(param) == XPLM_USER_AIRCRAFT) safely("loading a checklist", [] {
        loading = 0;
        look.forgetSeat();
        endPick(false);
        finder.stop();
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
