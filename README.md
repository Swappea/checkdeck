# CheckDeck - X-Plane Plugin

A checklist inside X-Plane 12 that shows you each control, and can tick itself.

![The checklist window in the cockpit of X-Plane's Cessna 172](docs/window.jpg)

- **Look.** Press the eye beside an item. The camera goes to the control, looks straight at its panel and puts a ring round it: orange until it is set, then green. Press again to go back to where you were. In flight the view comes back by itself after a few seconds, and if you move it yourself it lets go.
- **Ticks itself**, if you turn that on in Settings. An item linked to the aircraft ticks when the switch really is set, in the checklist you are working on. Untick one by hand and it stays open until the switch moves. The rest you tick yourself.
- **One text file per aircraft.** Easy to write, change and share. It goes in the aircraft's folder or in `Output/CheckDeck`.
- **On a phone, a tablet or in a browser too**, if you turn that on.
- **Everything has a command and a dataref**, for keys, joystick buttons, a Stream Deck or another plugin.

![The eye: the camera looks straight at the switch panel, with a ring round the beacon switch](docs/look.jpg)

It comes with checklists for X-Plane's own Cessna 172 and for the Phenom 300 by Aerobask. For any other aircraft you [make one in the window](#making-a-checklist), or start from one for Xchecklist. **Made a good one? [Share it](CONTRIBUTING.md)**, and it can come with the next version.

This is the first public version. [What has been tried](#what-has-been-tried) says where your help is needed.

## Install

Download the zip from the [Releases page](../../releases), unpack it, copy the `CheckDeck` folder into `X-Plane 12/Resources/plugins/` and restart X-Plane. Do not use a "reload plugins" command for this: other plugins may crash.

On a Mac: the plugin is not signed with an Apple certificate, so macOS may refuse to open it after a download. Then run this once in Terminal, with your own X-Plane folder in it:

```
xattr -dr com.apple.quarantine "/path/to/X-Plane 12/Resources/plugins/CheckDeck"
```

To update, copy the new folder over the old one. Your own checklists and settings are in `Output` and stay.

Needs X-Plane 12.4.4 or newer.

## Use

Open the window with **Plugins > CheckDeck > Show or hide the checklist**.

- **Done, look at next** ticks the item and looks at the next one. The arrow beside it unticks the last one. **Look** shows the current one.
- When a section is done it stays on show, and the buttons become **Previous** and **Next section**. A key for **Done** goes on with one more press. To go on without that press, turn on **After the last item, go to the next section** in Settings.
- A checklist is made of sections, such as Before start and Taxi. Press the section's name for the list of all of them. The arrows go one back or on.
- The round arrow at the top resets this section or the whole checklist. A new flight resets it too.
- Drag the window by any place on its top bar, the buttons too. Pull its lower right corner or an edge to resize it. The arrow in the box moves it to a window of its own, on your other monitor if X-Plane leaves one free, and back. It opens again where you left it. If X-Plane is smaller by then, it is moved and shortened to fit.
- **Settings**: ticking by itself, going on to the next section by itself, when the view comes back, text size, opening with the aircraft, which folder to look in first, and whether the window has X-Plane's frame.
- **Settings > Show linked items** lists what each item waits for and what the aircraft says now. Use it when you write a checklist: a dataref that does not exist says "Not found".

### On a phone or in a browser

Press the **phone** at the top of the window and pick **On this PC** or **Home network**. The page then shows an address, such as `http://<this PC>:8790`, and a code. Open the address on the phone, type the code once, and you have the same checklist: tick, go on, look, reset. Looking moves the view in X-Plane.

- It is off until you turn it on, and stays on until you turn it off there.
- The phone cannot change a checklist file, read other files or reach the rest of X-Plane.
- **New code** shuts out every phone that has the old one.
- "Home network" only answers addresses of a home network, not of the internet. What is sent is not encrypted: leave it off in a network you share with strangers. Windows may ask whether X-Plane may use the network; allow private networks.

The circles mean what the ring in the cockpit means: orange for the item it is the turn of, green when it is done. An orange "Not set in the aircraft yet" means you ticked an item and the aircraft disagrees.

## Making a checklist

<img src="docs/editor.jpg" alt="The editor: an item with its name, action, eye and link to the aircraft" width="400" align="right">

No text editor needed. Without a checklist for the aircraft, press **Make a checklist** in the window. With one, press the pencil at the top: it edits this section, adds a section, or opens **Checklists**.

- **Checklists** lists all there are for the aircraft. Press one to use it; CheckDeck remembers that. **New checklist** makes your own, empty or as a copy of the one in use, which stays as it is.
- **Items and sections:** add, change, delete, and drag them by the grip on the left. A section is for every flight, only for a choice such as ILS, or kept apart until needed.
- **The eye:** press **Show where it is** and click the control in the cockpit. The view steps aside, and you click the same control again. From the two sides CheckDeck works out where it is. These clicks do not move the switch.
- **The link to the aircraft:** press **It is the other way** with the switch not set, move the switch, press **It is set**. CheckDeck lists what changed with it, the most likely first, and you pick one.

**From Xchecklist.** If the aircraft's folder has a `clist.txt` or `<name>_clist.txt`, press **Make a checklist** (or **Checklists > New checklist**) and pick it under **Start with**. CheckDeck makes its own file from it: the sections, the items, and the conditions it can use, such as `a/b:1`, `a/b:>0.5`, `a/b:10|20` and several of those with `&&`. Others, such as `||`, sums and "has moved", are left as comments, and you tick those items by hand. Xchecklist's own file is not changed.

Such a file does not say where the controls are. Press the section's name in the editor, **Show the places**, and CheckDeck asks for one item after the other: move the view to where you want to look from, click the control twice, and the next one comes. Skip what needs no eye, stop when you like, and go on another day.

Every change is saved at once into the checklist file, and **Undo** takes it back. Before the first change, a copy goes beside the file with `.bak` at the end.

## A checklist for each airline

<img src="docs/liveries.jpg" alt="The liveries that use a checklist, each with its picture" width="400" align="right">

An airline's own checklist can come up with its liveries. Where the aircraft has liveries, a line on the main view shows the one you are flying and the checklist it uses. Press it:

1. **New checklist**, as a copy of the one in use, makes the airline's own. Under **Which livery should use it?** choose **Only this one**.
2. Press the button to the right of a checklist, such as **Choose liveries**, and tick every livery that should use it. Those with a similar name come first. Type in the search box to find more, and tick all that were found with one press.

Every other livery keeps the aircraft's own checklist. **Any other livery**, on top of that list, says which one that is.

When you change the livery, its checklist comes by itself. With ticks in the one you are using, CheckDeck asks first, and nothing is lost until you press **Change**. A new flight starts with the livery's own.

What you choose counts for all the aircraft in one folder, as they share their liveries. If a checklist is deleted or a livery's folder renamed, that livery goes back to the aircraft's own.

## Checklist files

CheckDeck takes the one chosen for the livery, then the one picked under **Checklists**, or else the first of these that exists:

1. `<aircraft folder>/<name>_checkdeck.txt`, where `<name>.acf` is the aircraft. For folders with more than one aircraft in them.
2. `<aircraft folder>/checkdeck.txt`
3. Any other `.txt` in there with `checkdeck` in its name and the aircraft on its `aircraft:` line.
4. `Output/CheckDeck/<name>.txt`, then any other `.txt` in there with the aircraft on its `aircraft:` line.
5. The same in `Resources/plugins/CheckDeck/checklists/`. These come with CheckDeck, and an update replaces them. Change one in the window and your own copy goes to `Output/CheckDeck`, which no update touches.

In Settings you can put CheckDeck's folders before the aircraft's; that also forgets what you picked for this aircraft, but not what you chose for its liveries. After changing a file, press **Settings > Read the file again**.

**When something does not fit.** A line CheckDeck cannot read costs that line, not the checklist. The same goes for a dataref the aircraft does not have, after an update of the aircraft for instance: the item gets an orange sign and does not tick itself, you tick it by hand, and everything else works as before. The line **needs a look** above the items tells what is wrong; the names of missing datarefs are also in X-Plane's Log.txt. What CheckDeck cannot notice is a dataref that is still there and now means something else.

[checklists/Cessna_172SP.txt](checklists/Cessna_172SP.txt) is a short example to copy, [checklists/Phenom_300.txt](checklists/Phenom_300.txt) a whole one: from cold and dark to parked, five kinds of approach, icing and emergencies, for the Phenom 300 by Aerobask (which you need to have; nothing of it is in here).

```
checkdeck 1
name: My aircraft
aircraft: my.acf, my_float.acf
choices: ILS | Visual

[Power up]
Battery | ON | Left console, ELECTRICAL
  at: -0.654 0.158 -5.057
  face: 0 1 0.1
  when: sim/cockpit2/electrical/battery_on[0] = 1
Passengers | Briefed

[Before takeoff]
Flaps | 1 | Pedestal
-- Entering the runway --
Strobes | ON | Overhead

[ILS approach]
only for: ILS
Course | Final approach course | Glareshield

[Engine fire]
group: Emergencies
Thrust | IDLE | Pedestal
```

The first line is always `checkdeck 1`. A file with a higher number is for a newer CheckDeck; this one shows what it knows of it. Lines that start with `#` are comments.

**An item** is `name | action | panel`. Only the name is needed. `-- text --` is a heading above the next item.

**Lines under an item** start with a space or a tab:

| Line | Means |
| --- | --- |
| `when: dataref = 1` | Ticks when this is true. With several `when` lines, all must be. Use `=`, `!=`, `<`, `>`, `<=`, `>=`; the right side is a number or another dataref. `[0]` picks one of an array. |
| `at: x y z` | Where the control is, which gives the item its eye. In metres, as in `sim/graphics/view/pilots_head_x`, `_y`, `_z`. Several `at` lines give several rings. |
| `face: right up back` | Which way the panel faces, so that the camera can look straight at it. `0 1 0.1` is a console seen from above, `0 0 1` a panel ahead of you. Without it the camera looks from the seat. |
| `eye: x y z` | The exact place to look from, instead of `face`. |
| `ring: 0.05` | Radius of the ring in metres. |
| `zoom: 40` | Field of view in degrees. |

**Under a checklist's `[name]`:**

| Line | Means |
| --- | --- |
| `only for: ILS` | Part of the flight only when this choice is picked. |
| `group: Emergencies` | Kept apart from the flight, under this heading in the list. |

**At the top of the file:**

| Line | Means |
| --- | --- |
| `name:` | Shown in Settings. |
| `aircraft:` | The `.acf` files it is for. Leave it out and it is for any aircraft in that folder. |
| `choices:` | Such as the kinds of approach, separated by a vertical bar. |
| `seat: x y z` | The pilot's eyes. Without it, where they are when you press the eye. |
| `while looking: dataref = 1` | Set while the eye is on and put back after. For getting the yoke out of the way: `sim/graphics/view/hide_yoke`. Of X-Plane's own datarefs only those in `sim/graphics/`, so that a checklist from somebody else cannot touch the rest of the aircraft. |

**Finding positions.** With the aircraft loaded, `python tools/find_controls.py "<aircraft folder>" out.json` lists where every clickable control is.

**Sharing.** Your own words and measurements are yours to share. Text copied from a bought aircraft's manual is not. [CONTRIBUTING.md](CONTRIBUTING.md) says how your checklist gets into CheckDeck.

## Commands

For a joystick button or a key: in X-Plane, open **Settings > Joystick** or **Settings > Keyboard**, pick the button or key and search for `checkdeck`. All commands start with `checkdeck/`.

The everyday ones come first in X-Plane's list, the others are in groups below them.

| Command | Does |
| --- | --- |
| `next_and_look` | Tick this item, then look at the next one. In a section that is done: on to the next section |
| `next` | The same without looking |
| `back` | Untick the last item and return to it |
| `look` | Look at this item, press again to look back |
| `show_or_hide` | Show or hide the window, the same as `window/toggle` |
| **Item** | |
| `item/next`, `item/previous` | Move without ticking |
| `item/toggle` | Tick or untick this item |
| `item/look_back` | Look back |
| **Section** | |
| `section/next`, `section/previous` | Change section |
| `section/next_choice` | Pick the next choice, such as the approach |
| `section/reset` | Reset this section |
| **Checklist** | |
| `checklist/reset` | Reset the whole checklist, without asking |
| `checklist/reload` | Read the checklist file again |
| `checklist/change` | Change to the checklist this livery uses, when CheckDeck asks |
| `checklist/stay` | Stay with this one, when CheckDeck asks |
| `checklist/self_tick` | Turn ticking by itself on or off |
| `checklist/auto_next` | Turn going on to the next section by itself on or off |
| **Window** | |
| `window/toggle` | Show it, or hide it when it shows |
| `window/show`, `window/hide` | Show it, hide it |
| `window/pop_out` | Move the checklist out of X-Plane, or back in |

## DataRefs

All start with `checkdeck/`. "Write" ones can be set. DataRefTool lists them too.

| DataRef | Type | Holds |
| --- | --- | --- |
| `current` | int, write | The current item's number, counted from 0 through the whole file; -1 without a checklist |
| `current_text`, `current_action`, `current_panel` | text | Its three parts |
| `current_tick` | int | 0 open, 1 ticked by hand, 2 ticked by itself |
| `current_met` | int | 1 set in the aircraft, 0 not set, -1 not known, -2 it cannot check itself (a missing dataref, or a line that cannot be read) |
| `current_has_view` | int | 1 when it has an eye |
| `section` | int, write | The current section's number |
| `section_name` | text | Its name |
| `section_items`, `section_done` | int | How many items it has, and how many are ticked |
| `sections` | int | How many sections there are |
| `items`, `items_done` | int | The same for the whole flight, without the groups and the choices not picked |
| `ticks`, `met` | int array | `current_tick` and `current_met` of every item |
| `choice` | int, write | The choice picked |
| `choice_name` | text | Its name |
| `look_at` | int, write | The item being looked at, -1 for none. Write a number to look at that item, -1 to look back |
| `window_open` | int, write | 1 while the window shows |
| `window_drag` | int, write | 1 while the window follows the mouse; 2 to 5 while its lower right corner, right, bottom or left edge does |
| `window_popped_out`, `window_own_frame` | int | 1 while it is in its own window; 1 while the page draws the frame |
| `toggle` | int, write | Write an item's number to tick or untick it |
| `reset_section` | int, write | Write a section's number to reset it |
| `version` | text | CheckDeck's version. It is also at the end of Settings and in X-Plane's Log.txt |
| `name`, `file`, `note` | text | The checklist's name and file, or what is wrong |
| `livery` | text | The livery's folder; empty for the aircraft's own paint |
| `livery_offer` | text | The name of the checklist this livery uses, while CheckDeck asks whether to change to it; otherwise empty |
| `livery_info` | text | The livery, its picture and how many there are, as JSON |
| `editing` | int, write | 1 while the window has a checklist open to change it: no other one comes until then |
| `revision` | int | Goes up each time a file is read or changed |
| `edit` | text, write | A change to the checklist, as the window sends them; `src/Edit.h` lists them. Needs the key in `Output/preferences/CheckDeck.key`: X-Plane's web server lets any web page write datarefs, and this one writes a file |
| `edit_state` | text | What became of the last change, and the checklists there are for the aircraft, as JSON |
| `keyboard` | int, write | 1 while the keys you press go to the window |
| `json`, `links` | text | The checklist, and the linked items with their values now, as JSON for pages |
| `settings/self_tick` | int, write | 0 or 1 |
| `settings/look_back_seconds` | int, write | 0 to 60, 0 for never |
| `settings/text_size` | int, write | 0 small, 1 medium, 2 large |
| `settings/open_with_aircraft` | int, write | 0 or 1 |
| `settings/aircraft_folder_first` | int, write | 0 or 1 |
| `settings/own_frame` | int, write | 1, or 0 for X-Plane's window frame |
| `settings/auto_next` | int, write | 1 to go on to the next section after the last item, 0 to stay |

Settings and the window's place are kept in `Output/preferences/CheckDeck.prf`, the key and the phone's code in `CheckDeck.key` beside it. Neither the code nor the phone's address is in a dataref, and no dataref can turn the phone page on.

## Build

`bash build.sh` builds `build/CheckDeck` and runs the tests. It needs CMake, Ninja and a C++17 compiler; on Windows use MSYS2 with MinGW-w64. The parts of X-Plane's SDK it needs are in `SDK/`.

`build/checkdeck_tests my_checklist.txt` checks a checklist file without X-Plane.

The **Build** workflow on GitHub (Actions tab, run by hand) builds and tests on Windows, macOS and Linux. Give it a version and it also makes a draft release.

## What has been tried

| | |
| --- | --- |
| Windows | Used in X-Plane 12.4.5 all through development, from 1280 x 720 to 4K |
| macOS (Apple silicon) | Window, eye, ticking and editor tried. Not yet: dragging and resizing the window, checklists for liveries |
| Linux | It builds and its tests pass. Nobody has run it in X-Plane yet |
| VR | Built, but nobody has tried it with a headset yet |
| Head tracking, several monitors | Not tried |

If you fly with one of those, [please tell what works and what does not](../../issues/new/choose). A short "all fine" helps too.

## Limits

- **In VR** the view stays your own: the eye does not move it, it puts the ring round the control. The window comes along into the headset. To place a control in the editor, take the headset off.
- The window reads the checklist through X-Plane's own web server on this PC, at its usual port 8086. If that server is off or moved, the window stays empty; the commands still work.

## Made with AI

Most of CheckDeck was written with Claude (Anthropic), through Claude Code. A person decided what it does and tried it in X-Plane; tests and code checks run on every change. You are about to load it into your simulator, so you should know.

## Licence

MIT, see [LICENSE](LICENSE). X-Plane's SDK in `SDK/` is Laminar Research's, under its own licence there.
