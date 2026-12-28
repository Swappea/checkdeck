// Closing a window outside can quit X-Plane without asking (12.4.5 on Windows). So we catch it
// before X-Plane does, and only close the checklist. Elsewhere these do nothing.
#pragma once

void catchCloseBox();          // again and again while the window shows: X-Plane may make it anew
void letCloseBox();
bool closeBoxPressed();        // since the last time it was asked
