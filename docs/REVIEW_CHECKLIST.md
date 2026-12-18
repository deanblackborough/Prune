# Review checklist

Work through this at the end of each slice, before calling it done and before opening the PR.

It comes from what review found on the animated sprites work. Most findings were not random: they were the same few mistakes repeated. The aim is to catch those mistakes while writing the code, not to reach zero review comments.

## Dear ImGui

- Drawing code never changes authored data. Write a value back only when the control reports an edit, so opening or selecting something cannot create a change with no undo entry.
- Widget IDs come from an index or an object id, never from a name. `##` and `###` inside a name change the label and the ID.
- Text the author typed, such as names and keys, is drawn with `tooling/imgui/literal`, including combo previews. A plain label hides everything after `##`.
- Read a value after the widget that edits it, then use that one value for validation, button state and the action.
- Anything that touches the disk, such as listing a folder or loading an image, runs when the author asks for it. It does not run every frame. An explicit action reads fresh and does not trust a cached result, and a remembered failure does not survive a retry.
- Work per frame is bounded by what is visible, not by the largest value the limits allow.

## Data and limits

For each new authored field or reference, try:

- Empty, the longest allowed, control characters, `##`, `###` and names that differ only in case
- A reference to something missing, or a value outside the current grid or range
- The largest value the limits allow, such as a 256 by 256 grid
- A value the loader accepts: the editor should show it and let the author repair it, not rewrite it
- A warning that matches what the renderer does. Checking that names exist is not the same as checking that a cell can be drawn

Put the rules in a function that a test can call. Drawing code cannot be unit tested, so the less logic it holds the better.

## Errors and results

- A function that can fail says so in its result, such as a `bool`, an `optional` or an error code, and is `[[nodiscard]]`. A `void` that removes or lists is a warning sign.
- An unreadable folder, an empty folder and a missing file are different outcomes. The author sees which one it is.
- Code that takes the first item asks what happens when the first item is the broken one.

## Files, build and platforms

- A new file under `assets/` reaches the build folder on a build that does not relink.
- Windows and macOS ignore case in file names and Linux does not. Names are stored and matched exactly as written.
- File names come from the folder listing, not from typing.

## Before calling it done

- Run the build, the tests and the format check.
- Add a test for each rule about data.
- Say which UI changes were seen on screen and which were not. Manual click-through stays with the author.
- Run `/code-review` on the diff.
- Fix what breaks real use. Put the rest in [NOTES.md](../NOTES.md) and move on.
- Keep slices small. A large diff always collects more review comments than a small one.
