# Prune decisions

This file records the decisions I have made for Prune, each with a short reason. It covers what Prune is deliberately doing and what it is deliberately not doing.

Active decisions are grouped by area. Decisions that have been completed or replaced are listed in one line each at the bottom under "Resolved and superseded decisions".

# Project lifecycle decisions

## Save compatibility decision

### Decision

Existing `.yml` scene files are allowed to break during this phase. Save files are not a public contract, and a scene file can be regenerated when the model changes.

Compatibility starts with the first release that is not a pre-release, and each release provides a valid scene file for each scene type. Until then nothing migrates old files: the platformer's `animations:` key went when player states arrived, and a file with no `events:` section loads with no bindings.

### Why

The object model, scene descriptors, behaviour ids, concept metadata and scene-specific save data are still being designed. Maintaining compatibility with a format that is still being shaped is not worth the effort, and I do not want to be locked into a format designed when one scene existed and all you could do was move a box around.

---

## Cross-platform is the goal

### Decision

Prune targets Windows, macOS and Linux. CI builds and tests Windows (MSVC) and Linux (GCC and Clang), and macOS (Apple Clang) is built and run locally.

### Why

I develop on a MacBook Pro and run Prune on my own and my son's Windows PCs, so all three platforms are used for real. Building with several compilers also catches lifetime and template bugs that one compiler tolerates, and it is a credibility signal for a C++ project.

---

# Technology decisions

## C++23

### Decision

Use C++23.

### Why

Prune is partly a C++ learning and portfolio project, and C++23 was the latest published standard when it started.

---

## SDL2

### Decision

Use SDL2 for windowing, input and the basic runtime foundation.

### Why

SDL is mature, cross-platform and low-level enough that Prune still owns its editor/runtime architecture. SDL3 is not needed until something is impossible in SDL2. Raylib and SFML are friendlier, higher-level layers that would hide the editor/runtime boundary Prune is trying to explore, and the current stack already works well with Dear ImGui.

---

## SDL2_image

### Decision

Use SDL2_image for loading image assets, and do not build a custom asset pipeline yet.

### Why

SDL2_image is enough for loading PNGs and proving sprite rendering. A pipeline would be premature while scene types, object semantics, tooling and save/load are still being proven.

---

## SDL2_ttf

### Decision

Use SDL2_ttf to draw text. A string is rendered to a surface with FreeType, uploaded as a texture and drawn through the same `SDL_Renderer` as rectangles and sprites.

Fonts are TrueType files in `assets/fonts`, looked up by key through a `fonts` table (key, path, label) in the same shape as the sprite and background tables. Two ship today: `game` (Irish Grover, Apache 2.0) and `debug` (JetBrains Mono NL, SIL OFL 1.1). Each sits beside its licence file.

Prune only calls `TTF_Init`, `TTF_Quit`, `TTF_OpenFont`, `TTF_CloseFont`, `TTF_MeasureUTF8` and `TTF_RenderUTF8_Blended`, which exist in both vcpkg's 2.24.0 and Ubuntu 24.04's 2.22.0. CI builds against both.

### Why

Text needs to scale to any size, be anti-aliased, cover accented Latin text and sit in the scene between objects in z order. SDL2_ttf does that with no new rendering path. A bitmap font means drawing every size and glyph by hand. Dear ImGui's font renderer draws over the whole window, so its text could not sit between world objects. MSDF needs fragment shaders that SDL2's 2D renderer cannot run.

---

## Dear ImGui

### Decision

Use Dear ImGui for the editor UI.

### Why

It is a strong fit for developer tools, inspectors and overlays, and immediate-mode UI lets the editor evolve quickly while the architecture is still moving. Qt would make Prune feel like a desktop framework project, a web UI adds process and integration complexity, and a custom toolkit would be a separate project.

---

## yaml-cpp / YAML save files

### Decision

Use YAML through yaml-cpp for scene save/load.

### Why

YAML is readable and easy to inspect while the scene model is still evolving, which makes save/load debugging easier. Binary would be premature, and JSON would work but is less approachable for scene files.

---

## CMake

### Decision

Use CMake.

### Why

It is the practical default for C++ projects, works with Visual Studio and supports vcpkg. Visual Studio project files alone would be less portable and less credible as an open-source C++ project.

---

## vcpkg

### Decision

Use vcpkg for dependencies.

### Why

It is practical on Windows, works well with CMake and keeps setup repeatable. Vendoring everything adds repository noise and maintenance, and manually installed libraries are fragile.

---

# Architecture decisions

## Not using an ECS / EnTT right now

### Decision

Do not use an ECS and do not add EnTT yet.

### Why

The current problem is editor/runtime semantics, not high-volume entity processing: what an object is, whether it is authored or runtime-created, selectable, editable or persistent, and how the inspector describes it. An ECS would not answer those questions. This is a sequencing decision, not a claim that ECS is bad. Prune used EnTT in an earlier version.

---

## WorldScene as the shared scene base

### Decision

Keep `WorldScene` as the shared foundation for world-style scenes: viewport, camera, object manager, grid, render/update flow, selection and generic scene editing.

### Why

The second scene type proved that scenes need a common shell and still need scene-specific behaviour. Fully standalone scenes would duplicate the shell, and a base that absorbs scene-specific behaviour becomes the conditional mess Prune is trying to avoid.

---

## Scene types own what makes them different

### Decision

A scene type should only need to define what makes it different. Scene-specific code owns object roles, behaviour rules, default object layout, runtime state and options, inspector sections, creation actions and save data.

Some duplication is acceptable until two or more scenes prove the shared shape. Do not abstract something just because it appears twice. Do abstract it when the scene-specific difference is clear and the shared part is stable.

### Why

This is the central Prune idea. The shared editor shell should provide enough that new scene types do not reimplement generic editor mechanics.

---

## Scene-owned player controllers

### Decision

Player and controller behaviour belongs to the scene that defines the player rules. There is no generic `PlayerController` unless multiple scenes genuinely converge on one control model. Shared input helpers can be added later if duplication appears.

### Why

The scenes have different control needs: top-down movement and firing, gravity and jumping, and turn-based aim and power. A shared controller would be misleading or would grow conditionals for unrelated game types.

---

## ObjectConcept rather than full plugin API

### Decision

Describe what an object means in the active scene with a small shared `ObjectConcept` type: id, label, purpose, collision rule, and whether it is runtime-only, selectable and editable. There is no plugin API.

### Why

The inspector, outliner and overlays need a shared language for object meaning. A plugin API would freeze too much too early.

---

## SceneDescriptor rather than dynamic plugin registration

### Decision

Use static scene descriptors (scene type, id, label, default file path, description) rather than dynamic registration.

### Why

The UI, factory, save/load and docs need a shared way to talk about the available scene types. Dynamic registration would imply a public extension model Prune does not have.

---

## Scene-specific serializers stay

### Decision

Keep scene-specific serializers. Generic serialization covers shared object and state data. Each scene's serializer covers its own options, defaults and authored data.

### Why

Scene types own scene-specific data. One generic serializer would either miss scene meaning or fill with scene-specific conditionals.

---

## Authored state is authoritative; the live world is a projection of it

### Decision

The authored store holds the editor-authored objects that get saved and is the single source of truth for persistent object data. Scene settings (gravity, speeds, cooldowns) are a separate persisted source of truth. Each scene owns its settings struct and saves it through its own serializer, and undo/redo keeps it in sync through `SceneSettingsChange` commands.

The live world is rebuilt from the authored store and the settings struct on load, on Reset and on Stop. A fresh edit mutates the live world directly and then syncs into the authored store through `record_editor_command`. Undo and redo replay a command's stored snapshot into both. The authored store is never edited on its own expecting the live world to follow.

Authored fields can only be edited while the scene is **Stopped**. **Play** runs the simulation from wherever it is, **Pause** freezes the current frame without restoring the baseline or enabling editing, and **Reset** rebuilds from the baseline and starts playing. A new or loaded scene starts Stopped.

Everything that exists only for the editor UI is editor/session state and never goes in the save file: selection, dirty state, undo/redo history, the active tool, the viewport, debug-overlay toggles, grid snapping and both camera poses. Scenes re-establish their game camera framing from the factory on new scene and on load. The one exception is `SceneOptions::highlight_selected`, a persisted per-scene editor preference. Selection lives in a dedicated `EditorSelection`, never in `GameObjectManager` or the authored store.

Selection, dirty state, undo/redo history, the active tool, the viewport and the debug-overlay toggles are kept out of the narrower view passed to runtime and behaviour code. Camera access is not part of that split: `PlatformerBehaviour` and `SimpleShooterBehaviour` still take `SceneCamera&` directly.

Loading an old save file with keys that have since been removed must not error. Unknown keys are ignored.

### Why

Before this, `WorldScene` kept a live collection and an authored collection and interpreted every command twice to keep them in sync by hand. Scene settings were mutated directly by widgets and never passed through commands, dirty tracking or undo, so editing a setting, pausing and saving could persist `paused: true`. Gating edits to Stopped removes the hard alternative of reconciling an edit made to a mid-play, diverged live object back into the authored store.

---

## Runtime state has one home on `GameObject`, and the authored store never holds it

### Decision

Every field on `GameObject` is one of three kinds:

- **Authored.** Saved, snapshotted by editor commands and held by the authored store: `identity`, `semantics`, `transform`, `size`, `collision`, `render`, `editor`, `behaviour` and `lifecycle.active`.
- **Authored, but changed while the scene runs.** `transform` and `lifecycle.active` are the main ones. The saved value is the starting value, the live copy may drift, and Stop and Reset rebuild it from the authored store.
- **Runtime state.** Lives in `GameObject::runtime` (`ObjectRuntimeState`): `velocity`, `facing`, `lifetime_remaining`, the animation fields `frame`, `frame_elapsed`, `flip_x`, `sprite_sheet_override` and `one_shot` (see "Animation plays from runtime state, and the platformer picks its sprite through an override"), and `state`, the name of the player's current state (see "Events, states and reactions are defined in code and bound in one scene-level table"). It exists only in the live world, is never saved, and a loaded object starts with the defaults.

New per-object runtime state (a bound text string) goes into `ObjectRuntimeState`, never in as a loose field on `GameObject`.

`AuthoredStore` resets `runtime` on every object it stores, both when it captures the live world and when it applies a command's snapshot in either direction. `GameObject` is still copied whole, so commands may carry runtime state and the store strips it at the boundary.

The old `RuntimeData` struct was renamed `ObjectBehaviour` (`behaviour.persistent` and `behaviour.id`). It is authored data and the YAML key under `runtime:` is unchanged.

### Why

"Runtime state never reaches the authored store" was true only because editing is gated to Stopped, where those fields are at their defaults. Animated sprites were the first feature to add per-object state that must not be saved, undone or captured in the baseline, so the boundary had to be named and enforced. A separate `AuthoredObject` type, a side table keyed by id and an ECS would each touch most of the places that read or write these fields, and none is needed while `ObjectRuntimeState` stays a handful of plain values.

---

## `EditorCommand` carries typed payloads, not a type enum plus optional fields

### Decision

`EditorCommand` holds a `std::variant` of small payload structs: `ObjectChange`, `ObjectsChange`, `ObjectCreate`, `ObjectDelete`, `ObjectsDelete`, `ViewportChange`, `SceneSettingsChange`, `BackgroundChange` and `SpriteSheetsChange`. History labels describe the operation for the UI and do not drive replay. Most new per-object edits reuse `ObjectChange` with a new label instead of adding a payload.

### Why

The enum-plus-bag shape let a meaningless command compile, and most command types carried the same two fields and differed only in a label and a switch case. Scene-wide data that is not per-object (the background, the sprite sheets) gets its own payload, because `SceneSettingsChange` would need every scene type to implement a snapshot hook for it.

---

## Editor presentation is structurally separated from runtime/scene code

### Decision

`Scene`, `WorldScene` and scene behaviour never depend on Dear ImGui or anything under `tooling/`. Each scene's tools, inspector sections and overlays live in a matching `SceneEditor` subclass (`PlatformerEditor`, `SimpleShooterEditor`, `ArtilleryEditor`) that the editor shell constructs through a small explicit factory, mirroring `SceneFactory`.

The build mirrors this. `prune_runtime` (scene, behaviour and editor-command code, no ImGui) and `prune_editor` (tooling, scene editors, Dear ImGui) are separate CMake targets, and only `prune_editor` links ImGui. `Prune` is a thin executable linking both, and `PruneTests` links only `prune_runtime`.

### Why

A single executable could not reject a runtime file that included ImGui, so the rule was documentation. Splitting the build turns a stray ImGui include in `prune_runtime` into a compile error. It also means a headless sanitizer run and a playable export only need `prune_runtime`.

---

## GameObjectId is the durable handle, GameObject* is frame-local

### Decision

`GameObjectId` is the only identity that may be held across a frame, a command, undo/redo, reset or scene load. A `GameObject*` or `GameObject&` from `get_by_id`, `objects()` or `EditorSelection::selected_object()` is valid only for the operation that fetched it. Never store it in a member, capture it in a lambda that outlives the call, or use it after a call that can mutate the object collection: `record_editor_command`, `undo_editor_command`, `redo_editor_command`, `reset_runtime`, `stop_runtime` and scene load or save.

Anything that must survive the current call stores a `GameObjectId` and re-resolves it, or holds the `GameObject` by value. `EditorCommand` payloads and drag-state snapshots hold objects by value.

### Why

`GameObjectManager` stores objects in a `std::vector<GameObject>`, so `push_back` can reallocate, the erase-remove idiom invalidates pointers from the erased element onward, and `WorldScene` can replace the whole manager from the authored store.

---

# Tooling decisions

## Editor tooling before more complete games

### Decision

Prioritise everyday editor tooling before expanding the sample scenes into larger games. Expand sample gameplay when it demonstrates existing tooling or creates justified pressure for a shared editor feature.

### Why

Prune's value is the editor/runtime model, not the complexity of the sample games. More gameplay does not by itself prove the core idea, and until the editor is ready a separate game project is better served by an established engine such as Godot or Unreal.

---

## Debug overlays before visual polish

### Decision

Prioritise debug overlays (collision bounds, runtime object markers, role labels, selected object outlines) before broad visual polish.

### Why

They directly prove scene and object semantics, and they make screenshots and demos easier to understand.

---

## Undo/redo through editor commands

### Decision

Undo/redo is built on an editor command model, not one-off reversal logic inside individual tools. It is editor-only: runtime and gameplay events never enter editor history. A command is recorded when an edit commits, not every frame of a drag.

### Why

Movement, creation, deletion, duplication, renaming, sprite changes and inspector edits all need the same history rules. Bolting undo into each feature separately would accumulate inconsistent edge cases.

---

## Keep editor command history unbounded for now

### Decision

Do not add a command-count or memory limit to editor undo/redo history, and do not clear history when a scene is saved.

### Why

Commands retain before/after snapshots, so history grows over a long session, but current sessions are small enough that there is no measured problem. An arbitrary limit would add policy and UI without evidence for the right boundary, and clearing on save would remove useful undo state. A future limit should not be tied to Save.

---

## Defer grouped inspector edit actions

### Decision

Multi-selection supports move and delete as single atomic commands. Grouped inspector and property edits are deferred, so the inspector edits the active selected object only.

### Why

Grouped inspector edits need rules for mixed values, partial edits and history descriptions, and undo must restore every affected object as one command.

---

## Explicit editor tool mode state

### Decision

Use explicit generic tool modes (Select, Move, Scale and Rotate) rather than inferring behaviour from whichever handle was clicked. The active tool is transient editor state and is not saved into scene files. A new tool needs its own interaction rules and undo labels before it is added.

### Why

The tools have different interaction rules. Explicit modes make the active behaviour visible and give viewport input, tooling UI and command history one source of truth.

---

## Fixed-region editor layout

### Decision

Lay the editor out as fixed regions computed from the window's work area, not floating windows the user arranges: a tool rail on the left, the scene viewport, a right sidebar with the Outliner above a tabbed Inspector, and a status bar. Reset, Play and Stop sit centred in the main menu bar. Options, Command History, Stats and Controls stay floating windows opened from the menus. Creation actions live behind one "+ Add" popup.

Saturated purple is reserved for what is active, primary or selected: the active tool, Play, the selected row and the active tab. Panel chrome and section headers use the quieter frame colour.

Scene editors own their tuning content but not a window: `draw_scene_tools` draws into the scene tab.

### Why

Floating windows positioned with `ImGuiCond_FirstUseEver` drifted through `imgui.ini`, and a tool palette drawn into the viewport covered more of the scene with every new tool. Stock Dear ImGui has no docking and Prune does not want a heavier styling system. Panels cannot be rearranged, and the Outliner and Inspector share the sidebar's height.

---

## Author-typed names are drawn as literal text

### Decision

Sheet, sprite and object names are drawn through `tooling/imgui/literal`, not through ImGui labels. Its `combo` and `selectable` draw the name with the draw list and give the widget its own index-based ID. Any new widget that shows a name the author typed uses it too.

### Why

Dear ImGui treats `##` in a label as the start of an ID, so a valid name such as `Hero##Run` drew as `Hero` and could not be told apart from `Hero##Idle`. Names stay as permissive as the scene file allows, so the drawing is what changes. IDs come from a row index or the object id because `###` also resets the ID hash, so a name is not a safe ID either. The preview is drawn after the popup block, so the combo takes it by value.

---

## Godot-style sparse z-index for authored render order

### Decision

Give authored objects a single `int z_index` render-order field, modelled on Godot:

- Default `0`. Most objects are never touched.
- Higher `z_index` renders later, so it draws on top. Equal values fall back to insertion order (`stable_sort`).
- No compaction, normalisation, gap management or clamp. The value is whatever the user set.
- It is a render concern only and does not affect collision, picking or bounds.
- Runtime-only objects ignore `z_index` and always render above all authored objects, in spawn order.
- It serialises under `render.z_index` and is optional on load (missing means `0`).

Editing is an integer field plus `+1` / `-1` step buttons in the inspector's Render section, recorded as an editor command. The buttons adjust the raw value by one and do not swap with a neighbour.

### Why

The common need is small, usually "the player draws in front of that platform". A sparse integer that stays at `0` for almost everything keeps the mental model tiny. A dense compacted order key makes every reorder touch many objects and complicates undo, and a full layer system is out of scope for this phase. Runtime objects stay on top to keep the authored/runtime split (see "Runtime objects are not authored objects") with no extra bookkeeping.

---

## Rotated objects collide as oriented rectangles; picking and outlines use the bounding box

### Decision

Authored objects carry `transform.rotation_degrees` (default `0`, degrees, no clamp and no normalisation, optional on load). Rotation applies to rendering and collision, while picking and selection outlines stay on the axis-aligned bounding box.

- **Collision uses the oriented rectangle.** `collision::penetration` runs a separating-axis test between two rectangles and returns a push-out normal and depth. `is_overlapping`, `resolve_against_solids` and the platformer's player movement use it whenever either object is rotated. Pairs where neither is rotated keep the original axis-aligned code.
- **`GameObject::bounds()` stays the axis-aligned bounding box** of the rotated rectangle. On-screen culling, picking, the selection outline and the Move, Scale and Rotate handles use it.
- **The platformer applies one slope rule to rotated solids.** A face whose normal points mostly up (`normal_y <= -0.7`, roughly 45° or flatter) is a floor, so the player is lifted straight up out of it. A face pointing mostly down is a ceiling. Anything steeper is a wall and pushes the player out horizontally.
- Objects rotate about the centre of their unrotated rectangle. Rectangles and sprites rotate through one mechanism, `SDL_RenderCopyEx`, with rectangles drawn from a cached 1x1 white texture tinted to the object's colour.
- Rotate is the fourth tool mode, with a single handle above the selection outline, single-object only. Rotation is also a Rotation field in the inspector's Transform section. Every rotation edit is an `ObjectChange`.
- There is no angle snapping and no swept collision.

### Why

A visual-only rotation leaves a rotated platform with a frozen hitbox and makes clicking the visible shape select the wrong thing. A rotated bounding box shipped first and failed in the platformer: a platform rotated 10° got a box much taller than the visible bar, so the player stood on an invisible flat surface. Oriented-rectangle collision was chosen once that proved unusable, and kept deliberately crude, with one separating-axis routine, one slope rule and no physics library. Picking and outlines were left on the bounding box to keep the change small. Degrees are stored because `SDL_RenderCopyEx` consumes degrees.

---

## Scene backgrounds are scene-wide authored data, anchored to the world by their top-left corner

### Decision

A scene has at most one background image. It is a `SceneBackground` struct held on `SceneState` next to `world` and `editor`, saved under its own `background:` key. It is not a `GameObject`, and it is not in the authored store.

- **World-anchored.** The image lives in world space and scrolls and zooms with the camera, in the editor and in play. Scale and offset are in world units.
- **Top-left anchor.** The offset is the world position of the image's top-left corner, the same convention as an object's `transform.x/y`. With repeat on, one tile's top-left sits on the offset and tiles extend in both directions.
- **The controls are image, repeat X, repeat Y, scale, offset and smooth.** Smooth is off by default (nearest filtering) and on uses linear filtering.
- **Images come from their own `backgrounds` table** (key, path, label), separate from the sprite table. An unknown key in a scene file is a load error.
- **Edits are a typed `BackgroundChange {before, after}` command**, recorded when an edit commits, so the background takes part in dirty state and undo/redo. It can only be edited while Stopped.
- **Hiding it while editing is a session-only view option** (`SceneOptions::show_background_while_editing`), not saved and not undoable.
- **It always draws first**, beneath the grid and every object, whatever their `z_index`.
- **Each scene type's `reset_runtime_state()` clears it** for "New scene". Loading validates it, clamps scale to 0.05 to 16 and rejects an unknown image key or non-finite numbers. Loading a scene takes only `highlight_selected` from the file's `options:` section, so session view options survive a load.

### Why

The background is never selected, moved, collided with or listed in the Outliner, and there is only one, so it is not an object. It sits beside `world` and `editor` because `WorldState` is what behaviour may see and change, and `EditorSceneState` is session state that is never saved. World-anchored beats screen-anchored because the point is art that lines up with the level. Top-left beats centre because everything else positions from the top-left. A typed `BackgroundChange` beats `SceneSettingsChange` because the background lives on the shared `WorldScene` state, so one payload handled in one place works for every scene type.

---

## Text is an authored object whose size is its box, rasterised at screen size

### Decision

Text is a `GameObject` with `render.type: text` and a `TextVisual` in `RenderData`: a string, a font key, a font size and a colour. The font size is in world units, so it scales with the camera, unless the object is camera-anchored, when it is screen pixels.

- **One shared concept.** `scene.text` is defined in `object_concept.hpp` beside `scene.object`: non-solid by default, no behaviour. Every scene type uses it.
- **The object's size is the text box, and the font size is separate.** `size.width` and `size.height` are the authored box in world units. The scale tool changes only the box. Text is a single line aligned to the box's top-left and cropped at the box edge.
- **Rasterised at screen size.** The font is opened at `round(size_px * zoom)` pixels, capped at 512, and drawn 1:1. White glyphs are tinted with `SDL_SetTextureColorMod`, so changing the colour never re-rasterises.
- **A small cache, swept every frame.** Textures are keyed by font key, raster size and string, and everything not drawn in a frame is destroyed at the end of the render. A texture is never wider than 4096 pixels.
- **Limits.** Font size 4 to 128, a string of at most 512 bytes with no control characters, and a box cap of 1024 for text. The cap for every other object rose from 256 to 512 in the same change, through a `max_object_size(object)` helper.
- **Authoring.** An Add menu entry in every scene places a text object at the view centre with a default z-index of 20. The Render panel's Type combo gains Text, and its Text section edits the string, font, font size and colour. Each committed edit is one `ObjectChange`.
- **An unknown font key is a load error.** A font file that is missing or will not open draws nothing.
- **Text can be made solid.** Collision Solid on a world-anchored text object blocks like any other solid, which is deliberate, because solid letters and words are a likely later mechanic.

### Why

An object, not a UI layer, so selection, move, scale, rotate, z-index, the outliner, clone, delete, save/load and undo all work with no new code and no new command payload. The box and the font size are separate because an auto-sized box makes `size` derived data that must be kept in sync, and wrapping brings reflow questions. Rasterising at screen size beats scaling a world-size texture because the platformer's game camera runs at zoom 3, where a scaled 16 px glyph texture is blocky or blurry.

---

## Camera-anchored objects are positioned in view pixels and edited in the inspector

### Decision

An object can be anchored to the camera instead of the world. `RenderData::anchor` is `world` (the default) or `camera`, saved as `render.anchor` (optional on load, any other value is a load error). The first use is a HUD label, but it belongs to any generic object, not to text.

- **Meaning.** For a camera-anchored object `transform.x/y` are pixels from the top-left of the scene view, `size` is in pixels, and rotation turns about the box centre. It ignores camera position and zoom, in the editor camera and the game camera. For text, the font size is screen pixels.
- **One seam.** `SceneCamera::screen_rect(object)` and `screen_bounds(object)` return the world rectangle for a world object and the object's own rectangle rounded to pixels for a camera-anchored one. The renderer's draw functions, selection outline and bounds, hit tests and the role-label overlay all go through them.
- **Drawn last.** Camera-anchored objects draw after every world object, ordered by z-index among themselves.
- **Only for generic objects.** The Anchor combo is offered when the concept is `scene.text` or `scene.object` (`object_concepts::supports_camera_anchor`), and for an object that is already camera-anchored so it can be switched back.
- **Solid objects stay in the world.** Switching to Camera is one `ObjectChange` through `set_render_anchor`, which also clears `collision.solid`. The Solid checkbox is disabled while the anchor is Camera, and the loader rejects a camera-anchored object that is solid. The numbers are kept, not converted.
- **Typed, not dragged.** The Transform section labels X and Y as Screen X and Screen Y. A camera-anchored object is not picked by clicking the canvas and never shows move, scale or rotate handles. Nudge keys, Clone and undo work as for any object, in pixels.
- **World-space walks skip it.** `frame_editor_camera`, `is_space_free` and the collision and runtime-marker overlays skip camera-anchored objects. A selection that includes one has no group move handle, and dragging the others is refused.

### Why

Pixels from the top-left is the smallest thing that makes a HUD label, and corner anchors and layout systems can be added on the same field. The anchor is on the render data rather than on `TextVisual`, so a rectangle bar or a sprite icon can use it later and every object feature works unchanged. Canvas interaction is left out because it needs a second conversion path for picking, move, scale and rotate, and typing two numbers is enough for a label placed once. The camera anchor is offered only for generic objects because the scenes' concepts are driven by world-space behaviour and collision.

---

## Sprite sheets are scene-owned data, and a sprite is a named range of cells

### Decision

A scene has a library of sprite sheets, held on `SceneState` as `SpriteSheetLibrary` next to `background` and saved under its own `sprite_sheets:` key. A sheet is not a `GameObject` and is not in the authored store.

- **A sheet is an image, its size and a grid.** Image file name (a `.png` in `assets/sprite-sheets/`), width and height in pixels, cells in x and y, and a gap in pixels between cells. The cell size is derived, `(width - gap * (cells_x - 1)) / cells_x`, and a sheet whose numbers do not divide evenly is flagged in the panel rather than rounded.
- **A sprite is a name and two cells.** Start row and column, end row and column, counted from 1 and read in reading order. A range wraps onto the next row, so 13:19 to 14:2 on a sheet 20 cells wide is four cells across a row end. Rectangular ranges are not supported.
- **Named once, used by name.** An object with `render.type: sprite_sheet` stores a sheet name and a sprite name, plus its own `frames_per_second`, `loop` and `flip_x`. The sheet says what the frames are and the object says how it plays them.
- **Edited in a Sprites tab beside Object, Scene and Player.** An Add sheet section, a selector for existing sheets with their fields, a Cells view of the image, an Add sprite section and a selector for existing sprites. The "add" sections sit apart from the selectors so adding does not read as choosing.
- **The Cells view is the editor for ranges.** The image is drawn with a grid overlay, hovering names a cell's row and column, and dragging across cells sets a sprite's range (shift-click extends it). The range can also be typed as From and To row and column. A drag or shift-click is one undo step.
- **Undo is a typed command.** `SpriteSheetsChange {before, after}` holds whole-library snapshots and goes through `record_editor_command`, as `BackgroundChange` does. `WorldScene` applies it, so every scene type gets it.
- **Names are fixed once made.** There is no rename. Delete and add again.
- **Deleting is refused while something uses it.** The panel asks the scene (`Scene::sprite_sheet_users`) who uses a sheet or sprite, and a scene adds its own users to the answer. `WorldScene` lists the Player tab's state sprites as well as objects.
- **Missing references still load.** An object that names a sheet or sprite that is not in the library loads and draws the fallback box, and so does a sprite whose cells fall outside the image.
- **The limits are** 32 sheets, 256 sprites per sheet, 4096 px per side, 256 cells per axis, a gap of 0 to 64 and names of up to 32 characters with no control characters. Loading validates every field and rejects duplicate sheet names and duplicate sprite names within a sheet.
- **Each scene type's `reset_runtime_state()` clears or reseeds the library** for "New scene". The platformer reseeds it.
- **Images are the PNG files in `assets/sprite-sheets/`**, listed when the panel first needs them and each time the Image combo opens. A sheet's width and height are filled from the image when it is chosen and can be edited afterwards.
- **An image name is matched exactly, and case matters.** The `.png` extension is accepted in any case, and the name is stored and looked up as written, with no case folding. macOS and Windows ignore case by default and Linux does not, so a scene whose image name differs in case from the file loads on macOS and Windows but draws the fallback box on Linux. Choose the image from the panel's list to get the exact name. This is a known limit, not rejected at load.

### Why

A scene with a hero, three enemies and a coin from one image should define the sheet once, and each object should only choose "this sheet, that sprite". Scene-owned rather than asset-owned because there is no asset browser yet, and when assets arrive a sheet moves out of the scene while the object's reference stays a name. It has the same shape as the background for the same reasons. Ranges in reading order rather than rectangles or free-form lists because an animation is a sequence, and a range is two cells, easy to pick with a drag and easy to type. Whole-library snapshots for undo because a library is small enough that they cost nothing.

---

# Runtime decisions

## Animation plays from runtime state, and the platformer picks its sprite through an override

### Decision

An object with a sprite-sheet visual plays its sprite as a loop of frames. Which frame is showing is runtime state, not authored data.

- **Playback lives in `ObjectRuntimeState`.** `frame` and `frame_elapsed` hold where the animation is, and `flip_x` is a runtime mirror. None are saved or undoable, and every Stop and Reset starts again from frame 0.
- **The object controls the playing.** Its authored `frames_per_second` (0.1 to 60, default 8), `loop` and `flip_x` say how its sprite plays. A sprite of one frame, or one that cannot be found, stays on its first frame.
- **A pure function does the stepping.** `advance_animation(state, frame_count, fps, loop, dt)` takes plain data, and `advance_sprite_animations` calls it for each active object. A frame hitch steps several frames, and a non-looping animation stops on its last frame. It runs once per update after the scene's own update, and only while playing.
- **The drawn mirror is the authored flip XOR the runtime flip.** The platformer sets the runtime flip from the way the player faces, so a player running left is mirrored without the authored `flip_x` changing. The art is assumed to face right.
- **The sprite shown can be overridden at runtime through `runtime.sprite_sheet_override`.** `GameObject::active_sprite_sheet()` is the one place that says what to draw and play, the override if set and the authored sprite-sheet visual otherwise. The renderer and the animation step both use it.
- **Superseded: the platformer's four animation slots.** The platformer used to own four slots (idle, run, jump and fall) in `PlatformerSettings::animations`, saved under `platformer: animations:`, edited in an Animation section of the Scene tab, and written into the override by its own behaviour each tick. They are replaced by player states and state bindings: every scene type's player reports named states, the Player tab binds a sprite to each state, and the framework writes the override. See "Events, states and reactions are defined in code and bound in one scene-level table". The platformer's state rules (in the air, rising is jumping and anything else is falling; on the ground, a horizontal speed above 1 is running) now live in `platformer_states::player_state`, still a pure function with the threshold as a constant.
- **What still holds from the slots:** a state with no sheet or sprite leaves the object's own look, a state change restarts the frames, two states that share a sprite keep playing it, and the override is cleared whenever the scene is rebuilt. A new platformer scene is still seeded with a `kenney` sheet over `assets/sprite-sheets/monochrome_tilemap_transparent.png` (20 by 20 cells of 16 px with a 1 px gap) and four sprites in row 13: idle 13:1, run 13:1 to 13:6 at 12 fps, jump 13:5 and fall 13:6, now bound as the sprites of its four states.

### Why

The frame is runtime state because it changes every tick and means nothing while Stopped. If it were authored, every tick would dirty the scene and fill the undo history. The flip and the sprite are runtime fields rather than writes to authored `flip_x` and `render`, because those are what the author set and what is saved, and a behaviour that edited them would dirty the scene and need restoring on Stop. The state is a pure function so it can be tested without a scene. A new scene is seeded because the point of it is that it works. The reason the platformer's slots were scene settings, that only the platformer knew the player had four states, went when every scene type's player gained states of its own.

---

## Runtime objects are not authored objects

### Decision

Runtime-created objects (bullets, generated enemies, temporary effects) are treated differently from authored scene objects. They are not persisted, not renameable or cloneable by default, may be visible through debug overlays, and are selectable only if an explicit debug mode allows it.

### Why

They should not become editor-authored content by accident. The distinction matters for save/load, undo/redo, selection, inspector behaviour and future editor tools.

---

## Events, states and reactions are defined in code and bound in one scene-level table

### Decision

What can happen is decided in code, and what happens in response is decided in the editor. An event runs a list of reactions and forgets them. The built form of this is described step by step in [docs/EVENTS_PLAN.md](docs/EVENTS_PLAN.md).

- **Code defines the events and the states.** Each scene type lists its events and the states of its player as static descriptors, the same shape as `ObjectConcept` and `SceneDescriptor`, with no dynamic registration. A descriptor has an id, a label and an owner (the concept it is about, or `scene`, or the scene type), and an event also says whether it has a subject. A scene type names its player concept. Event ids are `<owner>.<name>`, state ids are `<owner>.<set>.<name>`, the scene file stores the ids, and nothing parses one: owners contain dots, so the descriptor's owner field is the only source of grouping.
- **Only what a scene type really emits exists.** There are no generic events such as "any object was touched", so every row the editor shows can fire. Every world scene lists `scene.started` (`Scene:Start`), emitted when play begins from Stopped and on Reset, and not when resuming from Pause.
- **The bindings are one scene-level table.** `EventBindingLibrary` is held on `SceneState` beside the background and the sprite sheets, saved under `events:` as a `states:` list and an `events:` list, and kept out of the authored store. Undo is `EventBindingsChange`, whole-library before and after snapshots through `record_editor_command`, as `BackgroundChange` and `SpriteSheetsChange` do it. Limits are 64 state bindings, 64 event bindings, 8 reactions in a list and 96 characters in an id. Bindings are not per object, so artillery's two tanks share theirs.
- **An event about a runtime object names its concept and has no subject.** A bullet or a spawned enemy is a runtime object with nothing authored to hang a binding on, and the shooter removes a destroyed enemy in the same update. Only authored objects, the player and the tanks, are subjects.
- **Everything lasting on the player is a first-class state.** A state is a named condition within a set, and a set holds one state at a time (the platformer's movement set is Idle, Running, Jumping and Falling). A moment with no duration, such as hit, fired or destroyed, is an event. A behaviour works out the state each tick with a pure function and reports it, and the framework compares it with the state held in `ObjectRuntimeState`, then emits the old state's Stop and the new state's Start into the same queue as ordinary events. Nobody emits those by hand, and the first report after Stop or Reset is recorded silently. Artillery reports twice a tick, after the controls and again after the projectile, so a shot that ends in the tick it was fired still starts and stops its state.
- **A state has a sprite and two hooks.** The sprite is held for as long as the state lasts, and the framework writes it into `sprite_sheet_override` after the scene's update. The hooks run when the state starts and when it stops.
- **A reaction is one of a closed set in a `std::variant`.** Fade background, Play sound, Flash screen, Fade screen, Shake screen and Play animation. Each is a struct with a scene-file form that is validated and clamped on load, an executor, a widget and a Test button. A missing alternative in a `std::visit` is a compile error, so adding a reaction cannot be half done. A reaction acts on the event's subject, on the scene or on the screen, never on an object picked by hand, and one that needs a subject (Play animation) is offered only on state hooks and on events about an authored object.
- **Reactions are fire and forget.** They run in order and are forgotten. There are no conditions, variables, counters, chaining, delays or flow control. A reaction that repeats while a state lasts, or a looping sound that must stop when a state ends, is not fire and forget and is out.
- **The scene dispatches.** After its own update the scene turns the tick's events into reactions (`reactions_for_events` hands each reaction its event's subject and `apply_reaction` runs it), so a reaction obeys Pause, Stop and Reset. Play sound becomes a request that the scene holds until `App` collects it, so scene code never touches audio, and `AudioSystem` plays a sound by name and knows nothing about events.
- **Screen effects are runtime state in `WorldState`.** The background alpha, a screen fade, a flash and a shake are never saved, never undoable, and cleared by Stop and Reset, and the renderer reads them from the `SceneState` it already receives. A flash and a shake clear themselves, and the two fades hold their last value until Stop or Reset. A flash or screen fade has a Cover HUD checkbox, off by default, which draws the overlay under the camera-anchored objects so a damage flash leaves the HUD readable. A shake is a fixed function of how long it has run and offsets a copy of the camera the world is drawn with, so the HUD stays still.
- **A one-shot animation is runtime state on the object.** `ObjectRuntimeState::one_shot` wins over the state's sprite until it ends, even if the state changes, and is ignored while another is playing on that object.
- **Editing stays Stopped only.** A Test button on every reaction previews it while Stopped, a preview clears itself and is cleared by Play, Stop and Reset, and the Events tab lists the latest events as they fire. Test on a Play animation plays it on every object of the player's kind.
- **A sound is a WAV file in `assets/sound-effects/`, named by its file name.** The folder is scanned the way sheet images are, so a new sound needs no code change.
- **A missing reference warns and never crashes.** A binding that names a sound, sheet, sprite, event or state that is not there still loads, the panel flags it, and the dispatcher skips it.
- **Two tabs are filters on the owner.** The Player tab shows the player concept's states, sprites, hooks and events, and the Events tab shows the scene and everything else, with the latest events. A binding appears in exactly one of them. Selecting the player selects the Player tab.
- **New scenes are seeded to sound as they did before.** The four old hard-coded sound mappings are now bindings, and each scene type seeds them when a new scene is made.

### Why

An author should be able to say "when the player is hit, play this sound" without C++, while the code stays the authority on what can happen, so the panel never offers something that cannot run. Prune stays a sandbox that children can use, so the model is small: an event runs a list of reactions and forgets them, and conditions, variables and chaining would turn it into a scripting language. One scene-level table, rather than bindings on each object, because runtime objects have nothing to hang them on. States are first class because a sprite and two hooks hang off one idea, and deriving Start and Stop from a change of reported state means a scene cannot forget one or fire it twice. A closed `std::variant` rather than open registration for the same reason as `EditorCommandPayload`: the compiler finds every place a new reaction has to be handled. Whole-library snapshots are cheap and reuse the undo, dirty and Stopped machinery the sheets already have. The scene dispatches, not `App`, so reactions obey Pause, Stop and Reset and audio stays out of scene code.

Rejected: generic events for any object (rows that cannot fire), parsing ids into parts (owners contain dots), the state as flags the behaviour sets by hand (a scene could forget a Stop), per-object bindings (nothing authored on a bullet), the hard-coded mapping in `App` (the old baseline), events defined by the author (out of scope for now), and spawning an object as a reaction (it needs prefabs).

---

# Scene slice decisions

## Keep sample scenes focused and recognisable

### Decision

Keep Simple Shooter, Platformer and Artillery as focused proof slices rather than full games. Once the editor supports the required features, each may grow into a small, recognisable slice of a well-known game style, to demonstrate Prune rather than drive unrelated editor architecture. New gameplay should use tooling that already exists or is justified independently.

### Why

The samples exist to prove that one editor/runtime model supports meaningfully different game types. Full-game scope such as progression, menus and level systems would distract from the architecture. Small additions that improve family play or demo value are welcome.

---

## Do not add a fourth scene yet

### Decision

Do not add a fourth scene type until the three current ones have exposed and resolved the next shared boundaries. Improve the shared foundation first, use the three scenes as regression coverage, and treat new scene ideas as design notes.

### Why

The three scenes prove enough variety. The third exposed the next pressure points: editor input versus runtime input ownership, load transaction safety for scene-specific state, generated authored data, clearer authored/runtime object rules, and what belongs in `WorldScene`. Another scene would mostly multiply unresolved design pressure.

---

# Documentation decisions

## README should explain the direction, not every class

### Decision

Keep the README to project intent, a short current state, screenshots, a short build summary and links. Longer material lives in `docs/`: building, the feature list, architecture direction and the ready-for-users checklists.

### Why

The code is moving too quickly for heavy API documentation, and a long README hides the front door.

---

## NOTES.md is the active development plan

### Decision

Use `NOTES.md` for what I intend to work on next. Notes can be blunt, can contain temporary decisions and can change as the code proves or disproves assumptions.

---

## DECISIONS.md records decisions and a short reason for each

### Decision

Use this file for decisions, each with a short reason. README explains what Prune is, NOTES says what is next, and DECISIONS says which paths are being taken or deliberately avoided and why. Completed or replaced decisions are kept as one line each.

---

# Resolved and superseded decisions

- **Audio remains a code baseline until effects UI is designed.** Scenes emitted lightweight event ids and the app mapped them to hard-coded sounds, with no authored audio UI. Superseded by "Events, states and reactions are defined in code and bound in one scene-level table": the mappings are now bindings to a Play sound reaction, the audio system plays sounds by name and knows nothing about events, and new scenes are seeded with the old sounds. What carried over is the boundary: scene behaviour never calls audio playback directly, because that couples gameplay rules to playback, and it still does not know which sound file is used or whether audio is enabled. What went is the app's hard-coded id-to-sound map, and the baseline's wait for a reaction system, which is now built.
- **Object semantics before more scene types.** No third scene until object semantics were stronger. Resolved: Artillery was added once concept metadata was in place.
- **Undo/redo is deferred, not ignored.** Superseded by "Undo/redo through editor commands".
- **Simple transform gizmo first.** Start with move handles. Resolved: explicit Move, Scale and Rotate modes and undo/redo integration followed.
- **Scale before rotate.** Defer Rotate until rendering, collision, persistence and editor rules could support it. Resolved: see "Rotated objects collide as oriented rectangles; picking and outlines use the bounding box".
- **Third scene should be artillery/tank, not card game.** Resolved: Artillery was added. A card-game slice remains a possible direction once non-world, UI-heavy scene types become a deliberate focus.
