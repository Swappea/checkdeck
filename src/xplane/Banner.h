// Rounded panels, and the line of text over the cockpit while looking and placing.
#pragma once
#include "OnlyOne.h"
#include "Settings.h"

#include <XPLMPanelGraphics.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string>

using RoundedOutline = std::array<XPLMVertex_t, 36>;
RoundedOutline rounded(float l, float b, float r, float t, float radius);
void fillRounded(float l, float b, float r, float t, float radius, uint32_t colour);

class Banner : OnlyOne {
public:
    explicit Banner(std::optional<Box> (*checklist)()) : checklist_(checklist) {}      // where the checklist's window is, if inside X-Plane
    void loadFont();                 // not there yet when X-Plane starts: try again, but not for ever
    void unload();
    // "bottom" above the lower edge of the screen, in the middle, or beside the checklist where that would cover it.
    void draw(const Box &screen, float bottom, const std::string &line, const std::string &small, uint32_t colour) const;

private:
    std::optional<Box> (*checklist_)();
    XPLMFontHandle font_ = nullptr;
    int tries_ = 0;
};
