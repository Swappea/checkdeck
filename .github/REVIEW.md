# Reviewing a change

The **Review** workflow builds, tests and looks for what tools can find. This is the rest. Leave out what a change does not touch.

## Does it do what it says

- Only what the description says, and the description says all of it, also what was not tried and why.
- New logic that needs no X-Plane is in `src/`, not in `src/xplane/`, and has a test. A fixed bug has a test that failed before, where that is possible.
- Tried in X-Plane when it changes what the pilot sees or presses. A click made by a script is not a click.
- The other aircraft, the other window (inside, outside) and a checklist without eyes or links still work.

## C++

- A function does one thing and a class holds what belongs together. A `NOLINT` for its length is for code from before that rule, not for new code.
- Nothing throws into X-Plane: whatever it calls (a command, a flight loop, a dataref, a window) catches.
- Numbers from outside are checked before they are used: offsets and lengths in dataref callbacks can be negative or huge; item and section numbers can be stale.
- Item numbers kept across a change of the checklist are renumbered or dropped.
- What is made is destroyed in `XPluginDisable` or `XPluginStop`: windows, devices, flight loops, handlers, sockets, threads. X-Plane's functions are called from its main thread only.
- File names are UTF-8 and go through `fs::u8path`. File functions get an `error_code`.
- The view, the yoke and the keyboard are given back on every way out.

## Page

- Text from a checklist, a file name or a dataref goes in with `make()`, never as markup.
- It keeps nothing the plugin does not know, and what it cannot do is greyed out or says why.
- Every new thing has a button one can find, that works with the keyboard and has a name for screen readers.

## Security

Who may be trusted with what:

| From | Trust |
| --- | --- |
| The pilot, in CheckDeck's own windows | All of it |
| A checklist file | Somebody else wrote it. It may be wrong, huge or hostile |
| Datarefs and commands | Any plugin, any program on the PC, and through X-Plane's web server perhaps any web page can write ours |
| The network | Nobody, until the pilot turns it on and gives out the key |

- Can what comes in choose a file? Names are made by us or picked from our own list, never taken from a message. Only checklists are written, and only ones that read back.
- Can it make us write a dataref, run a command, start a program or open an address?
- Can it use up the memory, the disk or the time of a frame?
- Is something listening that was not before? On which address, for whom, and does it stop when it is turned off?
- Nothing secret in a log, a dataref, an address that gets shared, or an error message.
- Workflows: actions by their full hash, downloads with their checksum, no more permissions than needed, nothing from a pull request's title or branch in a script.

## For a public repository

- No names, paths, logs or pictures from somebody's PC.
- No text, pictures or files of an aircraft that is sold. A checklist for one is fine in our own words and with our own measurements.
- A checklist from somebody else: it has an `aircraft:` line, reads without problems, and its `while looking:` and `when:` lines name only what they need.
