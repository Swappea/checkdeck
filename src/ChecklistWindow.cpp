#include "ChecklistWindow.h"

void ChecklistWindow::show(bool want) {
    if (want == shown()) return;
    if (want) { if (settings_.outside && !cockpit_.headset()) goOut(); else openInside(); return; }
    hooks_.save();
    hooks_.closing();
    letKeysGo();
    inside_.hide();
    outside_.hide();
}

void ChecklistWindow::goOut() {
    settings_.outside = outside_.make();
    if (!settings_.outside) { openInside(); return; }
    settled_ = cockpit_.now() + 1;
    letKeysGo();
    inside_.hide();
    outside_.show();
}

void ChecklistWindow::goIn() {
    settings_.outside = 0;
    letKeysGo();
    outside_.hide();
    openInside();
}

void ChecklistWindow::moveOutOrIn() {
    if (inside_.inVr()) return;
    if (!shown()) { show(true); return; }
    hooks_.save();
    if (outside_.shown()) goIn();              // not what the settings say: with the headset on it was inside all the same
    else if (!cockpit_.headset()) goOut();
}

// X-Plane's keys go to the page only while a text field there wants them. Afterwards its own
// keys must work again: X-Plane takes them back from a window, but not from a device outside.
void ChecklistWindow::takeKeys(bool on) {
    if (!on) inside_.giveKeysBack();
    else if (inside_.shown()) inside_.takeKeys();
    else if (outside_.shown()) outside_.takeKeys();
}

// Before a window goes: X-Plane's own keys would go on to it.
void ChecklistWindow::letKeysGo() { if (hasKeys()) takeKeys(false); }

void ChecklistWindow::remember() {
    inside_.remember();
    if (cockpit_.now() > settled_) outside_.remember();
}

void ChecklistWindow::everyFrame() {
    const double now = cockpit_.now();
    if (openAt_ && now >= openAt_) { openAt_ = 0; show(true); }
    if (outside_.closeAsked()) { show(false); return; }
    if (now < settled_) return;
    if (outside_.shown() && outside_.movedIn()) { goIn(); return; }
    outside_.fit();
    if (!inside_.dragged()) inside_.fit();
    watchInside();
}

void ChecklistWindow::watchInside() {
    // A window stays behind on the screen when the pilot puts the headset on, and the other way round.
    if (inside_.there() && inside_.forHeadset() != cockpit_.headset()) {
        const bool was = inside_.shown();
        if (!inside_.forHeadset()) hooks_.save();
        inside_.close();
        if (was) openInside();
        return;
    }
    if (!inside_.shown() || inside_.inVr()) return;
    if (inside_.movedOut()) { inside_.takeBack(); goOut(); return; }
    if (inside_.ownFrame() != ownFrame() && !inside_.dragged()) {
        hooks_.save();
        inside_.close();
        openInside();
    }
}
