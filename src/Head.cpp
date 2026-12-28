#include "Head.h"

// The angles only from inside: setting them in an outside view throws the pilot back into the
// seat, through the head of the figure that sits there. X-Plane comes back looking ahead anyway.
void Head::write(const Pose &p) {
    cockpit_.moveTo(p);
    if (!cockpit_.inside()) return;
    cockpit_.turnTo(p.psi, p.the);
    gave_ = p.the;
    gaveAt_ = cockpit_.frame();
}

// X-Plane sways the head with the aircraft: the pitch it tells has that in it, the pitch it is
// given has not. Put back as it was read, every look would leave the view a little higher. The
// sway shows from the frame after a write on.
void Head::steady(Home &home) const {
    const int frames = cockpit_.frame() - gaveAt_;
    if (home.steady || frames < 1 || frames > 3 || !cockpit_.inside()) return;
    home.pose.the = unswayed(home.pose.the, gave_, cockpit_.pose().the);
    home.steady = true;
}
