# Status

Two phases are now complete:

- **Short-term editor/runtime hardening** — dirty-state tracking, Ctrl+S, shared Reset/Pause/Play
  controls, and authored-object z-index ordering.
- **Architecture refactor** — made the seam between authored state, live runtime state, and
  editor/session state explicit and enforced: the authored store is now the single source of
  truth for saved data, `EditorCommand` carries typed payloads instead of a type enum plus
  optional fields, objects have an explicit authored concept identity independent of runtime
  behaviour, editor presentation (Dear ImGui, tooling, scene editors) is structurally separated
  from runtime/scene code down to the CMake target level (`prune_runtime` / `prune_editor`), and
  `WorldScene` was reviewed for further cohesive extraction (the command-application +
  authored-state cluster came out as `AuthoredStore`).

The durable decisions that came out of the refactor — why the authored store is authoritative,
why editing is gated to a Stopped state, why commands are typed, why the editor/runtime split
exists — are recorded in [DECISIONS.md](DECISIONS.md), not here. This file is about what's next.

## Next up

Feature work has resumed. The rotate tool landed first (see "Rotated objects collide as oriented
rectangles; picking and outlines use the bounding box" in [DECISIONS.md](DECISIONS.md)), background
image support is the second (see "Scene backgrounds are scene-wide authored data, anchored to the
world by their top-left corner"), and text objects the third (see "Text is an authored object whose
size is its box, rasterised at screen size", and "Camera-anchored objects are positioned in view
pixels and edited in the inspector" for HUD labels). Roughly in this order, since each later item leans on
something earlier:

1. Animated sprites — sprite sheets with named clips (idle, run, jump, fall), a per-object
   playback frame, and the platformer picking the clip from state it already computes. The
   platformer tracks `motion.facing`, but drawing only honours the authored `flip_x`, so the player
   does not mirror when running left; the runtime flip has to come from facing without touching the
   authored value, and that gap closes here. Needs the authored vs. runtime field ownership step
   (see "Carried over" below) first, because the current frame and timer are runtime data.
   Clips must exist before events can trigger them (item 3), and animation is the biggest
   visible payoff for the sample scenes.
2. Behaviour toggles for authored objects — unblocked by explicit object concept identity.
3. Authored event management and event-driven reactions
4. Scene layering, rendering, and collision
5. Grouping
6. Prefabs/templates
7. Asset browser
8. Playable export (native and WebAssembly) — architecturally unblocked now that
   `prune_runtime` has no editor/ImGui dependency.

Platformer collectibles are not a numbered item. They are a platformer slice feature built on
the same pattern as hazards (an authored, non-solid object with a concept, a factory entry and an
overlap test, like `touches_hazard`), so they need no engine work. A bare version is possible
now: overlap deactivates the pickup in the live world, a counter in the platformer's runtime
state increments, and a scene event plays a sound. Reset and Stop bring pickups back because the
live world is rebuilt from the authored store. The finished version waits on two items above and
on text extras: text objects and a camera anchor for HUD labels now exist, so what is missing for
a visible "Coins: 3" is a string that comes from runtime state (see "Text extras" below). A
spinning coin needs animated sprites, and author-configurable reactions need authored
events. Build the full version with "Polished sample scenes" rather than twice.

## Carried over, feature-triggered

Two follow-ups from the architecture refactor were deliberately deferred rather than done now,
because they only make sense once the feature that needs them actually exists:

* **Concept policy vs. authored locks.** Editability is currently gated by
  `object.editor.selectable` (serialized), `ObjectConcept::selectable` / `editable` /
  `runtime_only`, and `identity.type != GameObjectType::Runtime`. Before "Object locking and
  protection" (below) is built, decide whether an operation is forbidden because the *scene
  concept* forbids it, or because *this authored object* was locked by the author — and keep
  those two policies conceptually distinct rather than letting the lock feature reuse/overload
  the existing selectability machinery. Trigger: starting that feature.
* **`GameObject` authored vs. runtime field ownership.** `GameObject` mixes authored data
  (`transform`, `size`, `render`, `collision`) and transient runtime data (`motion.velocity`,
  `motion.facing`, `lifecycle.remaining`) in one struct. Make that ownership explicit before
  Animated sprites, Behaviour toggles, Authored events, Grouping, or Prefabs (above) build
  relationships or new per-object state on top of it. Animation is the first of these to add
  runtime state that must not be saved, undone, or captured in the authored baseline (the current
  frame and timer). Do not pre-emptively redesign `GameObject` or reach for an ECS. Trigger:
  starting any one of those five.

## Build, portability, and CI

Prune builds and is verified on Windows/MSVC and on Linux (GCC 13, Clang 18); this is a deliberate
credibility signal as well as a way to keep lifetime/template bugs that MSVC tolerates from
hiding.

Done:

* Linux build with GCC 13 and Clang 18 alongside Windows/MSVC (app + tests, system dependencies),
  with `build.yml` running a `windows-msvc` + `linux` (`gcc` / `clang`) matrix. CI pins
  `ubuntu-24.04` with explicit `gcc-13` / `clang-18` packages so the documented versions are
  guaranteed.
* AddressSanitizer + UndefinedBehaviorSanitizer build (`PRUNE_SANITIZE`), with the test suite run
  under it in CI — ASan on Windows and Linux, UBSan on the Linux/Clang leg.
* `.clang-format` config enforced in CI.
* The portability issues the Linux port surfaced were near-clean and are fixed: two
  `ImGui::TextWrapped(runtime_string)` format-string-security calls, one `switch` missing a case.
  `std::filesystem` use was already portable; SDL include paths resolved unchanged under system
  packages.
* Object lifetime and pointer-validity discipline (ids as the durable handle, pointers as
  frame-local) is documented as a decision in DECISIONS.md.
* `prune_runtime` / `prune_editor` CMake target split, so "runtime must not depend on editor
  presentation" is a build failure, not just a convention — see DECISIONS.md.

Pending:

* A scripted headless run of the app under sanitizers. The `prune_runtime` target (no ImGui)
  this needed is done; it still needs a smoke/headless mode or a dummy SDL video driver.
* A `clang-tidy` pass — better now that the architecture has settled.

## Medium term, in no particular order

* Background extras: a background colour, a parallax scroll factor, and telling the user when a
  background image failed to load (the image itself has landed)
* Simplified asset management
* Text extras: runtime-driven text (the live string is runtime state, so it needs the authored vs.
  runtime field ownership step in "Carried over"), wrapping and multiple lines, auto-sizing the box,
  alignment, outline or shadow, more fonts and a per-font minimum size (with the asset browser), and
  fallback fonts and emoji. For camera-anchored objects: corner and edge anchors (so a label can sit
  against the right or bottom of the view) and placing them by dragging on the canvas
* Solid letters and words: text where each letter or word is its own game object with collision, so
  a sentence can be built from, pushed around by, or fall as physical pieces. A sandbox mechanic for
  children, and a possible scene option. Today a text object is one box that can already be made
  solid (Collision Solid on world-anchored text), so this means laying a string out per glyph or per
  word from the font's metrics, turning those pieces into objects with their own bounds, and deciding
  how they are saved and edited. It needs the authored vs. runtime field ownership step (the pieces
  are generated from the string, so they are runtime data) and probably behaviour toggles
* Behaviour toggles for authored objects
* Polished sample scenes (the platformer's collectibles and a coin counter belong here once
  runtime-driven text and animated sprites exist; see "Next up")
* Authored event management and event-driven reactions (configure the existing audio path, spawn objects, play animation, screen effects, etc.)
* Asset browser
* Animated sprites/facing support (promoted to item 2 of "Next up"; per-scene clip tables can start
  as hard-coded entries like the backgrounds table, without waiting for the asset browser)
* Scene file versioning
* Grid snapping support on all tools and UI option, not in settings
* Object locking and protection (see "Carried over" above before starting this)
* More robust collision shapes and collision options
* Scene layering, rendering and collision etc.

## Long term, in no particular order

* Grouping (see "Carried over" above before starting this)
* Input mapping and rebinding
* Scene settings panel for background colour, music, and other scene-wide options (the Background
  image section in the Scene tab is the seed of it and would fold in)
* Game UI panels
* Pathfinding support
* Full audio mixer
* Prefabs/templates (see "Carried over" above before starting this)
* Native playable export
* WebAssembly playable export
* Card scene
* Puzzle scene
* Many more scene tools
