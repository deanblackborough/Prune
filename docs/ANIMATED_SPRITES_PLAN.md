# Animated sprites: first-pass plan

Status: agreed in review. All five slices are built, except that the pack's `License.txt` still has to be copied beside the sheet (see "The licence" below).

## Goal

Define a sprite sheet once, as part of the scene. Define named sprites on it as ranges of cells. An
object chooses "Sprite Sheet" as its render type, picks a sheet and one of its sprites, and sets how fast
it plays, whether it loops and whether it is flipped. The platformer mirrors the player when running
left and can swap sprites by state.

The first sheet is `assets/sprite-sheets/monochrome_tilemap_transparent.png`: 339 x 339, 20 x 20 cells
with a 1 px gap, which makes each cell 16 x 16. Nearest-neighbour scaling is already the SDL default,
and the gap means neighbouring cells cannot bleed into a frame.

## Decisions

* **Definitions belong to the scene and are saved in a new section of the scene file**, as a
  `sprite_sheets:` list beside `background:`. They are edited through one command with before and after
  snapshots (like `BackgroundChange`), so dirty state, undo, redo and the Stopped gate work with no new
  machinery. A later asset library can take over where they are stored without changing what they are.
* **A sprite sheet** has a name, an image, the image's width and height in pixels, the number of cells
  across and down, and the gap between cells. The cell size is derived: `(width - gap * (cells - 1)) /
  cells`. The panel shows it, and a sheet whose cells do not come out whole is flagged as invalid.
* **A sprite belongs to its sheet.** It has a name and a start and finish cell as row and column, in
  reading order (left to right, then down), inclusive: 1:1 to 1:4 is the first four cells of the first
  row, and a range that runs past the end of a row continues on the next. Start equal to finish is a
  single cell. Rows and columns are counted from 1 everywhere, in the panel and in the file, and one
  function turns them into cell indices. Names are unique within the scene (sheets) or the sheet
  (sprites).
* **Cells are picked on the sheet, not typed.** The panel draws the sheet's image with the cell grid
  over it, built from the sheet's own width, height, cell counts and gap, so the grid shows live
  whether the definition lines up with the picture. Hovering a cell shows its row and column. To define
  a sprite, press on a cell, drag to another and release, or click one cell and shift-click another; a
  single click is a single cell. The picked range is shown highlighted in reading order, so a range that
  wraps onto the next row is visible as it is made, with the frame number on each cell. The start and
  finish fields stay beside it, showing the result and allowing an exact edit. Each pick is one undo
  step.
* **The preview texture belongs to the panel.** Dear ImGui's SDL renderer backend takes an `SDL_Texture*`
  as its texture id, and the editor already draws the scene that way, so the panel loads the sheet's image
  itself with the renderer `Ui::build` already receives. That avoids reaching into `SceneRenderer`. It
  loads the same small PNG a second time, which is not worth sharing.
* **Cell geometry is one pure module** (`sprite_sheet_layout`, beside `background_layout`): a cell's
  rectangle from the definition, and the cell under a point. The renderer and the panel both use it, so
  what is drawn and what is picked cannot drift apart, and it is unit tested.
* **A new render type, `Sprite Sheet`,** next to Rectangle, Sprite and Text, with its own visual block:
  the sheet, the sprite, frames per second, loop and `flip_x`. Only the active type's block is saved,
  as with text. The existing `Sprite` type and the built-in whole-image sprites are untouched.
* **Playback is the object's choice.** Speed and looping are on the object, not the sprite. A
  one-frame sprite ignores speed. A sprite that does not loop holds its last frame.
* **Playback state is runtime state.** `ObjectRuntimeState` gains `frame` and `frame_elapsed`, which the
  authored store strips. `WorldScene::update` advances every sprite-sheet object after the scene's own
  update, so Pause freezes it and Stop and Reset restart it. The stepping is a free function
  (`advance_animation`) so it is testable without a scene. Stopped shows frame 0.
* **Mirroring is runtime state.** `ObjectRuntimeState` also gets `flip_x`, which the platformer sets from
  `facing`. Drawing XORs it with the authored `flip_x` for both the Sprite and Sprite Sheet types, so
  the player mirrors even with a still sprite, and the authored value is never touched.
* **Broken references draw the existing missing-sprite fallback** instead of crashing: an object that
  names a sheet or sprite that does not exist, or a sprite whose cells fall outside its sheet.
* **Textures are cached by image path**, so every sprite on one sheet shares a texture and draws with a
  source rectangle, which comes from a pure function so it is testable.

## Plan

Slices 0 and 1 give visible animation with sheets written by hand in the scene file. The panel is slice
2, because it is the largest piece and is interface over a data model that is already settled.

0. **Definitions and drawing.** The sheet and sprite types, the scene's list of sheets, the scene file
   section (saves, loads, clears with a new scene, and clamps or rejects bad values like the text
   fields do), the new render type and its saved block, the pure cell-to-rectangle function, texture
   caching by path, and drawing frame 0. The inspector gets the render type, and a sheet and sprite
   pick when it is chosen.
   * Done means: a hand-written sheet and one-cell sprite draw only that cell; a range reads in reading
     order across a row break; a bad sheet, bad range or missing reference falls back; the whole thing
     round-trips through save and load; and the existing sprites are unchanged.
1. **Playback.** `frame`, `frame_elapsed` and `flip_x` on the runtime state, `advance_animation`
   (stepping, looping, holding the last frame, a large `dt` catching up), the advance loop in
   `WorldScene`, and speed and loop in the inspector.
   * Done means: unit tests for each of those, and a scene test that Pause freezes a frame and Stop and
     Reset return to frame 0.
2. **The Sprite Sheets panel.** A third tab in the right sidebar. Add and delete sheets, set the image,
   size, cells and gap, and define sprites underneath by name. The sheet is shown with its grid and
   cells are picked on it as described above, with a zoom control and a scroll area for a large sheet.
   Undo and redo, Stopped only. Deleting a sheet or sprite that an object uses is refused, with the
   objects named. Built in this order so each step can be looked at: the preview and grid, then hover,
   then picking and the undo step, then add and delete.
   * Done means: tests for the layout module (a cell's rectangle, the cell under a point including the
     gap and points outside the sheet), for the command (apply, undo, redo, dirty) and for validation,
     and a click-through by hand for the drawing and the picking, which unit tests cannot cover.
3. **Platformer.** The player's `flip_x` from `facing`. Four state slots in `PlatformerSettings` (idle,
   run, jump, fall), each a sheet, a sprite, a speed and a loop flag, saved with the platformer's
   settings and edited in its scene tab. An empty slot uses the player object's own visual. A pure
   `platformer_state(grounded, velocity)` picks the slot, and the behaviour writes the choice into
   runtime state. A new platformer scene seeds the sheet and sprites and uses them. The panel's
   refusal to delete a sheet or sprite that is in use also counts the platformer's slots:
   `Scene::sprite_sheet_users` asks the scene, and the platformer adds its slots to the objects.
   * Done means: a test per state choice, a test that the authored sprite and `flip_x` are unchanged
     after the player has run left, and a click-through by hand.
4. **Docs.** A decision in DECISIONS.md, NOTES.md updated, and the credit for the sheet.

## Out of scope

Renaming a sheet or sprite (objects refer to them by name, so delete and recreate instead), sharing
sheets between scenes, importing an image from outside `assets/sprite-sheets/`, rectangular cell ranges,
a margin around the sheet, per-sprite default speeds, animation events (they come with authored events),
and several sprites on one object at once.

## Open points

* **Picking in a narrow sidebar.** The Kenney sheet is 339 px wide with 16 px cells, which is small to
  click at 1x in a sidebar. The zoom control and scroll area are there for that. If it still feels
  cramped, a floating window or the bottom drawer from the layout decision is the next step, and
  nothing in the picking depends on where the panel is drawn.
* **A live preview of the picked sprite playing** in the panel would be cheap once playback exists, and
  useful for choosing a speed, but it is not in this plan unless you want it.
* **Width and height.** I would fill them from the image when it is chosen and still let you edit them,
  so you only type them for a sheet whose image has extra padding.
* **The image list** is the PNG files found in `assets/sprite-sheets/`, so a new sheet needs no code
  change. The build copies that folder, so a new file appears after the next build.
* **Which cells are which animation.** Rows 12 to 15 of the Kenney sheet look like four characters, with
  six frames across and a different seventh pose. I cannot tell from the picture whether those are a
  walk cycle, so the seeded platformer sprites in slice 3 are a guess (row 13 in the 1-based panel:
  idle is the first cell, run is the first four, jump and fall are the fifth and sixth) and are yours to
  correct in the panel.
* **Existing saves.** A scene that uses the `Sprite` type keeps working unchanged. Only new objects, or
  ones you switch to Sprite Sheet, animate.
* **The licence.** Kenney's 1-bit pack is CC0, so no credit is required, but the fonts sit beside their
  licences and the pack's `License.txt` should sit beside the sheet. That file comes from the pack you
  downloaded, so it is yours to copy in.
