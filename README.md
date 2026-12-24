# CheckDeck

An X-Plane 12 plugin: a checklist that shows you each control and ticks itself.

- **The eye.** Press it and the camera goes to the control and looks straight at its panel, with a ring round it. The ring is orange until the control is set, then green. Press it again to go back to where you were. In the air it goes back by itself after 5 seconds. Move the view yourself and it lets go.
- **Ticks itself.** Items linked to the aircraft tick when the switch really is set, in the section you are working on. The rest you tick by hand. If you untick one by hand, it stays unticked until the switch moves.
- **One checklist, inside X-Plane.** The plugin holds the ticks. Its own window and any key you bind to its commands show the same thing.

It does nothing on an aircraft that has no checklist file.

## Install

Copy `build/CheckDeck` into `X-Plane 12/Resources/plugins/` and restart X-Plane. Do not use a "reload plugins" command: other plugins may crash.

Open the window from **Plugins > CheckDeck**.

## Commands and datarefs

| Command | Does |
|---|---|
| `checkdeck/next` | Tick this item, go to the next |
| `checkdeck/next_and_look` | The same, and look at the next one (looks back when that one has no place) |
| `checkdeck/back` | One item back, unticked |
| `checkdeck/look` | Look at this item, or look back |
| `checkdeck/next_section`, `previous_section` | Change checklist |
| `checkdeck/window` | Show or hide the window |
| `checkdeck/restart` | Untick everything |
| `checkdeck/reload` | Read the checklist files again |

Datarefs, all under `checkdeck/`: `ticks[]` (0 open, 1 by hand, 2 by itself), `met[]` (1 set, 0 not set, -1 cannot tell), `current`, `choice` and `look_at` (writable, -1 looks back), `toggle` and `reset_section` (write only), `profile`, `note`, `revision`.

The window is the page in `com.checkdeck.efb`; `link.js` in it does the talking to the plugin.

## Checklist files

JSON files in `X-Plane 12/Output/checkdeck/`, one per aircraft, matched by `.acf` name. After a change, use `checkdeck/reload`.

```json
{
  "checkdeck": 1,
  "name": "My aircraft",
  "aircraft": ["my.acf"],
  "seat": [-0.34, 0.80, -4.65],
  "while_looking": ["sim/graphics/view/hide_yoke = 1"],
  "choices": ["ILS", "Visual"],
  "sections": [
    { "id": "power", "name": "Power up", "tip": "...",
      "items": [
        { "id": "power.0", "do": "Battery", "set": "ON", "where": "Left console",
          "at": [[-0.65, 0.16, -5.06]], "face": [0, 1, 0.1],
          "when": ["sim/cockpit2/electrical/battery_on[0] = 1"] }
      ] }
  ]
}
```

- `at`: where the control is, in metres as in `sim/graphics/view/pilots_head_x/y/z`. Several places give several rings.
- `face`: which way the panel faces (right, up, back). `[0, 1, 0.1]` is a console seen from above, `[0, 0, 1]` a panel straight ahead. Without it the camera looks from the seat. `eye` gives an exact spot instead. `ring` is the radius in metres, `fov` the zoom.
- `when`: all must be true. Use `=`, `!=`, `<`, `>`, `<=`, `>=`, with a number or another dataref on the right.
- `while_looking`: set while the eye is on and put back after, to get a yoke out of the way. The value can differ per aircraft.
- Section: `choice` shows it only for that choice, `extra` keeps it out of the flow (emergencies), `group` groups it in the list.

`python tools/find_controls.py "<aircraft folder>" out.json` lists where every clickable control is, with X-Plane running.

**Checklists made from a bought aircraft stay on your own PC.** Their text and positions come from that aircraft, so do not publish them. This folder contains none.

## Build

MSYS2 MinGW-w64 (g++, cmake, ninja), then `bash build.sh`. It also runs the tests. To check a checklist file: `build/checkdeck_tests <file.json>`.

## Limits

- Windows only so far.
- No ring in VR.
- The page talks to the plugin through X-Plane's own web server on this PC. The window looks for X-Plane's web server on its usual port, 8086.
