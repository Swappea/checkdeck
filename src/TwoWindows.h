// The checklist's two windows, as far as src/ChecklistWindow needs them. The plugin gives it the
// real ones (xplane/RealInside, xplane/RealOutside), the tests two of their own.
#pragma once
#include "OnlyOne.h"

// In X-Plane, or in the headset.
class InsideWindow : OnlyOne {
public:
    virtual ~InsideWindow() = default;

    virtual void open(bool ownFrame, bool headset) = 0;      // make it, or show the one there is
    virtual void hide() = 0;
    virtual void close() = 0;              // it is no more: X-Plane decides on the frame when a window is made, so another frame is another window

    virtual bool there() const = 0;
    virtual bool shown() const = 0;
    virtual bool ownFrame() const = 0;     // what it was made with
    virtual bool forHeadset() const = 0;
    virtual bool inVr() const = 0;         // and where it is now
    virtual bool movedOut() const = 0;     // with the button in X-Plane's own frame
    virtual void takeBack() = 0;           // from there
    virtual bool dragged() const = 0;
    virtual bool movable() const = 0;      // without X-Plane's frame, so the page moves it
    virtual int hold() const = 0;          // where the pilot has it, see Hold in Box.h
    virtual void drag(int hold) = 0;

    virtual void fit() = 0;                // X-Plane may have another size
    virtual void remember() = 0;           // its place, for the settings
    virtual void takeKeys() = 0;
    virtual void giveKeysBack() = 0;       // to X-Plane, whichever window had them
    virtual bool hasKeys() const = 0;
};

// Outside X-Plane, in a window of its own.
class OutsideWindow : OnlyOne {
public:
    virtual ~OutsideWindow() = default;

    virtual bool make() = 0;               // false: X-Plane could not
    virtual void show() = 0;               // what make() made
    virtual void hide() = 0;

    virtual bool shown() const = 0;
    virtual bool movedIn() const = 0;      // back in, with X-Plane's own button
    virtual bool closeAsked() = 0;         // since the last time it was asked

    virtual void fit() = 0;                // the pilot may have pulled it to another size
    virtual void remember() = 0;
    virtual void takeKeys() = 0;
    virtual bool hasKeys() const = 0;
};
