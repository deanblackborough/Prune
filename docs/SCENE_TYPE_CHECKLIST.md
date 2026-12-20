# Scene type checklist

Use this when adding or reviewing a scene type.

The goal is not to create a plugin API. The goal is to keep each scene responsible only for what makes it different.

## Required scene-owned pieces

A scene type should define:

- Scene type id
- Scene label
- Default scene file path
- Scene-specific state
- Scene-specific behaviour
- Scene-specific concepts/object meanings
- Scene-specific factories/default objects
- Scene-specific save/load data
- Scene-specific inspector section
- Scene-specific tool/panel content where needed
- Its player concept, its events and its player's states (see "Events and states checks")

## Shared editor/runtime pieces it should reuse

A scene type should not reimplement:

- Viewport ownership
- Editor camera foundations
- Game camera foundations
- Grid rendering
- Generic object rendering
- Generic object selection flow
- Generic inspector shell
- Outliner shell
- Basic save/load wrapper flow
- View-centre object placement helper
- Runtime object protection rules

## Object semantics checks

For each authored object type, define:

- What is this object called in this scene?
- What is its purpose?
- Is it selectable?
- Is it editable?
- Is it movable?
- Is it persistent?
- Is it solid?
- What are its collision rules?
- Is colour only presentation, or is behaviour incorrectly depending on it?

For each runtime object type, define:

- What creates it?
- What destroys it?
- Should it appear in the outliner?
- Should it be selectable?
- Should it ever be saved?
- How should debug overlays identify it?

## Events and states checks

The editor binds what happens, and the scene type says what can happen. A scene type should:

- Name its player concept (`player_concept_id()` and `player_concept_label()`), or leave it empty if it has no player. The Player tab appears only for a scene type that names one.
- List the events it really emits (`event_descriptors()`), each with an id, a label, an owner and whether the event has a subject. Nothing generic, and nothing that never fires, because every row the editor shows must be able to fire. The ids are `<owner>.<name>`, the scene file stores them, and nothing parses one.
- Emit an event about an authored object, such as the player or a tank, with that object as its subject, and an event about a runtime object, such as a bullet or a spawned enemy, with no subject.
- List the states of its player (`state_descriptors()`), and work out the current state each tick with a pure function that is tested without a scene. The behaviour reports the state with `report_state` and never emits a state's Start or Stop itself.
- Seed its bindings when a new scene is made, so the scene sounds and animates as it should before anyone opens the editor. Clear them in `reset_runtime_state()` and seed them in `restore_defaults()`, as it does for sprite sheets.
- Keep gameplay code free of audio. A sound is a reaction bound to an event, not a call from the behaviour.

## Input checks

A scene type should be clear about:

- Which input belongs to gameplay?
- Which input belongs to editor tools?
- What happens when the UI owns keyboard input?
- What happens when the UI owns mouse input?
- What happens when the scene is paused?
- Can the editor camera and game camera both be used safely?

## Save/load checks

Before calling a scene type stable enough for the prototype:

- New scene works.
- Save works.
- Load works from the same scene type.
- Load works when another scene type is currently active.
- Runtime objects are not saved.
- Scene-specific state survives round trip.
- Event and state bindings survive the round trip, and a new scene comes with its seeded bindings.
- A binding that names an event, state, sound, sheet or sprite that is not there still loads, and is flagged rather than crashing.
- Selection is valid after load.
- Camera state is sensible after load.
- Invalid/missing object ids are repaired or reset.

## Tooling checks

Before generic editor tools act on a scene object, check:

- The object is selectable.
- The object is editable.
- The object is movable if the tool moves it.
- The object is not runtime-only unless explicitly allowed.
- The action should be recorded by undo/redo.
