# Helping with CheckDeck

## Share a checklist

A checklist you made for an aircraft can come with CheckDeck, so that everybody who flies it has one.

1. **Find your file.** In the window, press the pencil, then **Checklists**: the file's name is under each checklist. Your own are in `Output/CheckDeck` or in the aircraft's folder.
2. **Look at its first lines.** They should be like this. The `aircraft:` line is needed, or CheckDeck does not know which aircraft it is for:

   ```
   checkdeck 1
   # For the <aircraft> by <maker>. In my own words. For the simulator only.
   name: Cessna 172 SP
   aircraft: Cessna_172SP.acf
   ```

3. **Send it in** as a pull request. That works in the browser, without git: open the [checklists](checklists) folder here, press **Add file > Upload files**, drop your file there and follow the green buttons. Name it after the aircraft, such as `Cessna_172SP.txt`.

No GitHub experience, or it does not work? [Open an issue](../../issues/new/choose), pick **A checklist** and drop the file into it.

**What it needs**

- **Your own words and your own measurements.** Checklists for aircraft you bought are welcome. Text, tables, pictures or files from their maker or their manual are not, and neither is somebody else's checklist unless they agreed.
- **Nothing private** in the comments, such as your name or a folder on your PC.
- **Flown at least once** with it. Say with which version of the aircraft.

Eyes and links to the aircraft are nice to have. A checklist without them is welcome too, and somebody else can add them.

By sending it in you agree that it is shared under CheckDeck's [licence](LICENSE), like everything here.

If you build CheckDeck, `build/checkdeck_tests checklists/<your file>.txt` finds mistakes. Without it, the checks on your pull request do.

## Correct a checklist

The same way, or in an issue: which aircraft, which item, what it says and what it should say.

## Say what works

[What has been tried](README.md#what-has-been-tried) lists what nobody could test yet: Linux, VR, head tracking, several monitors. An issue with **It works, or it does not** takes two minutes.

## Change the plugin

For something larger, please open an issue first. [README.md](README.md#build) says how to build, [CLAUDE.md](CLAUDE.md) where things are and what to look out for, and [.github/REVIEW.md](.github/REVIEW.md) what a change is checked for.
