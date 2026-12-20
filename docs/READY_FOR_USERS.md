# Ready for users

The core editor/runtime loop is now working, but that does not mean Prune is ready for you to invest any meaningful time in it just yet.

I will consider Prune ready for early external users when someone unfamiliar with the codebase can create, edit, run, save, reload, and understand a small scene without modifying C++ or relying on undocumented project knowledge.

## Core editor/runtime

- [x] Open the application.
- [x] Select objects in the viewport.
- [x] Move authored objects using the move tool.
- [x] Resize authored objects using the scale tool.
- [x] Rotate authored objects using the rotate tool.
- [x] Duplicate authored objects.
- [x] Delete authored objects.
- [x] Undo and redo editor changes.
- [x] Save and load scenes.
- [x] Reset runtime state without discarding current authored changes.
- [x] Pause and play scene runtime from the shared editor toolbar.
- [x] Preserve scene behaviour after loading.
- [x] Protect runtime-only objects from accidental editing and persistence.
- [x] Play sound effects from events, with the sound picked from a folder and bound in the editor.

## Editor workflow

- [x] Select a scene type when creating a new scene.
- [ ] Provide reliable new, open, save, save-as, and saved-scene reload workflows.
- [x] Track unsaved authored changes through editor commands, undo, redo, save, and load.
- [x] Show the current dirty state clearly in the editor.
- [x] Support Ctrl+S for normal scene saving.
- [ ] Warn before closing, reloading, or replacing a scene with unsaved changes.
- [x] Provide consistent Reset and Pause/Play runtime controls.
- [ ] Provide an explicit saved-scene reload workflow.
- [x] Add explicit authored-object render ordering.
- [ ] Apply grid snapping consistently across applicable editor tools.
- [ ] Provide object locking or protection for authored objects that should not be changed accidentally.

## Scene editing

- [ ] Provide a usable asset workflow that does not require editing source code.
- [ ] Allow sprites and audio resources to be selected and configured through the editor.
- [ ] Expose useful authored-object behaviour through editor controls.
- [x] Provide editor-facing event and reaction configuration, including audio playback.
- [x] Support a scene-wide background image.
- [ ] Support other scene-wide configuration such as background colour and music.
- [x] Support text objects placed in the world.
- [x] Support HUD text anchored to the screen.
- [x] Support sprite sheets, with named sprites picked visually and animated objects.
- [x] Animate each scene type's player by state, with a sprite picked per state in the Player tab.
- [ ] Support text driven by runtime state, such as a coin counter.
- [ ] Introduce scene file versioning before external users create files that need long-term compatibility.

## Proof Prune works and is usable

- [ ] Provide at least one polished example for each supported scene type.
- [ ] Ensure errors such as missing assets and invalid scene files are reported clearly.
- [ ] Document how to build, launch, create, edit, run, save, and reload a scene.
- [ ] Ensure a new user can complete the basic workflow without reading the engine source.
- [ ] Provide at least one practical way to package or share a playable scene. (This may be a simple zip of the scene file and assets, or a small standalone executable.)

## Build and portability

- [x] Build and run on Linux with GCC and Clang, not just Windows/MSVC.
- [x] Build and run on macOS with Apple Clang.
- [ ] Run CI on macOS as well as Windows and Linux.
- [x] Run CI across a GCC, Clang, and MSVC compiler matrix.
- [x] Run the test suite under AddressSanitizer (Windows and Linux) and UndefinedBehaviorSanitizer (Linux) in CI.
- [ ] Run a scripted headless session under the sanitizers (the runtime/editor split this needed is done; still needs a smoke/headless mode or a dummy SDL video driver).
- [x] Add a `.clang-format` config enforced in CI.
- [ ] Add a `clang-tidy` pass.

*Until all or the majority of the above is checked, please consider Prune an active 2D game engine and editor prototype rather than something you can depend.

## Completed phases

Two phases are complete: the short-term hardening pass below, and a follow-on architecture
refactor that made the authored/runtime/editor boundary explicit and enforced (see
[Architecture direction](ARCHITECTURE.md) and [DECISIONS.md](../DECISIONS.md)). Feature work has resumed, with
the rotation tool, background images, text objects and animated sprites landing first.

The hardening pass:

- [x] Initial implementation of dirty-state tracking for persistent editor-authored changes.
- [x] Keep editor command changes synchronised with the current authored state through execution, undo, redo, save, and runtime reset.
- [x] Add a Ctrl+S shortcut using the existing scene save workflow.
- [x] Add an explicit runtime reset that restores the current in-memory authored state and removes runtime-only objects.
- [x] Add consistent Reset and Pause/Play controls to the editor without marking the scene dirty.
- [x] Add authored object z-index ordering.
- [x] Persist and restore object ordering through scene save files.
- [x] Add basic editor actions for moving selected objects forward or backward in render order.

My development plan is tracked in [NOTES.md](../NOTES.md), which says what is next.
