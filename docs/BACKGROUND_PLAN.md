# Background image support: first-pass plan

Status: complete. All six slices are built: data, registry and persistence; rendering; undo and dirty
tracking; the inspector UI; the toggle; and the docs. The lasting rationale lives in
[DECISIONS.md](../DECISIONS.md) ("Scene backgrounds are scene-wide authored data, anchored to the
world by their top-left corner"); this file is the implementation record. It was item 1 of "Next up"
in [NOTES.md](../NOTES.md).

## Goal

A scene-wide background image that works in every scene type. It is simple on purpose: images are data
entries (no asset management yet), and the controls are image, repeat X/Y, scale, offset and smooth.

## Decisions

* **Anchoring: world-anchored.** The image sits in world space and scrolls and zooms with the camera
  in both the editor and play. Scale and offset are in world units, so the result does not depend on
  window size, and a 4000x4000 image can paint a whole level with objects lining up against the art.
* **Data: scene-wide, not a `GameObject`.** A `SceneBackground` struct held as a third member of
  `SceneState`, a sibling of `world` and `editor`. It is authored data, so it belongs in neither the
  simulation state that behaviours can touch nor the editor session state. It is saved under its own
  `background:` key by `SceneSerializer`, and is the seed of the long-term "scene settings panel" item.
  * `image_key`: empty means no background.
  * `repeat_x`, `repeat_y`: tile along that axis.
  * `scale`: uniform; 1.0 is the image's native pixels as world units. Clamped to `k_min_scale` and
    `k_max_scale`, constants in `scene_background.hpp` shared by the loader and the panel's drag
    limits. Starting values 0.05 and 16.0.
  * `offset_x`, `offset_y`: the world position of the image's **top-left corner**, the same convention
    as an object's `transform.x/y`. The default (0, 0) puts the art's corner on the world origin. With
    repeat on, the tiling is anchored so one tile's top-left sits here and tiles extend in both
    directions.
  * `smooth`: off by default (nearest filtering, matching the pixel-art sprites). On uses linear
    filtering for painted or high-resolution art.
* **Images: a separate `backgrounds` table**, same shape as `resources/sprites.cpp`, so a large image
  never appears in the object sprite picker. Two generated placeholders live in `assets/backgrounds/`:
  * a tileable 64x64 pattern;
  * a 4000x4000 image with coloured quadrants, a marked top-left corner and a centre cross so offset
    and scale are obvious (committed only if it compresses small).
* **Undo: a typed `BackgroundChange {before, after}` command payload**, not `SceneSettingsChange`
  (which needs every scene type to implement a snapshot hook). Matches the typed-commands decision.
* **Hide toggle: a session-only view option**, `SceneOptions::show_background_while_editing`. Not
  saved, not undoable. When unchecked the background is hidden while the scene is Stopped (editing)
  and shown while playing or paused. The checkbox lives in the Overlays block at the bottom of the
  left rail, next to the grid controls (easy to move into the Grid block).
* **Unknown `image_key` on load is a load error**, matching how sprites treat an unknown `sprite_key`.
  Save files are not a compatibility contract yet (see "Save compatibility decision" in DECISIONS.md).

## Out of scope for this pass

* Background colour. Outside the image you see the existing clear colour.
* Parallax / scroll factor.
* Asset management or an asset browser.
* Showing an image-load error in the UI. A failed load draws nothing, as sprites do today; the README
  item "report missing assets clearly" covers it later.

## Plan

1. **Data, registry and persistence**
   * New `src/prune/scene/scene_background.hpp` (the struct and the scale limits).
   * New `src/prune/resources/backgrounds.{hpp,cpp}` (key, path, label) with `background_resources()`
     and `find_background_resource()`.
   * Add `background` to `SceneState` as a sibling of `world` and `editor`.
   * Save and load in `scene_serializer.cpp`. The section is optional on load, and the loader
     **always assigns** `state.background`, to the default when the section is absent.
     `WorldScene::load_from_file` starts from a copy of the live state, so without that reset a file
     with no `background:` section would keep the previous scene's background. The loader validates:
     known `image_key`, finite offsets, finite scale clamped to the shared limits.
   * `load_from_node` currently assigns the whole `SceneOptions` from a default-constructed one
     (`scene_serializer.cpp:494`), so every load would reset `show_background_while_editing` (and
     already resets the debug overlays). Change it to assign only `highlight_selected`, so view
     options survive a load. A small behaviour change for the overlays too.
   * "New scene" must clear the background too. Each scene type's `reset_runtime_state()` resets
     `scene_options` by hand, so each also gets `m_state.background = {}`. Without it a new scene
     inherits the previous scene's background. Three copies of the same line, matching the existing
     pattern.
   * Generate the placeholder PNGs into `assets/backgrounds/`. The existing POST_BUILD
     `copy_directory` picks up the folder, no CMake change for assets.
   * CMake: `backgrounds.cpp` goes in `prune_runtime` (the serializer and `PruneTests` link only that
     library).
   * Tests: save/load round-trip; a scene file with no `background` section loads as "none", **with a
     background set on the scene first** so the reset is actually exercised; an unknown `image_key`
     fails to load and leaves the scene untouched; scale is clamped and non-finite numbers are
     rejected; a load leaves session view options alone (checked with a debug overlay, since
     `show_background_while_editing` arrives in slice 2); a new scene clears the background for each
     of the three scene types.
   * Built: the registry struct is `BackgroundResource` (not `Backgrounds`, as `Sprites` is), keys
     `tile-pattern` and `alignment-test`. The scene always writes the `background:` section on save,
     so the other fields persist when the image is None. The placeholder generator was a throwaway
     script and is not in the repo; `alignment-test.png` is 142 KB.

2. **Rendering**
   * Pure tile-layout function in `src/prune/scene/background_layout.{hpp,cpp}`, in `prune_runtime`.
     Inputs: image size, camera x/y/zoom, viewport size, background settings. Output: the destination
     rects of the tiles that intersect the viewport.
     * Anchored at the top-left offset. With repeat off on an axis there is a single tile on it.
     * **Cull, don't clip.** The scene renders into a viewport-sized render target and SDL clips
       overspill, so tiles keep their full, unclipped rects. Clipping would mean adjusting source
       rects too, which can shift pixels under nearest filtering.
     * Tile edges come from rounded boundaries (tile `i` runs from edge `i` to edge `i+1`) so
       fractional zoom leaves no seams, rather than rounding each tile's position and size apart as
       `world_to_screen_rect` does.
     * A tile cap stops tiny tiles at low zoom from issuing thousands of draws. When the visible tile
       count would exceed it, the layout returns no tiles. Starting value 2048, in
       `background_layout.hpp`.
   * `SceneRenderer::draw_background`, called first in `render()` before `draw_grid`.
     * Single-slot texture cache: switching images frees the old texture (a 4000x4000 RGBA texture is
       about 64 MB).
     * **The slot remembers the key even when the load failed**, with a null texture, as the sprite
       cache does. Otherwise a missing or broken file would re-run `IMG_LoadTexture` every frame.
     * `clear_cached_textures()` (also called from the destructor) frees the slot.
     * Set the scale mode from `smooth` each draw (`SDL_SetTextureScaleMode`; SDL is 2.32.10).
     * Visibility rule: draw when `image_key` is set and (the scene is not Stopped, or
       `show_background_while_editing`).
   * Add `show_background_while_editing` (default true) to `SceneOptions`; not serialized.
   * Unit tests for the layout maths: top-left anchoring on the offset, repeat on one axis and on
     both, culling of off-screen tiles, fractional zoom with no gaps or overlaps, and the tile cap.
   * Until the UI exists, check it by hand-editing a scene `.yml`: save the scene from the editor, set
     `background.image_key` (and optionally `repeat_x`, `repeat_y`, `scale`, `offset_x`, `offset_y`,
     `smooth`), then Load.
   * Built: `layout_background_tiles` takes the image size, the active `Camera`, the viewport size
     and the `SceneBackground`, and returns `SDL_Rect`s in row-major order. The visible tile range is
     exact, so a tile that only touches the viewport edge is not returned. The cap
     (`k_max_background_tiles`, 2048) applies to the tiles the viewport spans, per axis and in total,
     and the layout returns nothing when it is exceeded. Non-finite or non-positive input returns
     nothing, and screen coordinates are clamped so extreme offsets cannot overflow an `int`.
   * Built: the texture slot is also released when the image key is cleared, so choosing None frees the
     64 MB, while hiding the background through the editing toggle keeps it cached.
   * Verified with a throwaway headless program (SDL dummy video driver, software renderer, not
     committed): off while Stopped with the toggle off, on while playing and paused, and the image's
     top-left pixel lands exactly on the offset. The GPU renderer, fractional zoom on screen and Smooth
     seams are still for the click-through.

3. **Undo and dirty tracking**
   * `BackgroundChange` payload and `make_background_change` in `editor_command.{hpp,cpp}`; handle it in
     `affected_ids` (no ids; note the `static_assert` there) and the payload visitor in
     `apply_object_payload` (no-op for the authored store); apply it in
     `WorldScene::apply_editor_command`.
   * `apply_editor_command` only runs on undo and redo. On the first edit the UI mutates the live
     struct and then calls `record_editor_command`, so tests do the same: mutate through the scene
     context, then record.
   * Tests in `tests/authoring_contract_tests.cpp`: change, undo, redo, dirty state, save, load.
   * Built: `BackgroundChange` is a typed payload with `make_background_change`, marked dirty like
     object commands (unlike `ViewportChange`). It touches no object ids, so `affected_ids` returns
     nothing and the command history UI shows it as a command with no affected objects. The
     authored store ignores it, because the background lives on `SceneState` and is never changed
     while running. Tests also cover undo and redo interleaved with object commands, undo refused
     while running, and the background surviving play, stop and reset. The new-scene test from
     slice 1 still covers clearing.

4. **Inspector UI**
   * Add `SceneBackground*` to `WorldSceneContext` and `ConstWorldSceneContext`.
   * New `src/prune/tooling/background_panel.{hpp,cpp}` in `prune_editor`: a "Background" section with
     the image combo (None plus the table), Repeat X, Repeat Y, Scale, Offset X/Y and Smooth.
   * The Scene tab body is `scene_editor.draw_scene_tools(scene)`, which is per scene type, so
     `Ui::draw_inspector` draws the Background section above that call. That is what makes it appear
     for every scene type.
   * Disabled unless the scene is Stopped, consistent with undo and redo, which are already gated on
     that.
   * Drag fields (Scale, Offset X/Y): one drag or edit produces one command, using the existing
     `EditTracker<T>`. Discrete controls (the image combo, Repeat X/Y, Smooth) have no drag, so they
     commit a command immediately on change.
   * Built: `BackgroundPanel` in `tooling/background_panel.{hpp,cpp}`, owned by `Ui` and drawn at the
     top of the Scene tab, above the scene's own tools. One shared tracker serves all three drag
     fields, as the settings tracker does. Details:
     * Scale uses `ImGuiSliderFlags_AlwaysClamp` against the shared scale limits, so typed values are
       clamped too. Offsets are unbounded, but a non-finite typed value (for example `1e999`) is
       reverted, because a saved `.inf` would make the scene file fail to load.
     * Everything is disabled unless the scene is Stopped, and everything except the image combo is
       disabled while the image is None.
     * An edit that is abandoned (the field disappears mid-drag) is committed on mouse release, as the
       settings tracker does.
     * Registry labels shortened to "Tile pattern" and "Alignment test"; the inspector is only
       320 to 380 px wide, so the combo's value column is about 150 px.
     * First placement: picking an image changes only the key, so its top-left corner sits on the
       offset, which defaults to the world origin. Chosen over placing it at the editor view's
       top-left because the three starter scenes are all framed around the origin and it adds no
       extra state or surprising fractional offsets. Easy to change if the click-through disagrees.
   * Tests: the scene context exposes the live background (a new authoring test). The panel itself
     was checked with a throwaway headless ImGui program (not committed) that feeds mouse events:
     image choice, checkboxes, whole drags recording exactly one command holding the pre-drag value,
     clamping at both ends, undo of a drag, no change while running or with no image, and
     click-without-editing a field then using another control not leaving a stale command.

5. **Toggle**
   * Checkbox bound to `show_background_while_editing` in the Overlays block in `ui.cpp`. The rail's
     bottom block height is hard-coded as `* 3.0f` for Overlays (`ui.cpp:326`) and becomes `* 4.0f`.
   * Built: labelled "Image", first in the Overlays block (nearest the grid controls), with the
     tooltip "Background image while editing". Measured with the real font and theme, the rail leaves
     73 px for a label: "Image" is 35 px and "Background" would be 70 px, so the longer label fits
     with about 3 px to spare on this Mac. "Image" was kept for margin on other platforms and DPI
     settings; changing it is a one-word edit.
   * Verified with a throwaway headless program that runs the real `Ui` at the 1280x720 minimum window
     size (not committed): the four overlay checkboxes sit inside the rail with nothing overlapping
     the grid block, clicking Image toggles only the background flag, Bounds still toggles only its own
     overlay, and the tooltip shows.

6. **Docs**
   * DECISIONS.md entry: scene-wide authored data rather than a `GameObject`, world-anchored with a
     top-left anchor matching object positions, typed command.
   * Update NOTES.md "Next up" and the README note on scene-wide configuration.
   * Built: the DECISIONS.md entry sits after the rotation entry under "Tooling decisions", and the
     typed-payloads entry now lists `BackgroundChange`. NOTES.md drops background image from "Next up"
     and "Medium term", adds a "Background extras" item (colour, parallax, load-failure reporting) and
     reframes the long-term scene settings panel around colour and music. The README gains a "Where
     we are now" bullet and splits the "scene-wide configuration" checklist item into a ticked
     background image and an open one for colour and music.
   * `tests/CMakeLists.txt` gains the layout test file (step 2); `CMakeLists.txt` gains the new
     sources: `backgrounds.cpp` and `background_layout.cpp` in `prune_runtime`, `background_panel.cpp`
     in `prune_editor`.

## Risks and open points

* **Faint seams with Smooth + repeat.** SDL2 draws each tile as a separate copy, so linear filtering can
  show faint seams between tiles. Nearest (the default) is unaffected. Check on the click-through.
* **Large images and extreme zoom.** A GPU texture limit or a failed load draws nothing, silently.
  Unclipped tile rects get large at high scale and zoom (4000 px x scale 4 x zoom 3 is 48,000 px), which
  should be fine for SDL but is worth checking by hand. The first draw of a 4000x4000 PNG decodes
  synchronously, so expect one hitch when it is picked.
* **First placement.** A freshly picked image puts its top-left corner on the world origin, exactly
  where an object at (0, 0) would sit, so it is off-screen only if the scene is framed away from the
  origin. Slice 4 kept this; the alternative is placing the corner at the editor view's top-left.
* **Asset copy is POST_BUILD.** `assets/` is copied when `Prune` relinks, so replacing a placeholder
  PNG by hand without touching code leaves the old copy in the build folder.
* **Building and testing on this Mac.** The notes' build recipe is for Windows, and `cmake` and `ninja`
  are not on PATH here. `cmake-build-debug` was never configured against vcpkg (`SDL2_DIR-NOTFOUND`),
  so it cannot build as it stands. The likelier route is the `mac-debug-local` preset (it sets
  `VCPKG_ROOT=/Users/dean/vcpkg`, and `out/build` already holds vcpkg-installed SDL 2.32.10) with
  CLion's bundled cmake and ninja (`~/Applications/CLion.app/Contents/bin/`) on PATH. Confirmed in
  slice 1: `cmake --build out/build/mac-debug-local` builds `Prune` and `PruneTests` with
  `VCPKG_ROOT=/Users/dean/vcpkg` set, and `out/build/mac-debug-local/tests/PruneTests` runs the suite.
* **UI verification.** The interactive paths (panel, toggle, camera behaviour) are tested by hand in
  the editor; unit tests cover persistence, command history and the tile maths.
