// What our windows in X-Plane have in common.
#pragma once
#include "Box.h"

#include <XPLMDisplay.h>

// Lets every click, key and turn of the wheel through, and draws nothing. The caller changes what it wants otherwise.
XPLMCreateWindow_t plainWindow();
// The same over all of the screen, without a frame, for something drawn in front of the cockpit.
XPLMCreateWindow_t overCockpit(XPLMDrawWindow_f draw, void *refcon);

Box screenBox();                              // several full-screen monitors: the first one X-Plane names
Box xplaneBox();                              // all of X-Plane, its other windows on several monitors too
Box boxOf(XPLMWindowID w);
void destroy(XPLMWindowID &w);                // if there is one, and forget it
