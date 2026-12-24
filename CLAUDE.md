# CheckDeck, for AI agents

An X-Plane 12 plugin (C++17, SDK 4.4.0): a checklist window that shows each control and ticks itself. README.md says what it does and what a checklist file looks like.

## Build and test

`bash build.sh` builds `build/CheckDeck/` and runs the tests. `build/checkdeck_tests <checklist.txt>` also checks a checklist file. On Windows it needs MSYS2 MinGW-w64.

## Where things are

- `src/Checklist.*`: reading files, ticks, moving on. No X-Plane in it, so the tests run it.
- `src/Eye.*`: where the camera goes and where the ring lands. Also plain maths.
- `src/plugin.cpp`: everything that touches X-Plane.
- `com.checkdeck.efb/`: the page in the window. It keeps no state of its own: it shows the plugin's datarefs and writes them.

## Rules

- This repository is meant to be public. Nothing personal in it: no names, paths, logs or screenshots from somebody's PC. Look at `git diff --cached` before every commit.
- No checklists for bought aircraft: their text and control positions belong to somebody else.
- To try a new build, restart X-Plane. A "reload plugins" command can crash it, through other plugins.
- X-Plane's `acf_peX/Y/Z` follow the pilot's head and are wrong while an aircraft loads: do not use them as the seat.
- X-Plane saves the zoom in its preferences when it quits, so the view must be back by `XPLM_MSG_WILL_WRITE_PREFS`.
- The checklist outside X-Plane is a cockpit device (`XPLMCreateAvionicsEx`), not the window moved out: X-Plane 12.4.5 draws a browser window that is moved out stretched to the size of the sim. Closing either kind can quit X-Plane, so on Windows the plugin catches the close. The page's own numbers and X-Plane's screenshots do not show that: look at a picture of the window itself.
- `XPLMGetElapsedTime` starts again when a flight loads. Do not wait on it.
