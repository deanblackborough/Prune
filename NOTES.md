# Notes

What is next. The decisions behind the work, and the reasons for them, are in [DECISIONS.md](DECISIONS.md).

## Next up

Roughly in this order, since each later item leans on something earlier:

1. Behaviour toggles for authored objects. Planned in the [behaviour plan](docs/BEHAVIOUR_PLAN.md), a draft for review.
2. Scene layering, rendering and collision. Rendering includes tiling for sprite and sprite sheet objects, controls named "Tile in X" and "Tile in Y", so a platform or wall repeats one sprite across its size instead of stretching it. The background already tiles, so rename its "Repeat X" and "Repeat Y" to match (label, field, saved key, undo label and the background decision in DECISIONS.md), and use the same two names everywhere. The flags belong on the object's render data, not on `SpriteSheetVisual`, because a state's sprite replaces that whole visual at runtime and would reset them.
3. Grouping.
4. Prefabs/templates. Spawning an object as a reaction waits for these.
5. Asset browser. Sprite sheets and sound files are the first things that want it. Sounds are listed from `assets/sound-effects/`, and a file added to the source folder appears after the next build, as sheet images do.
6. Playable export (native and WebAssembly).

The [events plan](docs/EVENTS_PLAN.md) is built: every scene type's player has states and a Player tab, an Events tab binds the scene's events, and the reactions are Fade background, Play sound, Flash screen, Fade screen, Shake screen and Play animation. The follow-ups it left are under "Medium term".

## Build, portability and CI

- A scripted headless run of the app under the sanitizers. It needs a smoke/headless mode or a dummy SDL video driver.
- A `clang-tidy` pass, including `bugprone-unused-return-value`.
- A review pass before each slice is called done and before its PR: work through the [review checklist](docs/REVIEW_CHECKLIST.md), run `/code-review` on the diff, and keep slices small enough to review.

## Medium term, in no particular order

* Background extras: a background colour, a parallax scroll factor, and telling the user when a background image failed to load
* Simplified asset management
* Text extras: runtime-driven text (the live string is runtime state), wrapping and multiple lines, auto-sizing the box, alignment, outline or shadow, more fonts and a per-font minimum size, and fallback fonts and emoji. For camera-anchored objects: corner and edge anchors, and placing them by dragging on the canvas
* Solid letters and words: text where each letter or word is its own game object with collision. Today a text object is one box that can be made solid
* Polished sample scenes, including platformer collectibles and a coin counter. The coin counter needs runtime-driven text and a counter, and the events plan leaves out variables and counters, so it is its own decision
* Animation follow-ups: a live preview of the picked sprite playing in the Sprite Sheets panel, renaming a sheet or sprite (rewriting references as one undo step), and telling the author at load time when an object names a sheet or sprite that is not there
* Sprite Sheets panel range overlay: it resolves every frame's cell each preview frame and clips afterwards, so a full-sheet range on a 256 by 256 grid is 65,536 resolutions a frame. Clip first by reusing the grid overlay's visible row and column bounds, intersect them with the range, and derive each visible cell's frame number from its row-major index
* Events and states follow-ups: first-frame thumbnails beside the states in the Player tab (if the Sprite Sheets panel's drawing can be reused), friendlier wording for children (a pass over the descriptors, since the scene file stores ids), states for objects other than the player (the Player tab becomes an owner picker or the Events tab takes states too), per-object and per-player bindings so each artillery tank can have its own sound, a repeat while a state lasts (a footstep every third of a second) or animation frame markers, looping sounds that stop when a state ends, and a one-tick change of state at a ledge or on a rotated slope that runs a Stop and a Start each time (if the latest events list shows it, fix it in the scene's state function and not in the framework)
* Artillery: a "Random terrain each round" setting, on by default. A new round (a tank hit or R) replaces the terrain and moves both tanks to a built-in layout, so an authored layout is gone from play until Stop or Reset. With the setting off it is kept, and a Breakable toggle for terrain becomes worth adding
* Scene file versioning, needed before the first release that is not a pre-release, since compatibility starts there
* Grid snapping on all tools, with a UI option rather than a setting
* Object locking and protection. Decide first whether an operation is forbidden by the scene concept or locked by the author, and keep those two policies separate
* More robust collision shapes and collision options

## Long term, in no particular order

* Input mapping and rebinding
* Scene settings panel for background colour, music and other scene-wide options (the Background section in the Scene tab would fold in)
* Game UI panels
* Pathfinding support
* Full audio mixer
* Native playable export
* WebAssembly playable export
* Card scene
* Puzzle scene
* Many more scene tools
