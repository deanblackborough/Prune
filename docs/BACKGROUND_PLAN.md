# Background image support: first-pass plan

Status: planned, not started. This is item 1 of "Next up" in [NOTES.md](../NOTES.md).

## Goal

A scene-wide background image that works in every scene type. It is simple on purpose: images are data
entries (no asset management yet), and the controls are image, repeat X/Y, scale, offset and smooth.

## Decisions

* **Anchoring: world-anchored.** The image sits in world space and scrolls and zooms with the camera
  in both the editor and play. Scale and offset are in world units, so the result does not depend on
  window size, and a 4000x4000 image can paint a whole level with objects lining up against the art.
* **Data: scene-wide, not a `GameObject`.** A `SceneBackground` struct held on `SceneState` and saved
  under its own `background:` key by `SceneSerializer`. It is the seed of the long-term "scene settings
  panel" item.
  * `image_key`: empty means no background.
  * `repeat_x`, `repeat_y`: tile along that axis.
  * `scale`: uniform; 1.0 is the image's native pixels as world units.
  * `offset_x`, `offset_y`: the world position of the image's **centre**. With repeat on, the tiling is
    anchored so one tile is centred here.
  * `smooth`: off by default (nearest filtering, matching the pixel-art sprites). On uses linear
    filtering for painted or high-resolution art.
* **Images: a separate `backgrounds` table**, same shape as `resources/sprites.cpp`, so a large image
  never appears in the object sprite picker. Two generated placeholders live in `assets/backgrounds/`:
  * a tileable 64x64 pattern;
  * a 4000x4000 image with a centre cross and coloured quadrants so offset and scale are obvious
    (committed only if it compresses small).
* **Undo: a typed `BackgroundChange {before, after}` command payload**, not `SceneSettingsChange`
  (which needs every scene type to implement a snapshot hook). Matches the typed-commands decision.
* **Hide toggle: a session-only view option**, `SceneOptions::show_background_while_editing`. Not
  saved, not undoable. When unchecked the background is hidden while the scene is Stopped (editing)
  and shown while playing or paused. The checkbox lives in the Overlays block at the bottom of the
  left rail, next to the grid controls (easy to move into the Grid block).

## Out of scope for this pass

* Background colour. Outside the image you see the existing clear colour.
* Parallax / scroll factor.
* Asset management or an asset browser.
* Showing an image-load error in the UI. A failed load draws nothing, as sprites do today; the README
  item "report missing assets clearly" covers it later.

## Plan

1. **Data, registry and persistence**
   * New `src/prune/scene/scene_background.hpp`.
   * New `src/prune/resources/backgrounds.{hpp,cpp}` (key, path, label) with `background_resources()`
     and `find_background_resource()`.
   * Add `background` to `SceneState`.
   * Save and load in `scene_serializer.cpp`. The section is optional on load. The loader validates:
     finite offsets, scale finite and clamped to a sane range.
   * Generate the placeholder PNGs into `assets/backgrounds/`; add the new sources to `CMakeLists.txt`
     (explicit source lists).
   * Tests: save/load round-trip, and a scene file with no `background` section loads as "none".

2. **Rendering**
   * Pure tile-layout function in `src/prune/scene/background_layout.{hpp,cpp}`. Inputs: image size,
     camera x/y/zoom, viewport size, background settings. Output: the tiles to draw, clipped to the
     viewport. Tile edges come from rounded boundaries so fractional zoom leaves no seams. A tile cap
     stops tiny tiles at low zoom from issuing thousands of draws.
   * `SceneRenderer::draw_background`, called first in `render()` before `draw_grid`.
     * Single-slot texture cache: switching images frees the old texture (a 4000x4000 RGBA texture is
       about 64 MB).
     * Set the scale mode from `smooth` each draw.
     * Visibility rule: draw when `image_key` is set and (the scene is not Stopped, or
       `show_background_while_editing`).
   * Add `show_background_while_editing` (default true) to `SceneOptions`; not serialized.
   * Unit tests for the layout maths: centring on the offset, repeat on one axis and on both,
     fractional zoom with no gaps, and the tile cap.
   * Until the UI exists, check it by hand-editing a scene `.yml`.

3. **Undo and dirty tracking**
   * `BackgroundChange` payload and `make_background_change` in `editor_command.{hpp,cpp}`; handle it in
     `affected_ids` and the payload visitor (no-op for the authored store); apply it in
     `WorldScene::apply_editor_command`.
   * Tests in `tests/authoring_contract_tests.cpp`: change, undo, redo, dirty state, save, load.

4. **Inspector UI**
   * Add `SceneBackground*` to `WorldSceneContext` and `ConstWorldSceneContext`.
   * New `src/prune/tooling/background_panel.{hpp,cpp}`: a "Background" section drawn by `Ui` in the
     Scene tab for all scene types. Controls: image combo (None plus the table), Repeat X, Repeat Y,
     Scale, Offset X/Y, Smooth.
   * Disabled unless the scene is Stopped. One drag or edit produces one command, using the existing
     `EditTracker<T>`.

5. **Toggle**
   * Checkbox bound to `show_background_while_editing` in the Overlays block in `ui.cpp`. The rail's
     bottom block height is hard-coded as `* 3.0f` for Overlays and becomes `* 4.0f`.

6. **Docs**
   * DECISIONS.md entry: scene-wide authored data rather than a `GameObject`, world-anchored, typed
     command.
   * Update NOTES.md "Next up" and the README note on scene-wide configuration.

## Risks and open points

* **Faint seams with Smooth + repeat.** SDL2 draws each tile as a separate copy, so linear filtering can
  show faint seams between tiles. Nearest (the default) is unaffected. Check on the click-through.
* **Large images.** A GPU texture limit or a failed load draws nothing, silently.
* **First placement.** A freshly picked image centres on the world origin, so it may be off-screen if
  the scene is framed elsewhere. The alternative is centring on the editor view centre; decide when
  building slice 4.
* **Building and testing on this Mac.** The notes' build recipe is for Windows, and `cmake` and `ninja`
  are not on PATH here. `cmake-build-debug` was configured with CLion's bundled cmake and ninja
  (`~/Applications/CLion.app/Contents/bin/`); building with those is untried. Confirm in slice 1.
* **UI verification.** The interactive paths (panel, toggle, camera behaviour) are tested by hand in
  the editor; unit tests cover persistence, command history and the tile maths.
