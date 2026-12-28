# CheckDeck, for AI agents

An X-Plane 12 plugin (C++17, SDK 4.4.0): a checklist window that shows each control and ticks itself. README.md says what it does and what a checklist file looks like.

## Build and test

`bash build.sh` builds `build/CheckDeck/` and runs the tests. `build/checkdeck_tests <checklist.txt>` also checks a checklist file. `npm ci --ignore-scripts && npm run check` looks at the page and runs `tests/page.test.mjs`: the real page against a stand-in for the plugin that answers late. On Windows it needs MSYS2 MinGW-w64.

## Where things are

`src/` knows nothing about X-Plane, so the tests can run all of it. `src/xplane/` is what talks to X-Plane. What decides something belongs in the first, what draws, reads or writes in the second.

- `src/Profile.*`: what is in a checklist file, reading it, and its JSON for the page. A new key in the file goes there. `src/Checklist.*`: ticks, moving on.
- `src/Edit.*`: changes to a checklist file, one function for each. `src/Lines.*`: the file as its lines, so that comments and everything else in it stay.
- `src/Import.*`: makes a checklist out of one for Xchecklist.
- `src/Actions.*`: all that the pilot can do, and the list of commands for it. `src/Offers.*`: the list of datarefs others can read and write. A new command or dataref goes there; `tests/action_tests.cpp` presses all of them.
- `src/Editor.*`: what the page's editor asks for, and the answer. `src/Keys.*`: the key it needs, and the code for a phone.
- `src/Finder.*`: finding the dataref behind a switch: what moved with it and with nothing else. `src/Link.*`: which of those is most likely the switch itself.
- `src/Checker.*`: asks the aircraft which items are done, and moves the eye on.
- `src/Livery.*`: which checklist a livery uses, and which liveries have a similar name.
- `src/Session.*`: the checklist that is open: its file, its revision, undo, and what happens when the livery or the aircraft changes. It asks these: `src/Shelf.*`, where checklists are looked for and which one counts; `src/Uses.*`, which livery uses what, and taking that back; `src/Overview.*`, the lists for the page; `src/Create.*`, a new checklist's text; `src/AircraftFolder.*` and `src/Files.*`.
- `src/Hangar.h`: all that the session needs from X-Plane; `tests/MadeUpHangar.h` is a made-up one, with real files in a folder of its own.
- `src/Asked.*`: what a phone or a browser asks for, and what is let through. `src/Phone.*`: the small web server for them, with its own thread. Off until the pilot turns it on. No X-Plane in it: its thread must never call X-Plane. `src/Remote.*`: what the phone is told, and what becomes of a press there.
- `src/Eye.*`: where the camera goes and where the ring lands. Also plain maths.
- `src/Look.*`: looking at a control and back, `src/Pick.*`: placing one with two clicks. Their states, and what leads from one to the other.
- `src/Head.*`: the pilot's head without the sway. `src/Cockpit.h`: all that these three need from X-Plane; `tests/MadeUpCockpit.h` is a made-up one.
- `src/ChecklistWindow.*`: the checklist's window for all the rest: shown or not, inside X-Plane or outside, with which frame. `src/WindowPlace.*`: where it goes. `src/Pull.*`: moving it and pulling it larger. `src/Box.*`: the sums. `src/TwoWindows.h`: all that it needs from the two real windows; `tests/MadeUpWindows.h` has two made-up ones, and `tests/MadeUpDesk.h` puts all the made-up parts together.
- `src/xplane/plugin.cpp`: the parts put together: start and stop, messages, the frame. What a part does belongs into the part.
- `src/xplane/RealCommands.*`: the commands and the menu in X-Plane. `RealOffers.*`: the datarefs. `AircraftReader.*`: reads what a checklist asks about, `AllDatarefs.*` everything there is, for the finder.
- `src/xplane/RealCockpit.*`: the view's datarefs. `RealHangar.*`: the aircraft, its livery, the folders. `Ring.*`, `PickWindow.*`, `Banner.*`: what is drawn over the cockpit. `WhileLooking.*`: the yoke out of the way and back. `RealInside.*`, `RealOutside.*`: the checklist's two windows, with `Outline.*`, what shows of a pull, and `CloseBox.*`, the close button Windows gives the one outside.
- `src/xplane/PlainWindow.*`, `Basics.*`: what all windows and all parts there share. Whatever owns a window or gives X-Plane its address is `OnlyOne`.
- `page/`: the page in the window. It keeps no state of its own: it shows the plugin's datarefs and writes them. `edit.js` is the editor, `remote.js` stands in for `link.js` on a phone, `typing.js` puts in the letters X-Plane does not deliver.

## Rules

- This repository is meant to be public. Nothing personal in it: no names, paths, logs or screenshots from somebody's PC. Look at `git diff --cached` before every commit.
- Checklists for bought aircraft are welcome in `checklists/`, in our own words and with our own measurements. No text or tables out of their manuals, no pictures, none of their files.
- The C++ follows the [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines). Most of all: a function does one thing and fits on a screen (F.2, F.3), what belongs together is a class with private members (C.8, C.9), and it is handed what it needs instead of reaching for a global (I.2). Limits, checked with every pull request: a function 60 lines and a complexity of 25 (`.clang-tidy`), a file 400 lines (`tools/check_size.sh`, which names the one that is older and longer).
- One bad line or one missing dataref costs its own item, never the checklist (`problems`, met -2). An item with a line that could not be read must not tick itself: that line may have been a condition.
- A dataref whose plugin has gone reads as 0: `lost()` in `src/xplane/AircraftReader.cpp` tells that from a real 0.
- To try a new build, restart X-Plane. A "reload plugins" command can crash it, through other plugins.
- X-Plane's `acf_peX/Y/Z` follow the pilot's head and are wrong while an aircraft loads: do not use them as the seat.
- In VR the view is the pilot's head: never write it. The ring there is `ring/ring.obj` (made by `tools/make_ring.py`), placed in the aircraft's own space. `-DCMAKE_CXX_FLAGS=-DCHECKDECK_AS_IN_VR` shows it without a headset; the window and the feel of it need a real one.
- X-Plane sways the pilot's head with the aircraft while it is not paused. `pilots_head_the` tells the pitch with the sway in it, and takes it without: written back as it was read, the view creeps. The sway shows one frame after a write, not at once. `Head::steady` takes it out of a pose the view has to come back to.
- X-Plane saves the zoom in its preferences when it quits, so the view must be back by `XPLM_MSG_WILL_WRITE_PREFS`.
- The checklist outside X-Plane is a cockpit device (`XPLMCreateAvionicsEx`), not the window moved out: X-Plane 12.4.5 draws a browser window that is moved out stretched to the size of the sim. Closing either kind can quit X-Plane, so on Windows the plugin catches the close. The page's own numbers and X-Plane's screenshots do not show that: look at a picture of the window itself.
- `XPLMGetElapsedTime` stands still while X-Plane is paused and starts again when a flight loads. Wait on `clockNow()`.
- In an outside view `pilots_head_psi` and `_the` are the outside camera's. Do not take them for the pilot's, and do not set them there: X-Plane then jumps into the cockpit, for a moment inside the pilot figure's head. A check of where the view starts and ends does not show that; record a video and look at its frames.
- The picture can be turned against the head: `field_of_view_horizontal_deg`, `_vertical_deg` and `_roll_deg`, for a monitor at the side. `Pose` carries them; whatever goes between the cockpit and the screen must use them.
- To try other screens, let X-Plane run in a window and change that window's size. X-Plane lowers its own text size in a small one. Its size and `pixel_multiplier` are in its preferences, which it writes when it quits.
- X-Plane's own keys stop working while a page has the keyboard: only take it for a text field, and give it back.
- A click in the page already gives it the keyboard. `XPLMTakeKeyboardFocus` after that takes the focus from the browser: typing still works, but the text cursor and the outline are gone. Focus set by a script does not show this; it takes real clicks.
- `XPLM_MSG_LIVERY_LOADED` comes once for each change, after the aircraft and after a new flight, some seconds after the command for a livery X-Plane has not shown yet. `acf_livery_path` is empty for the own paint, and slow: read it only then.
- Aircraft in one folder share their liveries: links are kept per `.acf` and looked up for all of them.
- Nothing secret in a dataref: X-Plane's web server shows all of them to every web page open on the PC. The windows get the key and the code in their address.
- Numbers of items and sections change with every edit, and answers come late. In `edit.js` a request keeps the item it was made for (`of`), one that moves numbers goes through `shift()`, and a revision that went on without us throws away what was typed (`strange`). The phone sends the revision it shows, and the plugin drops presses for another one.
- The editor writes somebody's own file. Never write one that does not read back, and never over a file that changed since it was read.
