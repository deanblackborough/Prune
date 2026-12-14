# Prune decisions

This file records decisions (ADR) that I have made for Prune. 

When creating something it is easy to get swept up in the latest and greatest and/or try to do it all. This document is to ground me and remind why I made certain choices early on.

The aim is to explain:

- what Prune is deliberately doing
- what Prune is deliberately not doing
- what has been considered and deferred
- what would need to change before revisiting a decision

Active decisions are grouped by area. Decisions that have been completed or replaced are retained at the bottom under "Resolved and superseded decisions" so their original rationale is not lost.

# Project lifecycle decisions

## Save compatibility decision

### Decision

Existing `.yml` scene files are allowed to break during this phase.

### Why

The object model, scene descriptors, behaviour ids, concept metadata, and scene-specific save data are still very much being designed and shaped, I don't know what I want the final save form to look like yet, it is not worth the effort to maintain compatibility with a save format that is still being designed.

Whilst I am still very obviously in alpha and soon 0.x.x territory I don't want to feel locked into a save format designed when one scene existed and all you could do was move a box around.

### Consequences

- Save files are not a public contract yet.
- Scene files can be regenerated when the model changes.

### Revisit when

- The scene-type model has settled.
- The core idea has been proven by multiple scenes.
- The core idea has been proven with multiple editor tools.
- The project has users who need save compatibility.
- I release a beta or stable version.

---

# Technology decisions

## C++23

### Decision

Use C++23.

### Why

Prune is partly a C++ learning and portfolio project. C++23 was the latest published standard when I started the project.

---

## SDL2

### Decision

Use SDL2 for windowing, input, and the basic runtime foundation.

### Why

SDL is mature, widely used, cross-platform, and low-level enough that Prune still owns its editor/runtime architecture.

It gives Prune a practical base without becoming the product itself.

### Why not SDL3 yet

SDL3 may be the future direction, but SDL2 is currently sufficient for what Prune is doing and has already proven itself in the project.

I will think about migrating to SDL3 when there is something which is not possible with SDL2.

### Why not Raylib

Raylib is excellent and I have been looking at it and playing with it for a while.

Prune is not a game, it is about building a live editor/runtime where scene types own their own tools, inspectors, object semantics, and workflow.

Raylib is deliberately higher-level and friendlier. That is a strength, but it would hide or reshape some of the editor/runtime boundary work that Prune is trying to explore.

Also, the current stack already works well with Dear ImGui and SDL2.

### Why not SFML

SFML is a reasonable 2D multimedia library, but SDL is the more obvious fit for a low-level, cross-platform editor/runtime foundation with mature ecosystem usage.

Prune does not need a friendlier 2D abstraction layer at this stage. It needs control over viewport, input, rendering integration, and editor/runtime boundaries.

---

## SDL2_image

### Decision

Use SDL2_image for loading basic image assets.

### Why

Prune needs simple sprite support without building an asset pipeline yet.

SDL2_image is enough for loading PNGs and proving rectangle/sprite rendering inside the editor/runtime.

### Why not build a custom asset pipeline now

A custom asset pipeline would be premature. The current goal is proving scene types, object semantics, tooling, and save/load boundaries.

### Revisit when

- Sprite/resource handling becomes painful.
- Asset references need validation, packaging, previews, or import rules.
- The editor needs a real resource browser.

---

## SDL2_ttf

### Decision

Use SDL2_ttf to draw text. A string is rendered to a surface with FreeType, uploaded as a texture and drawn through the same `SDL_Renderer` as rectangles and sprites.

Fonts are TrueType files in `assets/fonts`, looked up by key through a `fonts` table (key, path, label) in the same shape as the sprite and background tables. Two ship today: `game` (Irish Grover, Apache 2.0) and `debug` (JetBrains Mono NL, SIL OFL 1.1). Each sits beside its licence file.

### Why

Text needs to scale to any size, be anti-aliased, cover accented Latin text, and sit in the scene between objects in z order. SDL2_ttf does that with no new rendering path, it is the same family as SDL2 and SDL2_image, and it installs the same way (the vcpkg port `sdl2-ttf` on Windows, `libsdl2-ttf-dev` on Linux). Its only real dependency is FreeType.

The version is not the same everywhere. vcpkg's port at the pinned baseline is 2.24.0 and Ubuntu 24.04 ships 2.22.0. Prune only calls `TTF_Init`, `TTF_Quit`, `TTF_OpenFont`, `TTF_CloseFont`, `TTF_MeasureUTF8` and `TTF_RenderUTF8_Blended`, which exist in both, and CI builds against both.

### Why not a bitmap font

A bitmap font adds no dependency and matches the pixel-art sprites, but every size and every glyph has to be drawn by hand. That is the wrong trade for a tool where children type whatever they like.

### Why not Dear ImGui's font renderer

ImGui draws through its own draw lists over the whole window, not into the scene's render target. Its text could not sit between world objects in z order or scroll and zoom with the camera.

### Why not MSDF

Multi-channel signed distance field atlases scale crisply with no re-rasterising and make outlines and glows cheap, but they are drawn by a fragment shader, and SDL2's 2D renderer cannot run custom shaders. Doing it properly means leaving `SDL_Renderer` for text (raw OpenGL, or a move to SDL3's GPU rendering), an offline atlas generator, and our own layout and kerning. That is far more than the first text feature needs.

The saved fields (string, font key, size, colour) are the same either way, so moving later would not change scene files.

### Revisit when

- Prune moves to a shader-capable renderer, which would make MSDF worth a look.
- Text needs wrapping, outline or shadow, fallback fonts, or complex shaping. SDL2_ttf has outline support, and HarfBuzz is an optional feature of the port.
- The asset browser replaces the hard-coded `fonts` table, or a font needs its own minimum size. The click-through found the Game font readable down to size 8 and the Debug font down to about 5.
- Ubuntu's packaged version lags far enough that a call Prune needs is missing.

---

## Dear ImGui

### Decision

Use Dear ImGui for the editor UI.

### Why

Dear ImGui is a strong fit for developer tools, debug interfaces, inspectors, overlays, and fast iteration.

Prune needs to evolve UI quickly while the architecture is still moving. Immediate-mode UI supports that.

### Why not Qt

Qt is powerful, but it would make Prune feel more like a desktop application framework project rather than a live game editor/runtime prototype.

### Why not a web UI

A web UI would add process, rendering, input, and integration complexity that distracts from the core idea.

Prune's value is in the live editor/runtime boundary, not in proving browser-based tooling.

### Why not write a custom UI toolkit

That would be a separate project.

Prune needs editor tooling, not a UI framework. I want to focus on the game tools and how the editor works rather than building a UI library when ImGui already exists and is widely used for game tooling.

### Revisit when

- ImGui goes away, so realistically never.
- I outgrow ImGui, so realistically never.

---

## yaml-cpp / YAML save files

### Decision

Use YAML through yaml-cpp for scene save/load.

### Why

YAML is readable, easy to inspect during development, and useful while the scene model is still evolving.

Human-readable files make save/load debugging easier.

### Why not binary

Binary saves would be premature at this stage and make debugging everything that much harder for no real gain.

### Why not JSON

JSON would work and is often the default choice in web development. For Prune, YAML is a better fit because the scene files remain approachable and easy to inspect.

### Revisit when

- Save files become a stable compatibility contract.
- The format needs versioning/migrations.
- Load performance or file size becomes a real issue.
- I start shipping Prune as a product and need a more opaque format for save files.

---

## CMake

### Decision

Use CMake.

### Why

CMake is the practical default for C++ projects, works with Visual Studio, supports vcpkg integration, and is familiar to C++ tooling ecosystems.

### Why not project files only

Visual Studio project files would make the project less portable and less credible as a C++ open-source project.

### Revisit when

- CMake no longer supports the required toolchains or dependency workflow effectively.

---

## vcpkg

### Decision

Use vcpkg for dependencies.

### Why

vcpkg is practical on Windows, works well with CMake, and keeps dependency setup repeatable.

### Why not vendoring everything

Vendoring dependencies would add repository noise and maintenance work.

### Why not manually installed libraries

Manual dependency setup is fragile and makes the project less approachable.

### Revisit when

- Dependency setup becomes a major contributor friction point.
- CI/build packaging requires a different approach.
- An expert contributor comes along and offers to set up and explain a different and better approach to dependencies.

---

# Architecture decisions

## Not using an ECS / EnTT right now

### Decision

Do not use an ECS yet. Do not add EnTT yet.

### Why

EnTT is a strong C++ ECS library, and I used it in an earlier version of Prune. However, Prune does not currently need an ECS.

The current problem is not high-volume entity processing. The current problem is editor/runtime semantics:

- What is this object?
- Is it authored or runtime-created?
- Is it selectable?
- Is it editable?
- Is it persistent?
- Which scene systems are allowed to manipulate it?
- How should the inspector describe it?
- Should it appear in normal editor tooling?

An ECS would not answer those questions by itself. It could even make the current design harder to understand by adding another abstraction before the editor model has settled.

### Why this is not anti-ECS

This is not a claim that ECS is bad.

It is a sequencing decision.

Prune needs explicit object semantics and editor behaviour before it needs a data-oriented entity architecture.

### Revisit when

- There are many runtime objects.
- Behaviour composition becomes difficult with the current model.
- Multiple scene types need shared systems operating over large object sets.
- The editor semantics are stable enough that an ECS would support them rather than obscure them.

---

## WorldScene as the shared scene base

### Decision

Keep `WorldScene` as the shared foundation for world-style scenes.

### Why

The second scene type proved that scenes need a common shell but still need scene-specific behaviour.

`WorldScene` is the current host for shared viewport, camera, object manager, grid, render/update flow, selection, and generic scene editing.

### Why not make every scene fully standalone

That would duplicate editor shell behaviour and make it harder to prove Prune's core idea, that multiple scene types can coexist without a conditional mess.

### Why not make the base class too powerful

If `WorldScene` absorbs too much scene-specific behaviour, it becomes the conditional mess Prune is trying to avoid.

### Revisit when

- A third scene exposes shared behaviour that genuinely belongs in the base.
- A non-world scene type appears and does not fit `WorldScene`.

---

## Scene types own what makes them different

### Decision

A scene type should only need to define what makes it different.

Scene-specific code should own:

- object roles
- behaviour rules
- default object layout
- runtime state/options
- scene-specific inspector sections
- scene-specific creation actions
- scene-specific save data

### Why

This is the central Prune idea.

The shared editor shell should provide enough infrastructure that new scene types do not reimplement generic editor mechanics.

### Consequences

- Some duplication is acceptable until two or more scenes prove the shared shape.
- Do not abstract something just because it appears twice.
- Do abstract something when the scene-specific difference is clear and the shared part is stable.

---

## Scene-owned player controllers

### Decision

Player/controller behaviour belongs to the scene that defines the player rules.

The shared scene layer should not contain a generic `PlayerController` unless multiple scenes genuinely converge on the same control model.

### Why

The current scenes have different control needs:

- Simple Shooter uses top-down movement and firing.
- Platformer uses gravity, jumping, and grounded state.
- Artillery uses turn-based aim, power, and firing.

A shared controller at this stage would either be misleading or would grow conditionals for unrelated game types.

### Consequences

- Scene-specific controllers live with the scene-specific behaviour and state.
- Shared input helpers can still be introduced later if duplication appears.
- Future scenes should not reach into a generic controller by default.

### Revisit when

- At least two scene types need the same input-to-motion translation.
- The shared behaviour can be named without hiding scene-specific rules.

---

## ObjectConcept rather than full plugin API

### Decision

Introduce a small shared object concept description type.

Example direction:

```cpp
struct ObjectConcept {
    std::string_view id;
    std::string_view label;
    std::string_view purpose;
    std::string_view collision_rule;
    bool runtime_only = false;
    bool selectable = true;
    bool editable = true;
};
```

### Why

The editor needs to understand what an object means in the active scene.

A small concept description gives the inspector, outliner, overlays, and future tools a shared language without turning Prune into a plugin framework.

### Why not a plugin API now

A plugin API would freeze too much too early. Prune is not ready to define that public extension boundary.

### Revisit when

- Third-party scene types become a realistic goal.
- The internal scene API stops changing rapidly.
- There is a real example of an external scene type being built outside the main repo.

---

## SceneDescriptor rather than dynamic plugin registration

### Decision

Use static scene descriptors before any dynamic registration/plugin system.

A descriptor can identify:

- scene type enum
- scene id
- label
- default file path
- description

### Why

The UI, factory, save/load, and docs need a shared way to talk about available scene types.

A static descriptor list is enough for now.

### Why not plugin registration

Dynamic registration would imply a public extension model that Prune does not have yet.

### Revisit when

- Scene types are stable.
- Adding scenes outside the core codebase becomes a priority.
- The project needs optional scene modules.

---

## Scene-specific serializers stay

### Decision

Keep scene-specific serializers.

### Why

Scene types own scene-specific data.

Generic serialization should cover shared object/state data. Scene-specific serializers should cover scene-specific options, defaults, and runtime-relevant authored data.

### Why not one generic serializer

A fully generic serializer would either miss scene meaning or become filled with scene-specific conditionals.

### Revisit when

- The common save/load wrapper is stable.
- Scene-specific save data follows a repeated enough shape to justify a helper.

---

## Authored state is authoritative; the live world is a projection of it

### Decision

The authored store holds the editor-authored *objects* that get saved; it is the single source
of truth for persistent object data. Scene settings (gravity, speeds, cooldowns, ...) are a
separate persisted source of truth: each scene owns its settings struct directly and saves it
through its own serializer, kept in sync with undo/redo via `SceneSettingsChange` commands
rather than living in the authored store.

The live world — what actually runs when the scene plays — is rebuilt from the authored store
(and the scene's settings struct) on load, on reset, and on Stop. A fresh edit (inspector,
drag/scale, scene-settings slider, object creation) mutates the live world directly and then
syncs that change into the authored store via `record_editor_command`; undo and redo replay a
command's stored snapshot into both. The authored store (or settings struct) is never edited on
its own expecting the live world to follow — only load, reset, and Stop rebuild the live world
from them.

Editing authored fields (inspector, drag/scale, scene-settings sliders) is only possible while
the scene is **Stopped**: the live world is rebuilt from the authored baseline and held paused.
**Play** runs the simulation from wherever it currently is; **Pause** freezes exactly the current
frame without restoring the baseline or enabling editing; **Reset** rebuilds from the baseline
and starts playing. A freshly created or loaded scene starts Stopped.

Everything that exists only for the editor UI rather than the simulation — selection, dirty
state, undo/redo history, the active tool, the viewport, debug-overlay toggles, both camera
poses — is editor/session state, not authored data, and does not live in the save file. One
named exception: `SceneOptions::highlight_selected` is a persisted per-scene editor preference
and is saved/loaded by `SceneSerializer`; grid options and debug-overlay toggles are not.

Selection, dirty state, undo/redo history, the active tool, the viewport, and debug-overlay
toggles are kept out of the narrower view passed to runtime/behaviour code. Camera access was
not folded into that split in this pass: `PlatformerBehaviour` and `SimpleShooterBehaviour`
still take `SceneCamera&` directly today. Closing that gap is tracked as a follow-up, not implied
by this decision.

### Why

Before this, `WorldScene` kept a live object collection and a separate authored collection and
interpreted every command twice to keep them in sync by hand. Worse, scene settings (gravity,
speeds, cooldowns) were mutated directly by tooling widgets and never passed through commands,
dirty tracking, or undo/redo at all — editing a setting, pausing, and saving could silently
persist `paused: true`, because nothing distinguished "authored" from "whatever the live struct
currently holds."

Gating authored edits to Stopped removes the hard alternative (reconciling an edit made to a
mid-play, already-diverged live object back into the authored store) entirely: there is no
diverged state to reconcile, because editing never targets live state directly.

### Consequences

- Camera state (both editor pose and game framing), grid snapping, the active selection, debug
  overlays, and the active tool never appear in a save file. Scenes re-establish their game
  camera framing from the factory/`restore_defaults` logic on both `new_scene` and load, not
  from the file.
- Selection lives in a dedicated `EditorSelection`, paired with the live world, never with
  `GameObjectManager` itself and never with the authored store.
- A scene must be Stopped before its authored fields are editable; Play and Pause never unlock
  editing.
- Loading an old save file that still has the removed keys (old camera/selection/overlay
  sections) must not error — unknown keys are ignored rather than rejected.

### Revisit when

- A feature genuinely needs editing to work while the simulation keeps running (this has not
  come up and is not expected to).

---

## Runtime state has one home on `GameObject`, and the authored store never holds it

### Decision

Every field on `GameObject` is one of three kinds:

- **Authored.** Saved, snapshotted by editor commands, and held by the authored store: `identity`,
  `semantics`, `transform`, `size`, `collision`, `render`, `editor`, `behaviour` and `lifecycle.active`.
- **Authored, but changed while the scene runs.** `transform` and `lifecycle.active` are the main
  ones: the platformer moves the player, and a projectile hit clears `active`. The saved value is
  the starting value. The live copy is allowed to drift, and Stop and Reset rebuild it from the
  authored store (see "Authored state is authoritative"). Nothing extra is needed for these.
- **Runtime state.** Lives in `GameObject::runtime` (`ObjectRuntimeState`): `velocity`, `facing`,
  `lifetime_remaining`, and the animation fields `frame`, `frame_elapsed`, `flip_x` and
  `sprite_sheet_override` (see "Animation plays from runtime state, and the platformer picks its
  sprite through an override"). It exists only in the live world, is never saved, and a loaded
  object starts with the defaults.

New per-object runtime state (a bound text string) goes into `ObjectRuntimeState`, never in as a
loose field on `GameObject`.

`AuthoredStore` resets `runtime` on every object it stores, both when it captures the live world and
when it applies a command's snapshot in either direction.

The old `RuntimeData` struct was renamed `ObjectBehaviour` (`behaviour.persistent` and
`behaviour.id`). It was authored data, written under the `runtime:` key of a saved object, and the
name made it look like the opposite. The YAML key is unchanged.

### Why

Before this, "runtime state never reaches the authored store" was true only because editing is gated
to Stopped, where those fields are at their defaults. Nothing in the structure said so, and `motion`,
`lifecycle.remaining` and the authored fields all sat side by side. Animated sprites are the first
feature to add per-object state that must not be saved, undone or captured in the baseline, so the
boundary had to be named and enforced first.

A separate `AuthoredObject` type, a side table keyed by object id, and an ECS were all considered.
Each would touch most of the 150 or so places that read or write these fields, and none is needed
while `ObjectRuntimeState` stays a handful of plain values copied along with the object.

### Consequences

- `GameObject` is still copied whole, which keeps commands, the manager and the store simple.
  Command snapshots may carry runtime state; the store strips it at the boundary instead of every
  command constructor doing so.
- Undo and redo replay a snapshot into the live world as it is. While Stopped, runtime state is at
  its defaults, so nothing is lost.
- `authored_store_tests.cpp` covers capture, create, change, delete and the batch forms.

### Revisit when

- Runtime state gets large or needs a lifetime separate from its object, for example solid letters
  generated from a string. A side table keyed by id, or a runtime-only world, would then be the
  next step.
- Editing while the scene runs ever becomes a goal, since this relies on the Stopped gate.

---

## `EditorCommand` carries typed payloads, not a type enum plus optional fields

### Decision

`EditorCommand` holds a `std::variant` of small payload structs (`ObjectChange`, `ObjectCreate`,
`ObjectDelete`, `ObjectsChange`, `ObjectsDelete`, `ViewportChange`, `SceneSettingsChange`,
`BackgroundChange`), not an
`EditorCommandType` enum plus a bag of `std::optional`/`std::vector` fields whose validity
depended on the enum value.

### Why

The enum-plus-bag shape let a command like `{ .type = MoveViewport, .before_object = obj }`
compile while being meaningless, and roughly nine of fourteen command types carried exactly the
same two fields (`before`/`after` object) and differed only in a label and which switch-case ran.
Every new object-editing feature (rotation, future property edits) was another type to add to
every switch. A typed payload lets most new edits reuse `ObjectChange` as-is — they add a label,
not a type.

### Consequences

- Consumers `std::visit` (or `std::get_if`) the payload instead of switching on a type tag.
- History labels describe the operation for the UI; they do not drive replay. "Change colour"
  and "Move" are both an `ObjectChange`.
- Rotation landed as a label plus reuse of `ObjectChange`, not a new payload type, and other
  per-object edits are expected to follow the same route.
- The scene background did get its own payload, `BackgroundChange`: it is scene-wide rather than
  per-object, and `SceneSettingsChange` would have needed every scene type to implement a
  snapshot hook for it (see "Scene backgrounds are scene-wide authored data").

### Revisit when

- A genuinely new *shape* of edit appears that doesn't fit the existing payload set (not just a
  new object field).

---

## Editor presentation is structurally separated from runtime/scene code

### Decision

`Scene`/`WorldScene` and scene behaviour never depend on Dear ImGui or on anything under
`tooling/`. Each scene's ImGui-facing tools, inspector sections, and overlays live in a matching
`SceneEditor` subclass (`PlatformerEditor`, `SimpleShooterEditor`, `ArtilleryEditor`) that the
editor shell constructs through a small explicit factory, mirroring `SceneFactory`. The build
mirrors this: `prune_runtime` (scene/behaviour/editor-command code, no ImGui) and `prune_editor`
(tooling, scene editors, Dear ImGui) are separate CMake targets, and `prune_editor` is the only
one that links ImGui. `Prune` is a thin executable linking both; `PruneTests` links only
`prune_runtime`.

### Why

A single `add_executable` could not reject a runtime file that happened to include ImGui or a
`tooling/` header, so "runtime must not depend on editor presentation" was documentation, not
something that could fail a build. Splitting the classes first, then the build targets, turns
that rule into a compile error (a stray ImGui include inside `prune_runtime` fails to find the
header) rather than something to catch in review.

### Consequences

- `prune_runtime` has zero ImGui symbols (checked directly: `nm libprune_runtime.a | grep -i
  imgui` is empty).
- The test binary builds and runs without touching ImGui or SDL rendering at all, which is what
  a scripted headless sanitizer run needs.
- A native or WebAssembly playable export only needs `prune_runtime`, not the whole editor.
- Adding a file to the wrong CMake list is still possible, but it fails loudly on the next build
  rather than silently compiling.

### Revisit when

- A playable-export or headless-sanitizer feature is actually built and needs more than this
  (e.g. a dedicated headless/smoke entry point).

---

## GameObjectId is the durable handle, GameObject* is frame-local

### Status

Formalises a rule the authoring-model refactor already implements. This entry documents why the
rule exists, not a new design choice.

### Decision

`GameObjectId` is the only identity that may be held across a frame, a command, undo/redo,
reset, or scene load. A `GameObject*`/`GameObject&` obtained from `GameObjectManager::get_by_id`
(or `objects()`, or `EditorSelection::selected_object()`, etc.) is valid only for the immediate
operation that fetched it and must never be stored in a member variable, captured in a lambda
that outlives the current call, or dereferenced again after any call that can mutate the object
collection.

### Why

`GameObjectManager` stores objects in a plain `std::vector<GameObject>`. `create_object` calls
`push_back`, which can reallocate and invalidate every existing pointer/reference into the
vector. The various `remove_*` methods use the erase-remove idiom, which invalidates pointers
from the erased element onward. On top of that, `WorldScene::enter_stopped_state()` and
`record_editor_command`/`undo_editor_command`/`redo_editor_command` can wholesale-replace the
live `GameObjectManager` from the authored store, which invalidates every pointer into the old
storage outright.

This is why every call site that needs to touch an object again after one of those operations
re-fetches it with `get_by_id(id)` rather than reusing a pointer from before, and why
`EditorCommand` payloads hold `GameObject` by value, never by pointer: the inspector/tooling
pattern is capture `before` as a value copy, mutate the live object through its (short-lived)
pointer, then record a command carrying value copies.

### Consequences

- Never cache a `GameObject*`/`GameObject&` past the current operation. If something needs to
  refer to an object "later," store its `GameObjectId` and re-resolve it each time.
- `EditorCommand` payloads, drag-state snapshots, and anything else that needs to survive past
  the current call hold `GameObject` by value.
- A pointer from `get_by_id` is safe to use immediately, and across calls that are known not to
  mutate `GameObjectManager`'s storage, but never across `record_editor_command`,
  `undo_editor_command`, `redo_editor_command`, `reset_runtime`, `stop_runtime`, or scene
  load/save.

### Revisit when

- `GameObjectManager`'s storage changes to something pointer-stable (a slot map, a node-based
  container). Even then, `GameObjectId` would likely stay the preferred API for clarity; this
  would only relax the "pointers are frame-local" restriction, not remove the id.

---

# Tooling decisions

## Editor tooling before more complete games

### Decision

Prioritise everyday editor tooling before expanding the sample scenes into larger games.

### Why

Prune's value is the editor/runtime model, not the complexity of the sample games. The samples are proof slices; building a complete game with Prune is a much later goal.

More gameplay does not by itself prove Prune's core idea. Until the editor is ready, a separate game project is better served by an established engine such as Godot or Unreal.

### Consequences

- Prioritise workflows that make authored scenes easier to create, understand, and maintain.
- Expand sample gameplay when it demonstrates existing tooling or creates justified pressure for a shared editor feature.
- Do not treat sample-game content as a substitute for strengthening the editor/runtime boundary.

### Revisit when

The editor has enough tooling to make the slices feel buildable rather than merely inspectable.

---

## Debug overlays before visual polish

### Decision

Prioritise debug overlays before broad visual polish.

### Why

Debug overlays directly prove scene/object semantics:

- collision bounds
- runtime object markers
- role labels
- selected object outlines

They also make screenshots and demos easier to understand.

### Revisit when

The project needs presentation polish for a release/demo video.

---

## Undo/redo through editor commands

### Decision

Undo/redo should be built on an editor command/change model, not as one-off reversal logic inside individual tools.

### Why

Prune is becoming a live editor surface. Movement, creation, deletion, duplication, renaming, sprite changes, and inspector edits all need the same history rules.

If undo/redo is bolted into each feature separately, the project will accumulate inconsistent edge cases quickly.

### Consequences

- The first undo/redo implementation should be editor-only.
- Runtime/gameplay events should not enter editor history.
- Commands should be recorded when an edit is committed, not every frame of a drag.

### Revisit when

- Runtime recording, replay, or gameplay rewind becomes a deliberate feature.
- Multi-scene editing exists.
- Save/load history restoration becomes important.

---

## Keep editor command history unbounded for now

### Decision

Do not add a command-count or memory limit to editor undo/redo history yet. Treat a bounded history policy as known future work rather than clearing history during normal saves.

### Why

Editor commands retain before/after object snapshots so undo and redo can restore committed authored changes. This means command history can grow throughout a long editing session, especially when commands affect multiple objects.

Current scenes and editing sessions are small enough that there is no measured memory problem. Choosing an arbitrary limit now would add policy and UI behaviour without evidence for the right boundary. Clearing history on save would also make saving unexpectedly remove useful undo state.

The separate authored runtime-reset baseline is not an accumulating history: it keeps one current copy of each authored object. The unbounded growth risk belongs to editor command history.

### Consequences

- Saving a scene does not clear undo/redo history.
- Command history may consume increasing memory during a very long editing session.
- No command-count or memory-budget setting is exposed yet.
- A future limit should preserve predictable undo behaviour and should not be tied implicitly to Save.

### Revisit when

- Memory growth becomes measurable during realistic editing sessions.
- Scenes or command snapshots become substantially larger.
- Long-running editor sessions become a normal workflow.
- A clear command-count limit, memory budget, or history-compaction policy can be chosen from evidence.

---

## Defer grouped inspector edit actions

### Decision

Implement basic group support for move and delete, but defer grouped inspector/property edits.

### Why

Grouped editor commands are now supported for multi-selection move and delete, because those actions need to undo and redo atomically as a single user action.

Grouped inspector/property edits introduce additional UI and command-history complexity:

- Mixed values need clear inspector behaviour.
- Partial edits need explicit rules.
- Command history must describe grouped edits accurately.
- Undo/redo must restore all affected objects as one atomic command.

For now, the inspector continues to edit the active selected object only. Multi-object mutation is limited to viewport movement and deletion.

### Revisit when

The tools and command-history model have been stable through normal multi-selection use, and the expected behaviour for mixed values and partial edits is clear.

---

## Explicit editor tool mode state

### Decision

Use explicit generic editor tool modes rather than inferring editor behaviour from whichever viewport handle was clicked.

### Why

Selection, movement, and scaling have different interaction rules. Explicit modes make the active behaviour visible to the user and give viewport input, tooling UI, and command history one shared source of truth.

### Consequences

- Select, Move, Scale, and Rotate are explicit modes.
- The active tool is transient editor state and is not saved into scene files.
- New tools need their own interaction rules and undo labels before being added.

### Revisit when

- A scene-specific tool needs to coexist with the generic modes.
- Tool shortcuts or temporary tool overrides are introduced.

---

## Godot-style sparse z-index for authored render order

### Decision

Give authored objects a single `int z_index` render-order field, modelled on Godot:

- Default `0`. Most objects are never touched.
- Higher `z_index` renders later, so it draws on top.
- Equal `z_index` falls back to existing insertion/authoring order (`stable_sort`).
- No compaction, no normalisation, no gap management. The value is whatever the user set.
- It is a render concern only. It does not affect collision, picking, or bounds.
- There is no clamp or range limit; the stored value is whatever the user set.
- Runtime-only objects ignore `z_index` entirely and always render above all authored objects, in spawn order.

Editing is a plain integer field plus `+1` / `-1` step buttons in the inspector Render section, recorded as a `ChangeObjectZIndex` editor command that participates in dirty state, undo/redo, and the authored baseline like any other single-object property edit. The `+1` / `-1` buttons adjust the raw `z_index` value by one and nothing else. They do not inspect other objects or swap with the nearest one in render order, so a single press changes visible ordering only when the new value crosses another object's `z_index`.

### Why

The common need is small: usually just "the player draws in front of that platform". A sparse integer that stays at `0` for almost everything matches how people already think about Godot's `z_index`, and keeps the mental model tiny.

A dense compacted order-key (0..N-1 rewritten on every reorder) was rejected: it makes every reorder touch many objects, complicates undo, and buys nothing when the real use is nudging one or two objects.

A full layer system (named layers, separate render/collision layers) was rejected as out of scope for this phase. `z_index` is deliberately the smallest thing that makes render order authorable.

Keeping runtime objects always-on-top preserves the authored/runtime split (see "Runtime objects are not authored objects") and stays deterministic without extra bookkeeping during play.

### Consequences

- `RenderData` carries `z_index`; it serialises under `render.z_index` and is read as optional (missing means `0`), so older scene files load unchanged.
- Scene factories set `z_index` only where layering matters (player/tanks above terrain and platforms); everything else stays `0`.
- The scene renderer builds a per-frame sorted draw list: authored objects by `z_index` (stable, so equal values keep authoring order), then runtime objects in spawn order. Object counts are small; a cached list is a later optimisation if it is ever needed.
- Multi-selection reorder, To-Front/To-Back, and neighbour-relative ordering are not implemented yet.

### Revisit when

- Scenes need grouped layers, or separate render and collision layers.
- Reordering many objects at once becomes a common workflow.
- Per-frame draw-list sorting shows up in profiling.
- Outliner drag-and-drop ordering is added.

---

## Rotated objects collide as oriented rectangles; picking and outlines use the bounding box

### Decision

Authored objects carry an explicit `transform.rotation_degrees` (default `0`, in degrees, no clamp and no normalisation). Rotation is applied to rendering and collision, while picking and selection outlines deliberately stay on the axis-aligned bounding box.

- **Collision uses the oriented rectangle.** `collision::penetration` runs a separating-axis test between two rectangles (an unrotated rectangle is just rotation `0`) and returns a push-out normal and depth. `is_overlapping`, `resolve_against_solids`, and the platformer's player movement use it whenever either object is rotated. Pairs where neither object is rotated keep the original axis-aligned code, unchanged.
- **`GameObject::bounds()` stays the axis-aligned bounding box** of the rotated rectangle. On-screen culling, picking, the selection outline, and the Move, Scale, and Rotate handles use it.
- **The platformer applies one slope rule to rotated solids.** A face whose normal points mostly up (`normal_y <= -0.7`, roughly 45° or flatter) is a floor: the player is lifted straight up out of it, so they can walk up the slope and stand on it without creeping down. A face pointing mostly down is a ceiling and pushes the player down. Anything steeper is a wall and pushes the player out horizontally.

- Objects rotate about the centre of their unrotated rectangle.
- Rectangle and sprite objects rotate through one mechanism: both are drawn as textures through `SDL_RenderCopyEx`, with rectangles drawn from a cached 1x1 white texture tinted to the object's colour.
- Rotate is an explicit fourth tool mode with a single handle above the selection outline. It is single-object only.
- Rotation is also editable as a Rotation field in the inspector's Transform section.
- Every rotation edit is an `ObjectChange` command with a label, so it participates in dirty state, undo/redo, and the authored baseline like any other property edit.

### Why

"Scale before rotate" said rotation had to wait until it was agreed what rotates visually and what rotates physically. The options were:

- **Visual only.** Rejected. A rotated platform whose hitbox stays frozen in its unrotated place makes collision feel broken, and clicking the visible shape would select the wrong thing.
- **Rotated bounding box.** Shipped first, because one change in `bounds()` made picking, collision, outlines, and debug overlays follow rotation without touching any of them. It did not survive the platformer: a long platform rotated 10° gets a box much taller than the visible bar, so the player stood on an invisible flat surface and hit invisible walls. It also exposed that the platformer snapped the player to the unrotated rectangle's edges instead of going through the shared collision code.
- **Full oriented-rectangle collision.** Chosen once the bounding box proved unusable, and kept deliberately crude: one separating-axis routine, one slope rule, no swept collision and no physics library. Picking and outlines were left on the bounding box to keep the change small.

Degrees are stored (not radians) because `SDL_RenderCopyEx` consumes degrees, so no conversion is needed at the one place that uses the value. There is no clamp or normalisation on write, matching the z-index decision, so a dragged value can pass 360 or go below 0 and nothing needs to care.

### Consequences

- Collision matches the visible shape, so a platform rotated 10° can be walked on and jumped off along its visible surface.
- With no rotated object involved every collision path is the original axis-aligned code, so unrotated objects behave exactly as before.
- Picking, the selection outline, the handles, and on-screen culling still use the bounding box, so there are three shapes: the visible rectangle, the larger outline, and the collision shape. Clicking the empty corner of a rotated platform can still select it. The collision debug overlay draws the real rotated outline.
- Slope handling is a single threshold rule, not a character controller. Steep rotated platforms act as walls, and walking down a steep slope can leave the player briefly airborne.
- There is no swept collision, so a fast mover can still tunnel through a rotated solid, as with unrotated ones.
- Scale handles sit on the corners of the bounding box, not the visible corners of the rotated shape. Scaling a rotated object precisely is not solved.
- The rotate handle measures the change in angle from where it was grabbed (not an absolute angle), normalised so the object does not snap when the mouse crosses the ±180° seam. Repeated drags can accumulate past ±360 because nothing normalises the stored value.
- Rotation serialises under `transform.rotation_degrees` and is read as optional (missing means `0`), so older scene files load unchanged.
- There is no angle snapping, and rotation is single-object only, matching Scale and "Defer grouped inspector edit actions".
- The placeholder box drawn for a missing sprite still draws unrotated.

### Revisit when

- Picking and outlines should follow the rotated shape, which needs point-in-rectangle picking.
- Platformer movement needs more than the threshold slope rule, for example moving platforms, sliding down steep slopes, or step-ups.
- Fast movers tunnel through rotated solids.
- Angle snapping is wanted; it belongs with the cross-cutting grid snapping work, not as a one-off on Rotate.
- Grouped or multi-object rotation is wanted, which also needs grouped inspector edits.
- Scale needs to work properly on an already-rotated object.

---

## Scene backgrounds are scene-wide authored data, anchored to the world by their top-left corner

### Decision

A scene has at most one background image. It is a `SceneBackground` struct held on `SceneState` next to `world` and `editor` (not inside either), saved under its own `background:` key. It is not a `GameObject`.

- **World-anchored.** The image lives in world space and scrolls and zooms with the camera, in both the editor and play. Scale and offset are in world units (scale `1.0` draws the image's pixels as world units), so the result does not depend on window size, and a large image can paint a whole level with objects lining up against the art.
- **Top-left anchor.** The offset is the world position of the image's top-left corner, the same convention as an object's `transform.x/y`. With repeat on, the tiling is anchored so one tile's top-left sits on the offset and tiles extend in both directions.
- **The controls are image, repeat X, repeat Y, scale, offset and smooth.** Smooth is off by default (nearest filtering, matching the pixel-art sprites); on uses linear filtering for painted or high-resolution art.
- **Images come from their own `backgrounds` table** (key, path, label), separate from the sprite table, so a large image never appears in the object sprite picker. An unknown key in a scene file is a load error, as it is for sprites.
- **Edits are a typed `BackgroundChange {before, after}` command**, recorded when an edit commits, so the background takes part in dirty state and undo/redo. It can only be edited while the scene is Stopped.
- **Hiding it while editing is a session-only view option** (`SceneOptions::show_background_while_editing`). It is not saved and not undoable. Playing and pausing always show the background.

### Why

The background is not an object, so it is not a `GameObject`. It is never selected, moved, scaled, collided with or listed in the Outliner, and there is only ever one. Making it an object would mean opting it out of all of that, and every behaviour that walks the object list would need to know to skip it. It also sits at the start of the "scene settings panel" idea: scene-wide authored data with its own save key, which is where colour and music will go later.

It sits beside `world` and `editor` rather than inside them because it belongs to neither. `WorldState` is what scene behaviour may see and change, and a behaviour has no business editing the background. `EditorSceneState` is session state that is never saved, and the background is saved.

World-anchored beat screen-anchored because the point is art that lines up with the level. A screen-anchored image would slide against the objects whenever the camera moved, and its result would depend on the window size. Parallax would sit between the two, but it is a bigger idea and was left out.

Top-left beat centre because everything else in the engine positions from the top-left. With a centre anchor, a 4000x4000 level image at offset (0, 0) covers -2000 to 2000, so lining its corner up with the world origin means typing 2000, and that number changes with the image size. With a top-left anchor the offset behaves exactly like an object's position.

A typed `BackgroundChange` was chosen over `SceneSettingsChange` because `SceneSettingsChange` carries a YAML snapshot that every scene type has to apply through its own `apply_scene_settings_snapshot` hook. The background lives on the shared `WorldScene` state, so one payload handled in one place works for all scene types. This follows "`EditorCommand` carries typed payloads, not a type enum plus optional fields".

The hide toggle is a view option rather than authored data because it answers "do I want to see this while I work", not "what does this scene look like". An author who hides the art to see the grid should not dirty the scene or find that choice in an undo list.

### Consequences

- Every scene type gets a background with no scene-specific code. The one exception is that each scene type's `reset_runtime_state()` clears it for "New scene", alongside the options it already resets.
- The `background:` section is always written on save and is optional on load. Loading validates it: an unknown image key and non-finite numbers are errors, and scale is clamped to 0.05 to 16. Save files are not a compatibility contract yet (see "Save compatibility decision"), so none of this has a migration story.
- Loading a scene now takes only `highlight_selected` from the file's `options:` section. Session view options (the debug overlays and the background toggle) survive a load instead of resetting to defaults. This changes the old behaviour for the debug overlays too.
- The background always draws first, beneath the grid and every object, whatever their `z_index`. Layering it against objects belongs with "Scene layering, rendering, and collision".
- The tiling is a pure function in `prune_runtime` that returns the destination rectangles for the visible tiles. Tile edges come from rounded boundaries, so fractional zoom leaves no gaps. It culls tiles that are off screen but does not clip the ones that overlap the edge, because SDL clips to the render target and clipping would mean adjusting source rectangles, which can shift pixels under nearest filtering. A cap of 2048 visible tiles stops tiny tiles at low zoom from issuing thousands of draws; over the cap nothing is drawn.
- One texture is cached at a time. A 4000x4000 RGBA texture is about 64 MB, so switching images or choosing None frees it. A failed load is remembered, so a missing file is not retried every frame, and draws nothing without saying so.
- The background is not held in the authored store. That store holds objects, and the background is never changed while a scene is running, so there is nothing to restore on Stop.
- With Smooth and repeat both on, SDL draws each tile as a separate copy, so linear filtering can show faint seams between tiles. Nearest filtering is unaffected.
- A freshly chosen image has its top-left corner on the world origin, so it is off screen if the scene is framed somewhere else.
- Left out on purpose: background colour (outside the image you see the existing clear colour), parallax, asset management, and reporting a failed image load in the UI.

### Revisit when

- Parallax, several backgrounds, or backgrounds layered with objects are wanted. That is the "Scene layering, rendering, and collision" work.
- The scene settings panel is built, at which point the Background section probably folds into it alongside colour and music.
- Behaviours or authored events need to change the background at runtime, which would mean it moves into `WorldState`.
- An asset browser replaces the hard-coded `backgrounds` table.
- Level-sized images hit a GPU texture limit, or the one-off decode hitch when an image is first shown becomes noticeable.
- The Smooth seams matter in practice.

---

## Text is an authored object whose size is its box, rasterised at screen size

### Decision

Text is a `GameObject` with `render.type: text` and a `TextVisual` in `RenderData`: a string, a font key, a font size and a colour. The font size is in world units, so it scales with the camera, unless the object is camera-anchored (see "Camera-anchored objects are positioned in view pixels and edited in the inspector"), when it is screen pixels. It is a third sibling to the rectangle and sprite visuals, not a separate system.

- **One shared concept.** `scene.text` is defined in `object_concept.hpp` beside `scene.object`: non-solid by default, no behaviour. Every scene type uses it, and a scene only has to check for it in its `describe_object`.
- **The object's size is the text box, and the font size is separate.** `size.width` and `size.height` are the authored box in world units. The font size is its own field in the Text section of the inspector, and the scale tool only changes the box. Text is a single line, aligned to the box's top-left and cropped at the box edge, so what you see is what you can pick.
- **Rasterised at screen size.** The font is opened at `round(size_px * zoom)` pixels, capped at 512, and the result is drawn 1:1. White glyphs are tinted with `SDL_SetTextureColorMod`, as rectangles are, so changing the colour never re-rasterises.
- **A small cache, swept every frame.** Textures are keyed by font key, raster size and string. At the end of each render everything that was not drawn that frame is destroyed, so the cache stays bounded by the text on screen and a zoom change frees the previous zoom's textures with no extra bookkeeping.
- **Limits.** Font size 4 to 128, a string of at most 512 bytes with no control characters, and a box cap of 1024 for text. The cap for every other object rose from 256 to 512 in the same change, through a `max_object_size(object)` helper that the inspector's Width and Height sliders and the scale tool both use. The grid size limit follows `k_max_object_size`.
- **Authoring.** An Add menu entry in every scene places a text object at the view centre with a default z-index of 20. The Render panel's Type combo gains Text, and its Text section edits the string, font, font size and colour. Text edits are undoable as one step per committed edit, using the existing `ObjectChange`.

### Why

An object, not a UI layer, so selection, move, scale, rotate, z-index, the outliner, clone, delete, save/load and undo all work without new code. `ObjectChange` snapshots the whole `GameObject`, so text needed no new command payload and no new editor state.

The box and the font size are separate because the alternatives make `size` derived data. An auto-sized box has to be kept in sync on every edit and on load, and wrapping brings reflow questions at every zoom. Both can be added later without changing the saved fields.

Rasterising at screen size beat scaling a world-size texture because the platformer's game camera runs at zoom 3. A 16 px glyph texture scaled 3x is blocky with nearest filtering and blurry with linear.

One shared concept beat a concept per scene type because text means the same thing everywhere. The alternative would have been three copies of the same description.

### Consequences

- Text is non-solid by default, but nothing forces it to stay that way. Tick Collision Solid on a world-anchored text object and its whole box blocks like any other solid object, and the loader accepts the saved state. That is deliberate, because solid letters and words are a likely later game mechanic (see "Solid letters and words" in NOTES.md). A camera-anchored object can never be solid.
- A text object is invisible if its box is smaller than a glyph, and text longer than the box is cut off until the box is widened.
- Past a 512 px font on screen the text stops growing while the box keeps scaling. That needs something like a 128 px font at 4x zoom.
- A texture is never wider than 4096 pixels. Without that cap a 512-byte string at the 512 px raster cap would ask for a surface of about 130,000 by 600 pixels, roughly 300 MB. The string is cut at a character boundary and the box crop hides the rest, so text wider than 4096 screen pixels is cut there even if the box is wider.
- Textures use linear scaling, so rotated text is smoothed. At 1:1 with no rotation that looks the same as nearest.
- An unknown font key in a scene file is a load error, as it is for sprites and backgrounds. A font file that is missing or will not open draws nothing, without saying so.
- Loading clamps the font size and colour, and rejects a string over 512 bytes, one containing control characters, and a colour that is not three finite numbers.
- Only the active render type's block is saved. Switching a text object to a rectangle, saving, and loading loses its string, the same as a sprite key is lost on a rectangle. In a session, undo keeps everything because it snapshots the whole object.
- Glyphs a font lacks draw as its missing-glyph box. Irish Grover covers Basic Latin and Latin-1 but no Greek or Cyrillic. The Dear ImGui text field uses its own glyph ranges, so non-Latin text can look wrong while typing even though the stored string and the drawing are fine.
- Left out on purpose: wrapping, multiple lines, auto-sizing the box, alignment, outline or shadow, alpha on the colour, editing on the canvas, emoji and fallback fonts.

### Revisit when

- Text should show runtime state, such as a coin counter. The live string is then runtime state and goes in `ObjectRuntimeState` (see "Runtime state has one home on `GameObject`").
- Wrapping, multiple lines or an auto-sized box are wanted.
- Text over a busy background is hard to read, which would call for an outline or shadow.
- A fallback font or emoji support is needed.

---

## Camera-anchored objects are positioned in view pixels and edited in the inspector

### Decision

An object can be anchored to the camera instead of the world. `RenderData::anchor` is `world` (the default) or `camera`, saved as `render.anchor`. The first use is a HUD label such as a score, but it is a property of any generic object, not of text.

- **Meaning.** For a camera-anchored object `transform.x/y` are pixels from the top-left of the scene view, `size` is in pixels, and rotation turns about the box centre. It ignores camera position and zoom, in both the editor camera and the game camera. For text, the font size is screen pixels, so the font is opened at exactly `size_px`.
- **One seam.** `SceneCamera::screen_rect(object)` and `screen_bounds(object)` return what `world_to_screen_rect` returns today for a world object, and the object's own rectangle rounded to pixels for a camera-anchored one. The renderer's three draw functions, the selection outline, the selection bounds, the hit tests and the role-label overlay all go through them.
- **Drawn last.** Camera-anchored objects draw after every world object, ordered by z-index among themselves, so a HUD label sits on top of the world whatever its z-index.
- **Only for generic objects.** The Anchor combo in the Render section is offered when the concept is `scene.text` or `scene.object` (`object_concepts::supports_camera_anchor`), and for an object that is already camera-anchored so it can be switched back.
- **Solid objects stay in the world.** Switching to Camera is one `ObjectChange` made through `set_render_anchor`, which also clears `collision.solid`. The Solid checkbox is disabled while the anchor is Camera, and the loader rejects a camera-anchored object that is solid. The numbers are kept as they are, not converted.
- **Typed, not dragged.** The Transform section labels X and Y as Screen X and Screen Y, the Computed section shows the object's own x and y, and a hint under the Anchor combo says what Camera means. A camera-anchored object is not picked by clicking the canvas and never shows move, scale or rotate handles. Selected from the outliner it gets the outline only. Nudge keys, Clone and undo work as for any object, in pixels.
- **Persistence.** `render.anchor: world | camera` is always written and optional on load, so existing scenes load as world. Any other value is a load error.

### Why

Pixels from the top-left is the smallest thing that makes a HUD label: put the object at (16, 16) and it stays there. Corner and edge anchors, percentages and a layout system are all bigger ideas that can be added on top of the same field.

The anchor is on the render data rather than on `TextVisual` or in a separate HUD layer, so a bar made from a rectangle or an icon made from a sprite can use it later, and selection, outliner, clone, delete, save/load and undo all work without new code. The renderer's seam is not text-specific either.

Canvas interaction is left out because the canvas turns mouse positions into world positions through the camera, and a camera-anchored object needs a second conversion for picking, move, scale and rotate. For a label placed once, typing two numbers is enough, and the inspector already has the fields.

The camera anchor is offered only for generic objects because the scenes' concepts (platform, hazard, wall, player) are driven by world-space behaviour and collision. A camera-anchored platform would be drawn on screen where nothing collides with it.

### Consequences

- A camera-anchored object keeps its pixel distance from the top-left of the view as the window changes size, so a label placed near the right edge falls off a narrower view. Corner anchors would fix that.
- It looks the same at any editor zoom, unlike every other object, and its outline is the only thing shown when it is selected.
- The two places that walk every object to reason about world space skip it: `frame_editor_camera` and `is_space_free` (spawn placement). A HUD label at (16, 16) therefore neither drags the framing towards the world origin nor blocks a new object. The collision and runtime-marker debug overlays skip it too.
- A selection that includes a camera-anchored object has no group move handle, and dragging the others in that selection is refused, so a group move never shifts a HUD object by a world delta.
- The loader checks only the solid rule, not the concept. A hand-edited scene can camera-anchor an object with a scene role, such as a platform. It loads, but it is unsupported, and the role's world-space behaviour does not follow it onto the screen.
- The role-label overlay now goes through `screen_rect`, so labels sit at whole pixels, up to half a pixel from where they were drawn before.
- Left out on purpose: corner and edge anchors, positioning by dragging, percentages, hiding HUD objects in the editor, and layering HUD objects against world objects.

### Revisit when

- A label needs to sit against the right or bottom edge, or centred, which is corner anchors.
- Placing HUD objects by dragging becomes worth a second conversion path on the canvas.
- Scene layering is built, which would decide whether the HUD is always on top or is one layer among several.
- Game UI panels arrive. This is the seed of them.
- Runtime-driven text lands and a coin counter needs to be both anchored and bound to a value.

---

## Sprite sheets are scene-owned data, and a sprite is a named range of cells

### Decision

A scene has a library of sprite sheets, held on `SceneState` as `SpriteSheetLibrary` next to `background` and saved under its own `sprite_sheets:` key. A sheet is not a `GameObject` and is not in the authored store.

- **A sheet is an image, its size and a grid.** Image file name (a `.png` in `assets/sprite-sheets/`), width and height in pixels, cells in x and cells in y, and a gap in pixels between cells. The cell size is derived, `(width - gap * (cells_x - 1)) / cells_x`, and a sheet whose numbers do not divide evenly is flagged in the panel rather than rounded.
- **A sprite is a name and two cells.** Start row and column, end row and column, counted from 1 and read in reading order. A range wraps onto the next row, so 1:1 to 1:4 is four cells in the first row and 13:19 to 14:2 on a sheet 20 cells wide is four cells across a row end. The frames of a sprite are those cells in that order. Rectangular ranges are not supported.
- **Named once, used by name.** An object with `render.type: sprite_sheet` stores a sheet name and a sprite name, plus its own `frames_per_second`, `loop` and `flip_x`. The sheet says what the frames are, the object says how it plays them (see "Animation plays from runtime state, and the platformer picks its sprite through an override").
- **Edited in a Sprite Sheets tab beside Object and Scene.** It has an Add sheet section, a selector for existing sheets with their fields, a Cells view of the image, an Add sprite section and a selector for existing sprites. The two "add" sections sit apart from the selectors on purpose, so adding something new does not read as choosing something that exists.
- **The Cells view is the editor for ranges.** The image is drawn with a grid overlay, hovering a cell names its row and column, and dragging across cells sets a sprite's range (shift-click extends it). The range is also typed as From and To row and column, for precision. A drag or shift-click is one undo step.
- **Undo is a typed command.** `SpriteSheetsChange {before, after}` holds whole-library snapshots and goes through `record_editor_command`, as `BackgroundChange` does. `WorldScene` applies it on undo and redo, so every scene type gets it with no scene-specific code.
- **Names are fixed once made.** There is no rename. Objects refer to sheets and sprites by name, so renaming would mean rewriting every reference. Delete and add again.
- **Deleting is refused while something uses it.** The panel asks the scene (`Scene::sprite_sheet_users`) who uses a sheet or sprite and says so: "kenney is used by Platformer Player. Change those first." A scene adds its own users to the answer, so the platformer lists its animation slots as well as objects.
- **The limits are 32 sheets, 256 sprites per sheet, 4096 px per side, 256 cells per axis, a gap of 0 to 64 and names of up to 32 characters** with no control characters.

### Why

The thing to avoid was defining the same sheet once per sprite. A scene with a hero, three enemies and a coin that all come from one image should say so once, in one place, and each object should only choose "this sheet, that sprite". With the definition on the object, changing a sheet's cell count would mean editing every object that used it.

Scene-owned, not asset-owned, because there is no asset browser yet. A library shared between scenes needs an identity and a home for the image and its metadata, and that is the asset browser's job (see "Asset browser" in NOTES.md). Putting the data in the scene means a scene file still carries everything about how its sprites are cut, the same reasoning as the background. When assets arrive, a sheet moves out of the scene and the object's reference stays a name.

The same shape as the background, for the same reasons. A sheet is never selected, moved, collided with or listed in the Outliner, so it is not an object. It does not belong in `WorldState`, which is what behaviour may see and change, and it is not session state, because it is saved. It is not in the authored store, because that holds objects and a sheet is never edited while a scene runs, so there is nothing to restore on Stop.

Ranges in reading order rather than a rectangle or a list of cells, because an animation is a sequence. Real sheets lay a walk cycle along a row and sometimes wrap it. A range is two cells, easy to show, easy to pick with a drag and easy to type. A free-form list of cells is more general but harder to pick and to read back.

Picking on the image rather than typing numbers, because counting cells on a 20 by 20 sheet is tedious and wrong often. The typed fields stay for exactness and for a keyboard.

Whole-library snapshots for undo rather than a command per edit, because a library is small (at most 32 sheets) and snapshots cost nothing at that size. Adding a per-field command would multiply the payloads for no gain.

### Consequences

- The `sprite_sheets:` section is always written on save and is optional on load. Loading validates every field and rejects out-of-range numbers, bad names, duplicate sheet names and duplicate sprite names within a sheet. Save files are not a compatibility contract yet (see "Save compatibility decision").
- An object that names a sheet or sprite that is not in the library still loads. It draws the fallback box instead, and so does a sprite whose cells fall outside the image. That keeps an old scene or a hand edit from becoming an unloadable file, at the price that nothing tells the author at load time. The panel shows a warning when a sheet's image size or cell size does not agree with the numbers.
- Each scene type's `reset_runtime_state()` clears or reseeds the library for "New scene". The platformer reseeds it (see "Animation plays from runtime state, and the platformer picks its sprite through an override").
- A sheet's width and height are filled from the image when it is chosen and can be edited afterwards, so a sheet with padding outside the grid can still be described. Nothing re-reads the image to check them later.
- One texture per image is cached by the renderer, and the Sprite Sheets panel keeps its own preview texture, so a sheet image may be loaded twice. Both use nearest scaling.
- Images are limited to the PNG files found in `assets/sprite-sheets/`, listed when the panel is drawn. A file added after a build appears after the next build, because the build copies that folder.
- A cell can be inside more than one sprite, and nothing stops two sprites covering the same cells.
- Left out on purpose: renaming, sharing a sheet between scenes, importing an image from outside `assets/sprite-sheets/`, rectangular ranges, a margin around the sheet, a default speed per sprite and animation events.

### Revisit when

- The asset browser arrives. A sheet is then an asset and the scene refers to it, and the `sprite_sheets:` section shrinks to a reference.
- Two scenes want the same sheet. Today the answer is to define it twice.
- Renaming matters. That means rewriting references in objects and in the platformer's slots as one undo step.
- A sprite is wanted that is not a run of cells, such as a different-sized frame. That is a different model, with a rectangle per frame.
- Authored events arrive and a sprite needs to play from one.
- A missing sheet or sprite should be reported when a scene loads, not only drawn as a fallback.

---

# Runtime decisions

## Animation plays from runtime state, and the platformer picks its sprite through an override

### Decision

An object with a sprite-sheet visual plays its sprite as a loop of frames. Which frame is showing is runtime state, not authored data.

- **Playback lives in `ObjectRuntimeState`.** `frame` and `frame_elapsed` hold where the animation is, and `flip_x` is a runtime mirror. None are saved or undoable, and every Stop and Reset starts again from frame 0 (see "Runtime state has one home on `GameObject`").
- **The object controls the playing.** Its authored `frames_per_second` (0.1 to 60, default 8), `loop` and `flip_x` say how its sprite plays. A sprite of one frame, or a sprite that cannot be found, simply stays on its first frame.
- **A pure function does the stepping.** `advance_animation(state, frame_count, fps, loop, dt)` is plain data in and out, and `advance_sprite_animations` calls it for each active object. A frame hitch of several frames steps several frames, and a non-looping animation stops on its last frame. It runs once per update after the scene's own update, and only while playing, not while paused.
- **The drawn mirror is the authored flip XOR the runtime flip.** The platformer sets the runtime flip from the way the player faces, so a player running left is mirrored without the authored `flip_x` ever changing. The art is assumed to face right.
- **The platformer picks the sprite through `runtime.sprite_sheet_override`.** The player has four slots (idle, run, jump and fall) in `PlatformerSettings::animations`, each a sheet, a sprite, a speed and a loop flag. Each tick the behaviour works out the state from what it already computes (grounded and velocity) and writes the matching slot into the override. `GameObject::active_sprite_sheet()` is the one place that says what to draw and play, the override if set and the authored sprite-sheet visual otherwise, and both the renderer and the animation step use it.
- **The state rules.** In the air, rising is jump and anything else is fall. On the ground, a horizontal speed above 1 is run and anything else is idle, so pushing against a wall shows idle, not run.
- **A slot with no sheet or sprite does nothing.** The player keeps its own authored look. A state change restarts the frames, but two states that share a sprite keep playing it from where it was.
- **The slots are scene settings.** They are saved under `platformer: animations:` and edited in an Animation section of the Scene tab, with the same undo as every other platformer setting, because that goes through the settings YAML snapshots.
- **A new platformer scene comes seeded.** It has a `kenney` sheet over `assets/sprite-sheets/monochrome_tilemap_transparent.png` (20 by 20 cells of 16 px with a 1 px gap) and four sprites in row 13, and all four slots filled in. The player's authored look is the idle sprite, so the editor shows a creature while Stopped.

### Why

The frame is runtime state because it changes every tick while playing and means nothing while Stopped. If it were authored, every tick would dirty the scene and fill the undo history, and Stop could not simply discard it. `ObjectRuntimeState` was made first for exactly this reason (see "Runtime state has one home on `GameObject`"), so the frame, the timer and the mirror go there with no new machinery.

The flip is its own runtime field, not a write to the authored `flip_x`, because the authored value is what the author set in the inspector and what is saved. A behaviour that edited it would dirty the scene the first time the player turned round, and Stop would have to put it back.

An override, rather than the behaviour rewriting the player's `render`, for the same reason: `render` is authored. Writing the chosen sprite into the runtime state keeps the saved player at the idle sprite, keeps Stop from having to restore anything, and keeps the platformer from touching authored data. The alternative, a separate animation component, was left out because one optional value on the runtime state does the job.

The state is a pure function of grounded and velocity, so it is tested without a scene: a table of inputs and the state each should give. The behaviour tests then only have to show that the state reaches the right slot.

The slots are scene settings rather than per-object data because the platformer is what knows the player has these four states, and the generic object has no idea. This is the platformer-owns-its-own-data split from the editor model, and it gets undo and a save key from the existing settings path with no new command.

A seeded sheet rather than an empty one, because the point of a new platformer scene is that it works. Without it the player would run as a still sprite and the author would have to build a sheet before seeing anything move. The sprites chosen are a first guess at that sheet and the author is expected to adjust them.

### Consequences

- The seeded sheet is a guess. Row 13 of the Kenney sheet is a creature with six frames across and a seventh, squashed pose. Idle is 13:1, run is 13:1 to 13:6 at 12 fps, jump is 13:5 and fall is 13:6. They are plain data in the Sprite Sheets tab and the Animation section, and nothing else depends on them.
- A new platformer scene looks different to the old one: the player is a creature, not the 1-bit square. An existing platformer file without `sprite_sheets` or `animations` loads exactly as before, with empty slots and the player keeping its authored sprite. The `k_default_player_platformer_sprite_key` constant is no longer used by the factory and stays defined.
- Deleting a sheet or sprite a slot uses is refused, the same as one an object uses. A slot that points at something missing shows a warning in the Animation section and draws the fallback box when it plays.
- Editing is Stopped only, as for all settings. The Animation section is disabled while the scene runs.
- The run threshold of 1 is a constant in the code, not a tuning setting.
- The override and the mirror are cleared whenever the scene is rebuilt, so Stop shows the authored sprite and Reset starts facing right.
- Only the platformer picks its sprite by state today. Any scene's objects can play a sprite of their own, set in the inspector, but a bullet or an enemy does not switch sprite by state.
- Left out on purpose: blending, events on a frame, a different speed per frame, animation for the other scene types' players and a preview of the sprite playing in the panel.

### Revisit when

- The simple shooter or artillery want state-driven sprites. The slot table and the override are then worth lifting out of the platformer into something shared, and the state function stays per scene.
- Authored events arrive. "Play this sprite" becomes something an event can do, and the override is the natural place for it to write.
- A state needs more than four sprites, such as crouch, climb or hurt, or a transition between two.
- The art faces left, or is not meant to mirror. That wants a per-scene or per-slot choice.
- Players expect to see the animation in the panel before pressing Play.

---

## Runtime objects are not authored objects

### Decision

Runtime-created objects should be treated differently from authored scene objects.

### Why

Bullets, generated enemies, temporary effects, and similar runtime objects should not become normal editor-authored content by accident.

This distinction is essential for save/load, undo/redo, selection, inspector behaviour, and future editor tools.

### Consequences

- Runtime objects should not be persisted by default.
- Runtime objects should not be renameable or cloneable by default.
- Runtime objects may be visible through debug overlays.
- Runtime objects may be selectable only if an explicit debug mode allows it.

---

## Audio remains a code baseline until effects UI is designed

### Status

Implemented baseline; further audio code and UI are deferred.

### Decision

Treat the existing audio implementation as the complete audio baseline for the current phase. Do not add further audio-specific code or authored audio UI until the broader effects and reaction system is being designed.

Use lightweight scene event ids to provide basic audio feedback without committing to a complete authored event/reaction system.

Scenes may emit ids such as `player_fired`, `player_jumped`, `enemy_destroyed`, `player_hit`, and `round_reset`. The app/runtime layer maps those ids to hard-coded sound resources and passes them to the audio system.

### Why

The current samples need clear runtime feedback:

- Simple Shooter needs firing and enemy-destruction feedback.
- Platformer needs jumping and player-hit feedback.
- Artillery needs firing, explosion, player-hit, and round-reset feedback.

The existing implementation establishes the required code boundary: scene behaviour emits events, the app/runtime layer chooses sound resources, and the audio system handles playback. That is sufficient as a baseline.

The broader event/reaction model is not designed yet. Eventually an event may trigger sound, animation, sprite changes, UI effects, screen shake, object spawning, or scene-specific behaviour. Audio authoring will need many of the same concepts as those other reactions, including event bindings, resource selection, configuration, and validation. Designing an audio-only UI now could establish the wrong abstraction and require it to be replaced when effects support is added.

### Consequences

- Scene behaviour emits event ids and does not call audio playback directly.
- Scene behaviour does not know which sound file is used, how it is loaded or mixed, or whether audio is enabled.
- Event-to-sound mappings remain hard-coded for now.
- Sound resources and the global audio toggle remain small and explicit.
- No further audio-specific code is required for the current phase.
- Event bindings are not authored or serialized yet.
- No audio authoring panel, resource picker, asset browser, or complete event-management UI is introduced by this decision.
- Audio UI will be considered as part of the broader effects/reaction authoring design rather than as an isolated feature.

The mapping is intentionally replaceable; the boundary between event producers and consumers is the part intended to remain.

### Rejected alternative

Direct sound calls inside scene behaviour were rejected because they would couple gameplay rules to audio playback and make broader event-driven reactions harder later.

### Revisit when

- Work begins on authored effects or reactions.
- One event needs to trigger multiple reaction types.
- Event bindings need to be authored or serialized.
- The editor has an asset model capable of selecting and validating reaction resources.
- Hard-coded mappings become difficult to maintain across the sample scenes.

---

# Scene slice decisions

## Keep sample scenes focused and recognisable

### Decision

Keep Simple Shooter, Platformer, and Artillery as focused proof slices rather than full games.

Once the editor naturally supports the required features, each sample may grow into a small, recognisable slice of a well-known game style. That growth should demonstrate Prune's capabilities rather than drive unrelated editor architecture prematurely.

### Why

The samples exist to prove that one editor/runtime model can support meaningfully different game types:

- Simple Shooter proves top-down movement, shooting, runtime projectiles, enemies, and authored collision.
- Platformer proves gravity, jumping, grounded movement, platforms, hazards, reset points, and different camera expectations.
- Artillery proves turn-based control, generated terrain, two controlled actors, projectile arcs, and a different scene-specific tool surface.

Recognisable, enjoyable slices make Prune easier to understand and demonstrate. Full-game scope such as extensive progression, content, menus, enemy varieties, or level systems would distract from the editor/runtime architecture.

Small additions that improve family play or demo value are welcome, but they should not become the core focus of Prune or force tooling that the editor does not otherwise need.

### Consequences

- Sample features should prove editor/runtime behaviour or materially improve demo value.
- New gameplay should use tooling that already exists or is justified independently.
- The samples may become richer, but they should remain bounded slices rather than complete games.

### Revisit when

- The relevant tooling exists naturally rather than being forced by a sample.
- A sample needs more depth to demonstrate a completed editor feature.
- There is dedicated time for sample polish rather than editor and runtime architecture.

---

## Do not add a fourth scene yet

### Decision

Do not add a fourth scene type until the three current scene types have exposed and resolved the next shared boundaries.

### Why

Simple Shooter, Platformer, and Artillery now prove enough variety:

- free movement and projectile combat
- platform collision and grounded movement
- turn-based artillery with generated authored terrain

The third scene has done its job. It exposed the next architectural pressure points:

- editor input vs runtime input ownership
- scene-specific load transaction safety
- scene-specific generated authored data
- clearer authored/runtime object rules
- stronger documentation around what belongs in `WorldScene`

Adding another scene now would mostly multiply unresolved design pressure.

### Consequences

- Improve the shared editor/runtime foundation before increasing scene count.
- Use the existing three scenes as regression coverage for architecture changes.
- Treat new scene ideas as design notes, not implementation targets.

### Revisit when

- Editor/runtime input ownership is explicit.
- Save/load is transaction-safe for scene-specific state.
- Generated authored objects are documented and handled consistently.
- Runtime-only objects are consistently excluded from normal editing and persistence.
- The current three scenes remain coherent after another tooling pass.
- The current three scenes have been iterated on enough to feel like they are showing off the potential of Prune rather than just being basic proof of concept slices.
- Tooling exists and is stable enough to make a new scene type feel unique rather than more of the same.

---

# Documentation decisions

## README should explain the direction, not every class

### Decision

Keep README focused on project intent, current state, architecture direction, screenshots, and build instructions.

### Why

The code is still moving too quickly for heavy API documentation.

### Revisit when

The architecture stabilises enough for a scene-type authoring guide.

---

## NOTES.md is the active development plan

### Decision

Use `NOTES.md` for the current phase plan. It records what I intend to work on over the next period.

### Why

It is the working map for what to build next.

### Consequences

- Notes can be blunt.
- Notes can contain temporary decisions.
- Notes can change as the code proves or disproves assumptions.

---

## DECISIONS.md records why, not how

### Decision

Use this file to record decision rationale.

### Why

README explains what Prune is.

NOTES explain what is next.

DECISIONS explain why certain paths are being taken or deliberately avoided.

---

# Resolved and superseded decisions

These decisions are retained for their historical rationale but no longer describe current work.

## Object semantics before more scene types

### Decision

Do not add a third scene until object semantics are stronger.

### Why

The first two scenes exposed that objects relied too heavily on string behaviours, flags, colour, and scene-local interpretation. Adding another scene at that point would have multiplied that weakness.

### Revisit when

- Objects clearly expose scene meaning.
- Runtime/authored object separation is visible.
- Inspector, outliner, and tooling can reuse scene concept metadata.
- Scene-specific creation is cleaner.

### Status

Resolved. Artillery was added as the third scene after the current object semantics and concept metadata were in place.

---

## Undo/redo is deferred, not ignored

### Decision

Do not build undo/redo until the edit model, authored/runtime distinction, creation actions, and object semantics are clear.

### Why

Undo/redo needed a clearer edit model before individual tools started accumulating incompatible reversal logic.

### First undo/redo target

The first implementation should cover authored object movement, renaming, resizing, creation, and deletion. It should not initially include runtime simulation, projectiles, enemy spawning, camera movement, save/load, or full scene reset.

### Status

Superseded by "Undo/redo through editor commands". Undo/redo is now implemented using editor command snapshots.

---

## Simple transform gizmo first

### Decision

Start viewport transform tooling with move handles. Rotation and scaling can wait until movement respects viewport focus, object editability, protected runtime objects, and undo/redo.

### Why

Movement is the most common edit operation and the simplest useful proof of viewport tooling.

### Status

Resolved. Move handles were introduced first; explicit Move, Scale, and Rotate modes and undo/redo integration were added afterwards.

---

## Scale before rotate

### Decision

Keep Scale as the current final transform tool and defer Rotate until Prune's rendering, collision, persistence, and editor rules can support it coherently.

### Why

Scale fits the current object model: authored objects already have width, height, bounds, and inspector fields.

Rotation cuts across rendering, picking, collision, bounds, serialization, inspector behaviour, and gizmo math. Prune is still largely rectangle/AABB based, so rotation should wait until those assumptions are explicit.

### Status

Resolved. The object model now carries `transform.rotation_degrees`, the rendering, picking, and collision rules were agreed (oriented-rectangle collision, bounding-box picking and outlines), and rotation participates in the inspector and undo/redo through `ObjectChange`. See "Rotated objects collide as oriented rectangles; picking and outlines use the bounding box".

---

## Third scene should be artillery/tank, not card game

### Decision

Use an artillery/tank slice as the third scene rather than a card game.

### Why

Artillery tests turn-based flow, generated terrain, two player-controlled actors, projectile arcs, collision with terrain and tanks, and a scene-specific panel that is not just movement tuning.

A card game remained personally interesting, but it would pull Prune toward UI layout, hands, decks, zones, drag/drop rules, and data modelling before the world-scene editor/runtime foundation was ready.

### Status

Resolved. Artillery was added as the third scene type. A card-game slice remains a possible future direction when non-world and UI-heavy scene types become a deliberate focus.

---

## Fixed-region editor layout

### Decision

Lay the editor out as fixed regions computed from the window's work area, instead of floating windows the user arranges: a tool rail on the left, the scene viewport, a right sidebar with the Outliner above a tabbed Inspector (an Object tab and a scene-owned tab), and a status bar. Reset/Play/Stop sit centred in the main menu bar. Options, Command History, Stats, and Controls stay floating windows opened from the menus.

Saturated purple is reserved for what is active, primary, or selected (the active tool, Play, the selected row, the active tab). Panel chrome and section headers use the quieter frame colour.

### Why

Floating windows positioned with `ImGuiCond_FirstUseEver` meant the layout constants applied once per machine and then drifted through `imgui.ini`. The tool palette was drawn into the viewport and sized by hand, so every new tool or action made it taller and covered more of the scene.

Stock Dear ImGui has no docking, and Prune does not want plugins or a heavier styling system. Fixed regions are the natural fit, and `EditorLayout` already owned the positioning.

Scene editors still own their tuning content, but they no longer own a window: `draw_scene_tools` draws into the scene tab. This keeps the "scene types own their own tools" rule without every scene panel fighting for space in the right column.

Creation actions live behind one "+ Add" popup, so long or numerous scene-defined actions do not change the layout.

### Status

Resolved. Trade-offs accepted: panels cannot be rearranged, and the Outliner and Inspector share the sidebar's height (about a third and two thirds). Room to grow without a layout change: more Inspector tabs or sections (behaviours, events), scene-wide settings in the scene tab, and a collapsible bottom drawer under the viewport for assets when an asset browser exists.
