# What Prune does today

Prune has moved beyond a single-scene prototype. The project now has a shared editor/runtime foundation with three scene slices proving that different game types can reuse the same editor while owning their own behaviour, semantics, tuning, inspector sections, and save data.

The editor and runtime loop works. The focus is now authoring: what someone can build, animate and tune in a scene without touching C++.

Prune currently has:

- Dedicated ImGui scene viewport
- Shared editor camera and game camera foundations
- Grid rendering and snapping
- Live object selection
- Selected-object outlines and transform handles
- Handle-based movement for authored movable objects
- Handle-based scaling for single authored objects, with minimum-size constraints
- Handle-based rotation for single authored objects, plus a Rotation field in the inspector; rotated objects collide as oriented rectangles (the platformer lets the player walk up gentle rotated slopes), while picking and outlines still use the axis-aligned bounding box
- Runtime object protection by default
- Fixed-region editor layout: a tool rail, the scene viewport, a sidebar with the Outliner above a tabbed Object, Scene, Player, Events and Sprites inspector, a status bar, and Reset/Play/Stop centred in the menu bar
- Scene-specific inspector sections
- Scene-aware object concepts (scene roles) for selection, editability, movement, runtime-only objects, and collision meaning
- YAML scene save/load
- Dirty state tracking for authored scene data
- An in-memory authored-object baseline used by save and runtime reset, preserving live editor changes while excluding runtime-only objects
- Scene factory creation and scene-type loading from save files
- Rectangle, sprite, sprite-sheet and text rendering
- Basic sprite resource map
- Shared Reset and Pause/Play runtime controls across all three scene slices, plus an explicit Stop state that is the only state in which authored fields can be edited
- Explicit authored-object render ordering (z-index) with a Z Index field and +1/-1 step buttons, persisted per scene; runtime-only objects always draw on top in spawn order
- A scene-wide background image in every scene type: choose an image, repeat it on either axis, and set its scale and offset (anchored to the world by its top-left corner, so it scrolls and zooms with the camera) from a Background section at the top of the Scene tab. Edits are undoable and saved with the scene, and an Image checkbox in the rail's Overlays block hides it while editing
- Text objects in every scene type: add one from the Add menu, then set its string, font (Game or Debug), font size and colour from the Text section of the Render panel. The object's size is its box, so text is a single line cropped at the box edge, and it is drawn at screen resolution at any zoom. It moves, scales, rotates, clones and undoes like any other object
- A camera anchor for generic objects such as text: set Anchor to Camera in the Render section and the object is positioned in pixels from the top-left of the view (typed as Screen X and Screen Y) and stays put as the camera moves or zooms, so it works as a HUD label. It draws on top of the world, and it is not picked or dragged on the canvas
- Sprite sheets and animated sprites in every scene type: define a sheet in a Sprites tab (image, size, cells and gap), name sprites as ranges of cells by dragging across the image, then set an object's Render type to Sprite Sheet and pick a sheet and sprite. Each object sets its own speed, loop and flip. The sheets are saved with the scene, and deleting one that is in use is refused. A Player tab, in every scene type, picks the sprite the player plays in each of its states: idle, run, jump and fall for the platformer, standing and walking for the shooter, and waiting, aiming and shot in flight for artillery's tanks. The platformer is seeded with the Kenney sprites and its player is mirrored when it runs left
- Events and player states in every scene type. Each scene type defines in code the events it emits and the states of its player, and the editor binds them to reactions: the Player tab for the player's states and events, and the Events tab for the scene's own events, with a list of the latest events as they fire while the scene plays. A state has a sprite and a hook for when it starts and when it stops. The reactions are Play sound (a WAV file from `assets/sound-effects/`), Fade background, Flash screen, Fade screen, Shake screen and Play animation (a sprite played once on the object the event is about). Each has a Test button while the scene is Stopped, bindings are saved with the scene and undoable, and a reference to something that is missing warns and does nothing. New scenes are seeded with the sounds they have always made
- Sound playback by name through an audio system that knows nothing about events
- Shared scene renderer, interaction, camera, state, collision, serialization, and audio foundations
- Shared `WorldScene` foundation for scene types
- An authored store that is the single source of truth for saved scene data; the live world and all editor-session state (selection, undo/redo history, dirty flag, active tool, viewport, debug overlays) are built from it and never leak into the save file
- Typed `EditorCommand` payloads (a `std::variant`, not a type enum plus optional fields) so most new per-object edits reuse an existing payload rather than adding a new command type
- Explicit authored object concept identity, independent of runtime behaviour
- Editor presentation (Dear ImGui, tooling panels, scene editors) structurally separated from runtime/scene code, enforced at the CMake level: `prune_runtime` (no ImGui) and `prune_editor` are separate build targets, and the test suite links only `prune_runtime`
- Cross-platform builds: Windows (MSVC) and Linux (GCC 13 and Clang 18) verified in CI, with the test suite run under AddressSanitizer (Windows and Linux) and UndefinedBehaviorSanitizer (Linux), and macOS (Apple Clang) built and run locally
- Platformer scene slice
- Artillery game slice
- Simple Shooter scene slice

The first real editor tooling pass was completed when I added the transform gizmo. It was intentionally small: selected authored objects show a visible manipulation affordance, and movement starts from the handle rather than from arbitrary object-body dragging.

This mattered because it shifted Prune from "objects can be edited through panels" towards "the viewport itself is becoming an editor surface" which is what users will expect from a live editor/runtime.

## Current scene slices

The current scenes are proof slices. They are deliberately small, but they exercise different parts of the editor/runtime boundary.

They are not intended to be complete games yet, maybe one day.

### Platformer

The Platformer slice currently proves:

- Gravity
- Jumping
- Ground checks
- Solid platforms
- Hazards
- Player reset
- Animated player: idle, run, jump and fall sprites, and mirroring when facing left
- Player states (idle, running, jumping, falling) and a player-hit event that reactions can be bound to
- Scene-specific tuning panel
- Scene-specific save/load data

### Artillery

The Artillery slice currently proves:

- Two player
- Individual player state
- Tank states (waiting, aiming, shot in flight) and a tank-hit event, shared by both tanks' bindings
- Randomised levels (3 defined, random on reset)
- Game reset on tank collision
- Scene-specific tuning panel
- Scene-specific save/load data

### Simple Shooter

The Simple Shooter slice currently proves:

- Player movement
- Facing direction
- Shooting
- Runtime bullet objects
- Enemy movement
- Bullet/enemy collision
- Runtime cleanup
- Player states (standing, walking), a player-fired event and an enemy-destroyed event that carries no subject, because the enemy is a runtime object
- Scene-specific tuning panel
- Scene-specific save/load data
