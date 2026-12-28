// The checklist's two windows for the tests: they only remember what was done to them.
#pragma once
#include "Box.h"
#include "TwoWindows.h"

#include <utility>

class MadeUpInside final : public InsideWindow {
public:
    void open(bool ownFrame, bool headset) override {
        if (!made && !works) return;
        if (!made) { made = true; own = ownFrame; vr = headset; ++windows; }
        visible = true;
    }
    void hide() override { visible = false; }
    void close() override { made = visible = out = false; }
    bool there() const override { return made; }
    bool shown() const override { return made && visible; }
    bool ownFrame() const override { return own; }
    bool forHeadset() const override { return vr; }
    bool inVr() const override { return made && vr; }
    bool movedOut() const override { return out; }
    void takeBack() override { out = false; }
    bool dragged() const override { return held != Drop; }
    bool movable() const override { return shown() && own && !out; }
    int hold() const override { return held; }
    void drag(int hold) override { held = hold; }
    void fit() override { ++fits; }
    void remember() override { if (shown()) ++remembered; }
    void takeKeys() override { keys = true; }
    void giveKeysBack() override { keys = false; ++given; }
    bool hasKeys() const override { return shown() && keys; }

    bool works = true, made = false, visible = false, own = false, vr = false, out = false, keys = false;
    int held = Drop, windows = 0, fits = 0, remembered = 0, given = 0;
};

class MadeUpOutside final : public OutsideWindow {
public:
    bool make() override { made = works; return works; }
    void show() override { visible = true; in = false; }
    void hide() override { visible = pressed = false; }
    bool shown() const override { return made && visible; }
    bool movedIn() const override { return in; }
    bool closeAsked() override { return std::exchange(pressed, false); }
    void fit() override { ++fits; }
    void remember() override { if (shown()) ++remembered; }
    void takeKeys() override { keys = true; }
    bool hasKeys() const override { return shown() && keys; }

    bool works = true, made = false, visible = false, in = false, pressed = false, keys = false;
    int fits = 0, remembered = 0;
};
