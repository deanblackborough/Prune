# Text rendering: first-pass plan

Status: agreed in review. All six slices (0 to 5) are built. The lasting rationale is in
[DECISIONS.md](../DECISIONS.md), and this file is the implementation record, as
[BACKGROUND_PLAN.md](BACKGROUND_PLAN.md) is for the background image.

## Goal

Text an author can place in any scene type: type a string, pick a size and colour, drag it into
position, and see it in the editor and in play. It is simple on purpose: one kind of text object,
world-space, single-line, static content, left-aligned.

This pass does not give the platformer its "Coins: 3" counter. The screen-anchored half comes last, in
slice 5; content driven by runtime state is deliberately later (see "Out of scope" and "Where the coin
counter fits").

## Decisions

* **Backend: SDL2_ttf** (vcpkg port `sdl2-ttf`, Ubuntu package `libsdl2-ttf-dev`). Real TrueType gives
  any size, anti-aliasing and full Latin coverage, and it is the same family as SDL2 and SDL2_image.
  * Not a bitmap font: it would add no dependency and match the pixel-art sprites, but every size and
    glyph has to be drawn by hand, which is the wrong trade for kids typing whatever they like.
  * Not Dear ImGui's font renderer: ImGui draws through its own draw lists over the whole window, not
    into the scene's render target, so it cannot sit between world objects in z order or scroll and
    zoom with the camera.
  * Not MSDF (multi-channel signed distance field) glyph atlases. They scale crisply with no
    re-rasterising and make outlines and glows cheap, but they are drawn by a fragment shader, and
    SDL2's 2D renderer cannot run custom shaders. Doing it properly means leaving `SDL_Renderer` for text
    (raw OpenGL, or a move to SDL3's GPU rendering), an offline atlas generator, and our own layout and
    kerning. Revisit if Prune moves to a shader-capable renderer. The `TextVisual` fields (string, font
    key, size, colour) are the same either way, so saved scenes would not change.
* **Representation: a new `RenderType::Text`** with a `TextVisual` in `RenderData`, a third sibling to
  `RectangleVisual` and `SpriteVisual`. Selection, move, scale, rotate, z-index, outliner, clone,
  delete, save/load and undo all work for free. Undo needs no new command payload, because
  `ObjectChange` snapshots the whole `GameObject`.
  * `TextVisual`: `text`, `font_key`, `size_px` (world units, so it scales with the camera like any
    object; screen pixels once an object is camera-anchored in slice 5), `color[3]`.
  * The string is authored data. When runtime-driven text arrives, the live string is runtime state and
    belongs to the "authored vs. runtime field ownership" step in NOTES.md, not to this pass.
* **Concept: one shared `scene.text`**, defined in `object_concept.hpp` beside `scene.object`, rather
  than a concept per scene type. Text means the same thing everywhere: non-solid by default, no behaviour (empty
  `runtime.behaviour`). The platformer's and shooter's `describe_object` check it first, so the inspector
  says "Text" instead of "No Platformer concept is assigned". Artillery has no generic-object entry in its
  concepts, so its unknown-object path already ends in `object_concepts::fallback_for`, which now knows
  about text.
* **The object's size is the text box, and the font size is separate.** `size.width/height` stay the
  authored box in world units, so picking, the selection outline, the scale tool and the rotation pivot
  all work unchanged. `size_px` is the font size, set in the Text section of the inspector; the scale tool
  changes the box only. Text is a single line, top-left aligned, and cropped at the box edge, so what you
  see is what you can pick. A string longer than the box is cut off until the box is widened.
  * Rejected for now: wrapping at the box width, and an auto-sized box (with or without a "Fit to text"
    button). Auto-size makes `size` derived data that has to be kept in sync on every edit and on load;
    wrapping brings reflow questions at different zooms. Either can be added later without changing the
    saved fields.
* **Rasterise at screen size, not world size.** The platformer's game camera runs at zoom 3, and a 16 px
  glyph texture scaled 3x is blocky with nearest filtering and blurry with linear. So the font is opened
  at `round(size_px * zoom)` px and the result drawn 1:1.
  * Glyphs are rendered white and tinted with `SDL_SetTextureColorMod`, as rectangles are, so changing
    the colour never re-rasterises.
  * The cache is keyed by font key, raster size and string. At the end of each `render()`
    everything not used that frame is destroyed, so the cache stays bounded by the text visible right
    now and a zoom change frees the previous zoom's textures without any extra bookkeeping.
* **Fonts: a `fonts` table**, same shape as `resources/backgrounds.cpp` (key, path, label), so adding a
  font is data. Two entries to start: `game` ("Game", the default) and `debug` ("Debug"). Their files
  are already in `assets/fonts`: `IrishGrover-Regular.ttf`, and `JetBrainsMonoNL-Regular.ttf`, which
  Dear ImGui loads too. An unknown `font_key` on load is a load error, matching sprites and
  backgrounds, and the inspector's Font combo is always shown.
  * Game font: Irish Grover, a playful display face. It is a smooth outline font rather than a pixel
    font, which suits this scheme because the raster size is `size_px * zoom` and pixel fonts look
    uneven at sizes that are not a multiple of their native size. The file is a single static Regular
    style, so there are no variable-font axes to worry about.
  * Coverage: Irish Grover has all of Basic Latin and Latin-1, so English and accented Western European
    text work, plus a few Latin Extended-A letters and the euro sign. It has no Greek or Cyrillic;
    JetBrains Mono covers most of Latin Extended-A and a good part of both.
* **Rotation** uses `SDL_RenderCopyEx` with an explicit centre at the box centre, so text turns with its
  box exactly as `GameObject::bounds()` assumes.
* **Camera anchor, last.** Slice 5 adds `RenderData::anchor` (`world` or `camera`). A camera-anchored
  object is positioned in pixels from the top-left of the view and ignores camera pan and zoom, which
  is what a HUD label needs. The numbers are typed in the inspector; clicking and dragging them on the
  canvas is not supported. It is offered only for generic objects such as text, because the scenes'
  concepts (platform, hazard, wall) are driven by world-space behaviour. Slices 0 to 4 do not depend
  on it.
* **Defaults and limits.** A new text object is a 96x24 box reading "Text", size 16, white, z-index 20
  (above the platformer player's 10). Constants live in `core/defaults.hpp` next to the object size
  limits so the loader and the inspector share them. Starting values: `k_min_text_size` 4,
  `k_max_text_size` 128, `k_max_text_length` 512 bytes.
* **Size caps rise.** `k_max_object_size` goes from 256 to 512 for every object, and text boxes get their
  own `k_max_text_box_size` of 1024, because a single line with no wrapping runs out of room quickly
  (about 26 characters of the debug font at size 16 in 256). The cap is looked up per object through a
  `max_object_size(const GameObject&)` helper in `game_object.hpp`, so the inspector's Width and Height
  sliders and the scale tool clamp text to 1024 and everything else to 512. The grid size limit in
  `grid_options.hpp` is built from `k_max_object_size` too, so it rises to 512 with it.
* **No new command payload, no new editor state.** Text edits are `ObjectChange`; creation is the
  existing `ObjectCreate` via the Add menu.

## Out of scope for this pass

* Clicking, dragging, scaling and rotating camera-anchored objects on the canvas (slice 5 edits them in
  the inspector), and corner anchors, so that something can sit against the right or bottom edge.
* Content driven by runtime state ("Coins: 3").
* Wrapping, multiple lines, and auto-sizing the box (including a "Fit to text" button). The box is set by
  hand.
* Alignment (centre, right), outline or shadow. Legibility over a background image is the
  likely first complaint, and SDL_ttf's outline support makes it a cheap follow-up.
* Alpha on the text colour.
* Editing text on the canvas (double-click to type). Editing is in the inspector.
* Emoji, fallback fonts, right-to-left and complex shaping. Glyphs the font lacks draw as its missing
  glyph box.
* Showing a font-load error in the UI. A failed load draws nothing, as sprites and backgrounds do today;
  the README item "report missing assets clearly" covers it later.

## Plan

0. **Dependency spike**
   * `vcpkg.json` gains `sdl2-ttf`. `CMakeLists.txt` gains `find_package(SDL2_ttf REQUIRED CONFIG)` and
     links `SDL2_ttf::SDL2_ttf` (or `-static`) into `prune_runtime` with the same `$<IF:...>` pattern as
     SDL2_image.
   * `build.yml` and `sanitize.yml` add `libsdl2-ttf-dev` to their apt lines. The Windows legs take the
     dependency from the vcpkg manifest.
   * `TTF_Init()` after `IMG_Init` in `App::init_sdl`, `TTF_Quit()` first in `App::shutdown_sdl`. A failed
     `TTF_Init` unwinds as image init does (quit what was started, then throw).
   * Done means: the Windows, Linux (GCC and Clang) and both sanitizer legs build and pass with the
     library linked, and on the Mac the app starts and `TTF_OpenFont` succeeds on both bundled fonts
     (`IrishGrover-Regular.ttf` and `JetBrainsMonoNL-Regular.ttf`). Worth landing on its own: it is the part that can fail
     for reasons unrelated to the feature (the pinned vcpkg baseline, the port's default features, CI
     time).
   * Built: the port exists at the pinned baseline `cb2981c` as SDL_ttf 2.24.0 and pulls in only FreeType
     (with zlib, libpng, bzip2 and brotli). HarfBuzz is an optional feature that is off by default, so no
     `default-features` change was needed. Ubuntu 24.04's `libsdl2-ttf-dev` is the older 2.22.0 and ships
     `sdl2_ttf-config.cmake`, so the same `find_package` and link line should work on both; the SDL_ttf
     calls this plan uses exist in both versions.
   * Built: a failed `TTF_Init` unwinds with `IMG_Quit` and `SDL_Quit` before throwing, and `TTF_Quit`
     runs first in `shutdown_sdl`.
   * Verified on the Mac: the `mac-debug-local` preset configures and builds `Prune` and `PruneTests`,
     and the suite passes (73 test cases). A throwaway program (not committed), linked against the vcpkg
     SDL_ttf, opened both bundled fonts at sizes 8, 16 and 48 and rendered a string with each. The app
     starts under the dummy video driver with the software renderer and exits cleanly on SIGTERM. CI is
     green on every leg: Windows MSVC, Linux GCC and Clang, and both sanitizer jobs.

1. **Data, font registry and persistence**
   * `game_object.hpp`: `RenderType::Text`, `TextVisual`, `RenderData::text` and `max_object_size()`.
   * `core/defaults.hpp`: the text limits, the raised `k_max_object_size`, `k_max_text_box_size` and the
     default font key.
   * New `src/prune/resources/fonts.{hpp,cpp}` with `FontResource`, `font_resources()` and
     `find_font_resource()`, holding the `game` and `debug` entries. `fonts.cpp` goes in
     `prune_runtime`.
   * `object_concept.hpp`: `scene_text` and an `is_text` check, which `fallback_for` also uses. The
     platformer's and shooter's `describe_object` consult it first; artillery needs nothing, below.
   * New `src/prune/scene/text_factory.{hpp,cpp}`: `create_text()` builds the default object. Shared
     rather than per scene, named to match the existing `*_factory` files. `WorldScene` gains a
     protected `add_text_at_view_center()` that places it with `first_free_view_center_spawn_position`,
     selects it and names it "Text N", like the platform and hazard helpers.
   * `scene_serializer.cpp`: `render.type: text` and a `render.text` block with `text`, `font_key`,
     `size_px` and `colour` (the key is spelled `colour`, as the rectangle block has it). The loader
     validates: known `font_key`, `size_px` clamped to the shared limits, `colour` a 3-item sequence
     of finite numbers clamped to 0..1, text no longer than `k_max_text_length` and free of control
     characters, since it is a single line. An empty string is allowed.
   * Tests (`authoring_contract_tests.cpp`): save/load round-trip including non-ASCII text; an unknown
     `font_key` fails to load and leaves the scene untouched; size clamped; `max_object_size` giving 1024
     for text and 512 for other objects; an over-long string, a string containing a newline and a bad
     colour rejected; clone copies the visual; an edit, undo and redo, with the usual pattern of mutating
     through the scene and then recording the command; and a text object surviving Play, Stop and Reset
     and a save/load in each of the three scene types.
   * Built: everything above, with these details.
     * Artillery's `describe_object` needed no explicit check. It has no generic-object kind, so anything
       that is not a tank, terrain line or projectile already goes through `object_concepts::fallback_for`,
       which now returns `scene_text` for a text object. The platformer and shooter needed the explicit
       check because their generic kind returns `scene_object`. The templated concept test covers all three
       scene types, artillery included.
     * `add_text_at_view_center()` is on `WorldScene` as planned, but nothing calls it until slice 3 adds
       the Add menu entries. The tests reach it through the test scene's own wrapper.
     * The loader also rejects a missing `render.text` block, a missing `text`, `font_key` or `size_px`,
       and a `colour` that is not three finite numbers. A string of exactly `k_max_text_length` bytes
       loads; one byte more does not.
     * `inspector.cpp` only gained an empty `case RenderType::Text` so the switch stays exhaustive. The
       Render Type combo still maps anything that is not Rectangle to index 1, so a text object shows as
       "Sprite" there until slice 3 replaces the ternaries. Viewing it changes nothing.
     * `SceneRenderer::draw_object` still ignores `Text` through its `default` branch, so a text object
       draws nothing, though its selection outline still shows, until slice 2.
     * Object width and height are still not clamped on load, as before; the raised caps only affect the
       sliders, the resize drag and the grid maximum. Slice 3 gives text boxes their 1024.
   * Verified on the Mac: 17 new test cases, 90 in all, 17,237 assertions, all passing. clang-format
     (Apple 21.0.0, the pinned 22.1.3 being unavailable) reports nothing to change in `src/` or
     `tests/`. The CI legs have not run for this slice.

2. **Rendering**
   * New `src/prune/scene/text_layout.{hpp,cpp}` in `prune_runtime`: pure functions, so they are unit
     tested like `background_layout`.
     * `text_raster_size(size_px, zoom)`: rounded, never below 1, capped at a raster maximum so extreme
       zoom cannot ask FreeType for a 20,000 px font. Starting value 512, a constant in the header.
     * `layout_text_box(texture_width, texture_height, box)`: the source and destination rects that
       crop the texture to the box on screen, top-left anchored; nothing when the box has no area.
     * The rotation centre relative to the destination rect.
   * New `src/prune/scene/text_cache.{hpp,cpp}`, owned by `SceneRenderer` so that class does not grow
     further. It owns the `TTF_Font*` per (font, raster size) and the text textures, renders with
     `TTF_RenderUTF8_Blended` in white, and exposes the frame sweep. A failed font or texture is
     cached as null for as long as it is used, so a missing font file is not retried every frame.
   * `SceneRenderer::draw_text_object`, mirroring `draw_sprite_object`: cull with `is_rect_visible`,
     fetch the texture, colour-mod, `SDL_RenderCopyEx` with the cropped rects, rotation and centre. An
     empty string, a failed font or a failed render draws nothing. `draw_object` gains the `Text` case,
     and `render()` ends with the sweep. `clear_cached_textures()` and the destructor release fonts and
     textures.
   * Unit tests for the layout maths: raster size rounding and cap, crop on each edge, a box smaller and
     larger than the texture, a degenerate box, and the rotation centre.
   * Until the UI exists, check it by hand-editing a saved scene `.yml`: change an object's
     `render.type` to `text` and add the `render.text` block.
   * Verify with a throwaway headless program (SDL dummy video driver, software renderer, not
     committed), as the background was: glyph pixels land inside the box, the tint applies, the crop
     holds, rotation keeps the text in the rotated box, and a zoom change leaves the cache the same size
     as before. The GPU renderer and zoom feel are for the click-through.
   * Built: everything above, with these details.
     * `text_layout.{hpp,cpp}` has `text_raster_size` and `layout_text_box`. The latter returns
       `std::optional<TextLayout>` (source rect, destination rect, rotation centre), empty when the box or
       the texture has no area. A zoom that is not finite is treated as 1, and one below the camera's
       floor of 0.01 is raised to it. The raster cap is `k_max_text_raster_size` (512).
     * `text_cache.{hpp,cpp}` is a `TextCache` owned by `SceneRenderer`. Its `texture()` returns a
       `TextTexture` (texture, width, height). Fonts and textures are held in two `std::map`s with a
       per-entry `used` flag, and `sweep()` at the end of `render()` closes whatever was not asked for
       that frame. A missing font or a failed render is cached as null, so it is not retried while it is
       still in use. An empty string draws nothing and is not cached.
     * One addition the plan did not have: a texture is never wider than `k_max_text_texture_width`
       (4096 px). Without it, a 512-byte string at the 512 px raster cap would ask for a surface of
       roughly 130,000 by 600 pixels, about 300 MB. `TTF_MeasureUTF8` finds how many characters fit, the
       string is cut at a code point boundary, and the box crop hides the rest. The cost is that text
       wider than 4096 screen pixels is cut there even if the box is wider.
     * Textures are created with linear scaling, so rotated text is smoothed. At 1:1 and no rotation that
       looks the same as nearest.
     * At the raster cap the text stops growing while the box keeps scaling. That only happens above a
       512 px font on screen, such as a 128 px font at 4x zoom.
     * `SceneRenderer::draw_text_object` culls with the rotated bounds, asks the cache for the texture at
       the raster size for the current zoom, colour-mods it and copies with the cropped rects and the
       rotation centre. Two objects with the same string, font and size but different colours share one
       texture, because the colour is set on each draw.
     * The sweep is skipped when the viewport has no area, since `render()` returns before it.
   * Verified on the Mac: 13 new layout test cases (103 in all, 17,319 assertions), all passing. A
     throwaway headless program (not committed) drew text objects through `PlatformerScene::render` onto a
     software renderer and made 248 checks, none failing, with the cache sources also built under ASan
     and UBSan. It confirmed that:
     * both fonts put glyph pixels only inside the box;
     * the red tint leaves only red pixels, and two objects with different tints share one string;
     * a cropped box gives exactly the pixels of the same text in a large box clipped to that area, for
       four box shapes, so the crop is exact;
     * a 90 degree rotation keeps the text inside the rotated box and running vertically;
     * doubling the zoom doubles the glyph extent;
     * an empty string, an unknown font, a hidden object and an off-screen object all draw nothing;
     * non-ASCII text draws;
     * 60 frames across six zoom levels leave one texture and one font in the cache, and a string unused
       for a frame is released;
     * 512 `W` and 300 accented letters at a 512 px raster come out under 4096 px wide.
     The GPU renderer, how the fonts read at small sizes and zoom feel are for the click-through. The CI
     legs have not run for this slice.

3. **Authoring**
   * Add menu: `{"text", "Text"}` appended to each scene's `scene_creation_actions` array, and each
     `create_scene_object` routes it to `add_text_at_view_center()`. One implementation, three one-line
     routes. `execute_scene_creation_action` already records the `ObjectCreate`.
   * Inspector, in `inspector.cpp`:
     * The Render Type combo grows from two items to three, and its index-to-enum ternaries become an
       explicit mapping. As written, `(render_type == 0) ? Rectangle : Sprite` would silently turn Text
       into Sprite.
     * A `case RenderType::Text` section: a single-line field (`ImGui::InputText`, buffer
       `k_max_text_length + 1`) committed on deactivate-after-edit as one `ObjectChange`, as rename is;
       a Font size slider with the shared limits, separate from the box Width and Height; Colour via the
       existing `color3`; and the Font combo.
     * `TrackedField` gains `Text`, `FontSize` and `Font` for the change check and the history label.
   * Size caps: the Width and Height sliders in `inspector.cpp` and the clamps in
     `SceneInteraction::apply_scale_drag` take `max_object_size(object)` instead of `k_max_object_size`.
   * Verify the panel with a throwaway headless ImGui program, as the background panel was: one text edit
     records exactly one command holding the before string, undo restores it, nothing records while
     running, and switching the render type away from and back to Text keeps the string.
   * Built: everything above, with these details.
     * The Add menu entry is `text` / "Text" in all three scenes. The platformer, shooter and artillery
       `create_scene_object` each route it to `add_text_at_view_center()`.
     * `inspector.cpp` has a Text section with Text, Font, Font Size and Colour, in that order. The Render
       Type combo maps through two parallel arrays instead of the ternaries.
     * The text field edits the object live, so the canvas updates as you type, and records one
       `ObjectChange` ("Change text") when the field is left after an edit. It goes through a new
       `tracked_property_table::input_text`, which uses the same `ObjectEditTracker` as the drag and slider
       controls. The inspector keeps a `char` buffer of `k_max_text_length + 1` and refreshes it from the
       object on every frame the field is not active, so an undo, a redo or a new selection shows the right
       string. Escape puts the old string back and records nothing.
     * Font is a combo over `font_resources()` and records "Change font". Font Size is a slider over
       `k_min_text_size` to `k_max_text_size` and records "Change font size".
     * `TrackedField::Colour` now also compares the text colour, since the rectangle comparison alone would
       have treated a text colour edit as no change and recorded nothing.
     * The Width and Height sliders and `apply_scale_drag` use `max_object_size(object)`, so text boxes go
       to 1024 and everything else stops at 512. Switching a large text box back to another render type
       does not shrink it, which matches the loader not clamping sizes.
   * Verified on the Mac: 10 new test cases (113 in all, 17,401 assertions), all passing, covering the Add
     menu entry, the create/undo/redo path and the refusal while running in each scene type, and the
     render type round trip on the data. Two throwaway headless programs (not committed) covered the rest:
     * An ImGui program drove the real `Inspector` with synthetic mouse and keyboard events (44 checks,
       none failing). It showed that typing "Hello" over the old string gives one command, that Escape
       reverts the string with none, that clicking in and out of the field with no edit records nothing,
       that undo and redo restore the strings, that the Font combo records one command and undo restores
       the font, and that the Type combo goes Text to Rectangle and back to Text with the string and font
       kept and never lands on Sprite. While the scene is running, editing does nothing and records
       nothing, and a 700 character paste is cut to 512 bytes.
     * A drag program pulled the Scale handle of a 100 by 40 object far past its limit with synthetic mouse
       events. A text box stopped at 1024 by 1024 and a rectangle at 512 by 512, one command each.
     The real-window click-through, how the inspector reads, and CI are still to do.

4. **Docs**
   * DECISIONS.md: an "SDL2_ttf" entry beside "SDL2_image" (decision, why, why not a bitmap font or
     MSDF, revisit when), and a tooling decision: text is an authored object whose size is its box,
     rasterised at screen size.
   * NOTES.md: remove text rendering from "Next up" and renumber; add a "Text extras" item to medium term
     (wrapping and multiple lines, auto-sizing the box, alignment, outline or shadow, HUD-anchored text,
     runtime-driven text, fallback fonts and emoji); update the collectibles paragraph, since text
     rendering now exists and the remaining blockers are HUD and runtime-driven text.
   * README: add SDL2_ttf to the intro line, the dependency list, the Linux package line, the
     troubleshooting hint and the links; split the "sufficient text rendering" checklist item into a
     ticked "text objects in world space" and an open "HUD and runtime-driven text".
   * Credit both fonts in the README's links list (Irish Grover, Apache 2.0; JetBrains Mono, OFL 1.1).
     Their licence files are already in `assets/fonts`.
   * Built: everything above, with these details.
     * DECISIONS.md has an "SDL2_ttf" entry in Technology decisions, between SDL2_image and Dear ImGui.
       It gives the decision, why, why not a bitmap font, Dear ImGui's renderer and MSDF, and when to
       revisit, and records the vcpkg 2.24.0 against Ubuntu 2.22.0 difference. The second entry, "Text is
       an authored object whose size is its box, rasterised at screen size", is in Tooling decisions after
       the background entry. Besides the plan's reasoning it records the consequences found while
       building: the 512 px raster cap, the 4096 px texture width cap, only the active render type's
       block being saved, and the glyph coverage limits.
     * The camera anchor is not in either entry, because it is not built. The tooling entry names it under
       "Revisit when", and slice 5 will add to it.
     * NOTES.md no longer lists text rendering in "Next up", so the list is renumbered and the
       cross-reference to "item 4" is now "item 3". Medium term has a "Text extras" item holding
       HUD-anchored text, runtime-driven text, wrapping, auto-sizing, alignment, outline or shadow, more
       fonts with a per-font minimum size, and fallback fonts and emoji. The collectibles paragraph and
       the "Polished sample scenes" item now name HUD and runtime-driven text as what is missing.
     * README: SDL2_ttf is in the intro, the dependency sentence, the Linux package line, the
       troubleshooting hint and the acknowledgements, with Irish Grover and JetBrains Mono credited
       beside their licence files. There is a text objects line in the feature list, "text objects" joins
       the near-term focus sentence, and the checklist item is split into a ticked "text objects placed
       in the world" and an open "HUD text anchored to the screen and text driven by runtime state".
     * Both font links are to the upstream project pages: Irish Grover on Google Fonts (not opened from
       here, so worth a click) and JetBrains Mono on GitHub.

5. **Camera anchor (HUD text)**
   * Lands after slice 3 and independently of slice 4, so the docs in slice 4 describe text as
     world-space and this slice's docs bullet updates them. It gives an object a second anchor, the
     view instead of the world, edited by typing x and y. No canvas interaction.
   * Data, in `game_object.hpp`: `enum class RenderAnchor { World = 0, Camera }`, `RenderData::anchor`
     (default `World`) and `GameObject::anchored_to_camera()`. It sits on the render data rather than
     `TextVisual`, so the renderer's seam is not text-specific.
     * Meaning: `transform.x/y` are pixels from the top-left of the scene view, `size` is pixels,
       rotation turns about the box centre, and the object ignores camera position and zoom. For text,
       `size_px` is screen pixels, so the font is opened at exactly `size_px`.
     * Serializer: `render.anchor: world | camera`, optional on load (absent means world, so existing
       scenes are untouched) and always written on save. An unknown value is a load error, and so is a
       camera-anchored object with `collision.solid: true`.
   * One seam in `SceneCamera`: `screen_rect(object)` and `screen_bounds(object)`. For a world object
     they return what `world_to_screen_rect(object)` and `world_to_screen_rect(object.bounds())` return
     today. For a camera-anchored one they return the object's own rect and bounds rounded to pixels.
     The renderer uses them in the three draw functions, the selection outline, `selected_screen_bounds`
     and the debug overlays, and the role-label overlay in `world_scene_editor.cpp` uses them too. The
     text path passes a zoom of 1 to `text_raster_size` for camera-anchored objects.
   * Draw order: `render()`'s sort puts camera-anchored objects after every world object, ordered by
     z-index among themselves, so a HUD label sits on top of the world whatever its z-index.
   * Inspector:
     * An Anchor combo in the Render section, shown only for generic objects (`scene.text`, and
       `scene.object` for later generic objects) through an `object_concepts::supports_camera_anchor`
       check. The scenes' own concepts are driven by world-space behaviour and collision, so a camera
       anchor on a platform or hazard would break gameplay.
     * Switching to Camera records one `ObjectChange` that also clears `collision.solid`, and the Solid
       checkbox is disabled while the anchor is Camera. The numbers are kept as they are; nothing is
       converted.
     * The Transform section labels X and Y as "Screen X" and "Screen Y", the Computed section shows the
       object's own x and y, and a one-line hint says what Camera means.
   * Canvas: camera-anchored objects are not picked by clicking and never show move, scale or rotate
     handles. Selected from the outliner they get the outline only. `pick_object_at_screen` and the
     scale, rotate and move handle hit tests skip them; `frame_editor_camera` and `is_space_free` ignore
     them, so a HUD label at (16, 16) neither drags the framing towards the origin nor blocks a spawn
     position; the collision and runtime-marker debug overlays skip them. Nudge keys and Clone still
     work, in pixels.
   * Tests: a new `screen_space_tests.cpp` for the seam (a world object matches today's conversion; a
     camera-anchored one does not change with camera x, y or zoom; rotated bounds). In
     `authoring_contract_tests.cpp`: anchor round-trip, absent anchor loads as world, unknown anchor and
     camera-anchored solid rejected, undo of an anchor change restores `solid`, framing and spawn
     placement ignore camera-anchored objects, in each scene type. Picking is covered through
     `SceneInteraction` if it is reachable from tests, otherwise by hand.
   * Verify with the throwaway headless program: a camera-anchored text object lands on the same pixels
     at two camera positions and zooms, and in the editor and game cameras, while a world one moves.
     The click-through covers the outliner flow and the hint text.
   * Docs: a tooling decision in DECISIONS.md (camera-anchored objects are positioned in view pixels and
     edited in the inspector); NOTES.md drops HUD-anchored text from "Text extras" and from the
     collectibles blockers; README ticks HUD text and leaves runtime-driven text open.
   * Built: everything above, with these details.
     * `set_render_anchor(object, anchor)` is a free function in `game_object.{hpp,cpp}` that sets the
       anchor and clears `collision.solid` when it is Camera. The inspector and the tests both call it, so
       the clear-solid rule is tested without ImGui. A new `TrackedField::Anchor` labels the undo entry
       "Change anchor" and counts a change to the anchor or to `solid`.
     * The Anchor combo is also shown for an object that is already camera-anchored, whatever its
       concept, so a hand-edited file that anchored a platform can still be switched back. The loader
       checks only the solid rule, as planned, not the concept.
     * `screen_rect` and `screen_bounds` are the only conversions the renderer, the selection outline,
       the selection bounds, the hit tests and the role-label overlay use. The role labels now sit at
       whole pixels because they use `screen_rect` instead of the old float maths, so they can move by up
       to half a pixel for world objects too.
     * A selection that includes a camera-anchored object has no group move handle, and body-dragging
       the others in that selection is refused, in both the renderer and `SceneInteraction`. The plan
       did not cover groups.
     * The sort in `render()` puts camera-anchored objects after everything else, ordered by z-index
       among themselves, whether or not they are runtime objects.
     * `frame_editor_camera` skips camera-anchored objects and does nothing when there are only those,
       and `is_space_free` skips them. The editor camera is untouched in the only-HUD case.
     * Tests: `screen_space_tests.cpp` has 9 cases (world matches the old conversion, rounding, no change
       with camera x, y, zoom or mode, rotated bounds, `set_render_anchor`, `supports_camera_anchor`).
       `authoring_contract_tests.cpp` has 15 more: round trip, absent anchor loads as world and is
       written back, unknown anchor and solid camera-anchored rejected with the scene untouched, undo and
       redo of an anchor change, clone, framing with and without a HUD object, framing with only HUD
       objects, spawn placement, a camera-anchored survive-play-save-load case in each scene type, and
       four that drive `SceneInteraction` through `update_editor` with synthetic mouse and key events: a
       click does not pick a HUD object over a world object, a body drag does nothing, scale and rotate
       handle drags do nothing (each with a world-object control that does change), and Ctrl+Right nudges
       it in pixels. 137 cases in all, up from 113.
     * Verified headlessly with a throwaway program on a software renderer: a camera-anchored text
       object draws identical frames at seven camera settings (four editor, three game, zooms 0.5 to 4),
       while the same text anchored to the world differs at all six that move it; the HUD frame equals the
       world frame at camera (0, 0, zoom 1), so the font is opened at exactly `size_px`; a rotated HUD
       label stays inside its rotated box; a HUD label shows through a z-index 100 world rectangle;
       two HUD rectangles obey z-index; a selected HUD object shows its outline but no scale handles (a
       world object shows 512 handle pixels); and the collision overlays draw nothing for it. A second
       throwaway program drove the real inspector under ImGui: clicking Camera in the combo records one
       "Change anchor" that clears `solid`, undo and redo restore it, choosing World again records a second
       change and choosing the same value records none, the combo is hidden for a platform and shown for
       a camera-anchored one, and it does nothing while running.
     * Not checked here: the click-through on a real window (the outliner flow, the hint text, how it
       looks at different editor zooms), the Windows build, and the CI legs.

## Where the coin counter fits

After slice 5 a platformer scene can carry a "Coins" label fixed to the screen, so it stays put as the
camera follows the player. A live "Coins: 3" needs one more thing: a value bound to runtime state. That
leans on the authored vs. runtime ownership step that animated sprites also need, so the order is: text
objects with the camera anchor, then that step with animated sprites, then bound text built together
with the collectibles in "Polished sample scenes".

## Risks and open points

* **Dependency weight and CI time.** SDL2_ttf pulls in FreeType and possibly HarfBuzz through vcpkg. The
  first Windows build and the first Mac configure will rebuild them, which takes minutes. Slice 0 is
  there to find this out before any feature code depends on it.
* **Tight boxes.** FreeType rounds glyph advances to whole pixels at each raster size, so a string's
  width is not exactly proportional to zoom. A box sized tightly to its text can clip the last glyph at
  some zooms. Measured in slice 0: "Coins: 3" in Irish Grover is 57 px wide at size 16 and 168 px at
  size 48, which is 2.95x for a 3x size. Leave a few units of slack when sizing the box; check by eye on
  the click-through.
* **Re-rasterising while zooming.** Every distinct zoom step re-renders each visible string. That is
  cheap for a few short labels and may hitch with dozens of long ones. If it shows, quantise the raster
  size to steps, or keep the old raster until zoom settles.
* **Wide textures.** A big size, a high zoom and a long string make a wide texture. The raster cap
  bounds the font, not the string's width, and a texture the GPU refuses just draws nothing. Rendering
  only the visible part of the string is the later optimisation.
* **Teardown order.** `SceneRenderer` closes fonts and destroys textures, so it must be destroyed before
  `TTF_Quit()`. `App::~App` already resets the scene (which owns the renderer) and the window before
  `shutdown_sdl()`, so this holds as long as `TTF_Quit()` lives in `shutdown_sdl`. Switching scene type
  destroys the old scene's renderer while SDL_ttf is still initialised, which is also fine.
* **Size caps.** 512 for every object and 1024 for text boxes are starting values. A 1024 box holds
  about 100 characters of the debug font at size 16, fewer at larger sizes. An object switched from Text
  to another render type keeps a width above 512 until it is edited, which is harmless.
* **Font licences.** Irish Grover is under the Apache License 2.0, not the OFL: the licence file in
  `assets/fonts` is the standard Apache text, which matches the listings, and the font's own name table
  carries "Copyright (c) 2010 by Font Diner, Inc DBA Sideshow". Apache asks that recipients get a copy of
  the licence, which the file satisfies, and no NOTICE file came with the font. JetBrains Mono is under
  the SIL Open Font Licence 1.1, which asks for the copyright line and licence to travel with the font;
  `JetBrainsMono-LICENSE.txt` has both. Each font now sits beside its licence, so slice 4 only credits
  them in the README.
* **A display face for the game font.** Irish Grover is decorative, so how it reads at small sizes was
  left to the click-through. Judged by eye in the editor: the Game font reads well down to size 8 and
  the Debug font down to about 5. That is good enough for now, so `k_min_text_size` stays at 4 for both
  fonts and nothing in the inspector enforces a per-font minimum. Telling a font its own floor, and
  offering more faces, belongs with the asset library and its management. Irish Grover's coverage is
  Latin-1 only, so Greek, Cyrillic and emoji draw as boxes in the Game font (see below).
* **Missing glyphs.** Emoji and anything outside the font's coverage draw as boxes. The Dear ImGui input
  field uses its own glyph ranges (Latin by default), so non-Latin text can look wrong while typing even
  though the stored string and the SDL_ttf drawing are fine. A fallback font is the later answer.
* **Camera-anchored caveats (slice 5).** A click on a camera-anchored object's pixels picks whatever
  world object lies underneath, since only world objects are pickable. Positions are pixels from the
  view's top-left, so an object placed near the right or bottom edge falls off a smaller window until
  corner anchors exist. `size_px` means screen pixels for these objects, so a label that looks right
  beside 3x-zoomed sprites needs a larger size. The slice edits interaction code every scene type
  shares, so its checks cover all three scenes.
* **UI verification.** The interactive paths (Add menu, inspector, zoom behaviour, rotation) are tested by
  hand in the editor; unit tests cover persistence, command history and the layout maths.

## Still open

Nothing blocks the remaining slices. The click-through found the Game font readable down to size 8 and
the Debug font down to about 5, which is accepted for now; more fonts, and a per-font minimum size if it
turns out to matter, wait for the asset library.
