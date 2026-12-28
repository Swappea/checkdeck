#include "RealCockpit.h"
#include "Basics.h"

#include <XPLMProcessing.h>
#include <XPLMUtilities.h>

namespace {
constexpr int kCockpit3D = 1026;        // sim/graphics/view/view_type in the 3D cockpit; the SDK has no name for it

double orZero(XPLMDataRef r) { return r ? XPLMGetDataf(r) : 0; }
}

void RealCockpit::find() {
    x_ = XPLMFindDataRef("sim/graphics/view/pilots_head_x");
    y_ = XPLMFindDataRef("sim/graphics/view/pilots_head_y");
    z_ = XPLMFindDataRef("sim/graphics/view/pilots_head_z");
    psi_ = XPLMFindDataRef("sim/graphics/view/pilots_head_psi");
    the_ = XPLMFindDataRef("sim/graphics/view/pilots_head_the");
    fov_ = XPLMFindDataRef("sim/graphics/view/field_of_view_deg");
    right_ = XPLMFindDataRef("sim/graphics/view/field_of_view_horizontal_deg");
    up_ = XPLMFindDataRef("sim/graphics/view/field_of_view_vertical_deg");
    roll_ = XPLMFindDataRef("sim/graphics/view/field_of_view_roll_deg");
    type_ = XPLMFindDataRef("sim/graphics/view/view_type");
    ground_ = XPLMFindDataRef("sim/flightmodel/failures/onground_any");
    vr_ = XPLMFindDataRef("sim/graphics/VR/enabled");
}

bool RealCockpit::headset() const {
#ifdef CHECKDECK_AS_IN_VR       // for a try without one
    return true;
#else
    return vr_ && XPLMGetDatai(vr_);
#endif
}

bool RealCockpit::inside() const { return XPLMGetDatai(type_) == kCockpit3D; }
void RealCockpit::goInside() { XPLMCommandOnce(XPLMFindCommand("sim/view/3d_cockpit_cmnd_look")); }
bool RealCockpit::onGround() const { return XPLMGetDatai(ground_) != 0; }

Pose RealCockpit::pose() const {
    return {XPLMGetDataf(x_), XPLMGetDataf(y_), XPLMGetDataf(z_), XPLMGetDataf(psi_), XPLMGetDataf(the_), XPLMGetDataf(fov_),
            orZero(right_), orZero(up_), orZero(roll_)};
}

void RealCockpit::moveTo(const Pose &p) {
    XPLMSetDataf(x_, float(p.x));
    XPLMSetDataf(y_, float(p.y));
    XPLMSetDataf(z_, float(p.z));
    zoomTo(p.fov);
}

void RealCockpit::turnTo(double psi, double the) {
    XPLMSetDataf(psi_, float(psi) >= 360 ? 0 : float(psi));
    XPLMSetDataf(the_, float(the));
}

void RealCockpit::zoomTo(double fov) { XPLMSetDataf(fov_, float(fov)); }
double RealCockpit::now() const { return clockNow(); }
int RealCockpit::frame() const { return XPLMGetCycleNumber(); }
