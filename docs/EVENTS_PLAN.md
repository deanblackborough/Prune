# Events and player states: first-pass plan

Status: draft for review. Nothing is built. The first five decisions below were agreed in discussion,
though the ids and descriptor shapes inside them are my detail. The rest are my proposals. Each open
point needs an answer before the slice it affects starts.

## Goal

Let an author say what happens when something occurs in a scene, without writing code: "when the
player is hit, play this sound", or "while the player runs, show this sprite and play a footstep every
third of a second". Later, "shake the screen" or "flash it red".

The code decides what can happen: each scene type defines its events and the states of its player. The
editor decides what happens in response. Prune stays a sandbox for quick scaffolding that children can
use, so the model is deliberately small. An event runs a list of reactions and forgets them. There are
no conditions, variables, counters, chaining or flow control.

## Decisions

* **Events and states are defined in code, per scene type.** They are static descriptors, the same
  shape as `ObjectConcept` and `SceneDescriptor`, with no dynamic registration. A descriptor has an id,
  a label and an owner: the concept it is about (`platformer.player`, `artillery.tank`) or, for
  something about the whole scene such as a round resetting, the scene type. A scene type lists its own
  the way it lists `scene_creation_actions()` today. An event id is `<owner>.<name>` and a state id is
  `<owner>.<set>.<name>`, and those ids are what the scene file stores.
* **Only what a scene type really emits exists.** There are no generic events such as "any object was
  touched", so every row the editor shows can fire. The panel never lists something that cannot do
  anything.
* **Bindings are one scene-level table**, grouped by owner in the panel, not per object. Bullets and
  spawned enemies are runtime objects with nothing authored to hang a binding on.
* **Reactions are fire and forget.** An event runs its reactions in order and forgets them. There are
  no conditions, variables, counters, chaining, delays or flow control such as next level or restart.
* **Everything on the player is a first-class state.** A state is a named condition of an object within
  a set, and a set holds one state at a time. The platformer's movement set is Idle, Running, Jumping
  and Falling. A concept can later have more than one set, such as movement and facing. If something
  lasts and the author might want to attach something to it, it is a state. A moment with no duration
  (hit, fired, destroyed) is an event.
* **Behaviours report state, and the framework derives the events.** Each tick a scene's behaviour
  works out which state its player is in, with a pure function (the platformer's
  `platformer_animation_state` is the model), and reports it. The framework compares that with what it
  recorded last tick. On a change it emits "exited" for the old state and then "entered" for the new
  one, into the same queue as ordinary events. Nobody emits those by hand, so a scene cannot forget one
  or fire it twice. The first report after Stop or Reset is recorded silently, so nothing fires when a
  scene starts.
* **The current state is runtime state.** It lives in `ObjectRuntimeState` beside the animation fields,
  is never saved, and Stop and Reset start it again from nothing (see "Runtime state has one home on
  `GameObject`" in DECISIONS.md).
* **A state has three hooks**: what happens when it starts, when it stops and while it lasts. "While"
  is two things. One is a sprite, a sustained binding, which is what the platformer's animation slots
  are today. The other is a repeat, a list of reactions that runs every N seconds while the state
  lasts, for footsteps. The first run comes N seconds after the state starts, and a sound on starting
  to run goes in "starts". A looping sound that has to stop when a state ends is not fire and forget,
  so it is out.
* **A reaction is one of a closed set, held in a `std::variant`**, the idiom `EditorCommandPayload`
  already uses. It acts on the event's subject (the object the event is about) or on the screen, never
  on an object picked by hand. The first reaction is Play sound. Screen shake, a screen flash or fade
  and a one-shot animation come later (slice 3).
* **Bindings are scene data.** They are held on `SceneState` as a library beside `background` and
  `sprite_sheets`, saved under an `events:` key, and kept out of the authored store and `WorldState`
  for the reasons given for the sheets. One command, `EventBindingsChange`, carries whole-library
  before and after snapshots, so dirty state, undo, redo and the Stopped gate need no new machinery.
  Editing a binding enters the undo history. The events a running scene emits never do (see
  "Undo/redo through editor commands").
* **The scene dispatches, not `App`.** After its own update the scene turns the tick's events into
  reactions. A reaction that changes the world runs inside the tick, so it obeys Pause, Stop and
  Reset. A Play sound reaction becomes a request that the scene holds until `App` collects it, as it
  collects `pending_scene_events()` today, so scene code still never touches audio.
* **`AudioSystem` plays sounds and knows nothing about events.** `map_event_to_sound`, `handle_events`,
  `play_event` and the `scene_event.hpp` include go, and `App::init_audio` stops hard-coding sounds and
  mappings. This supersedes "Audio remains a code baseline until effects UI is designed".
* **A sound is a WAV file in `assets/sound-effects/`, referred to by its file name.** The folder is
  scanned the way sheet images are (`list_sheet_images`), so a new sound needs no code change. This is
  the first piece of the asset browser, brought forward, and the browser takes the list over later.
* **A missing reference warns and never crashes.** A binding that names a sound that is not there, or
  an event or state the scene type no longer defines, still loads. The panel flags it and the
  dispatcher skips it.
* **New scenes are seeded to sound as they do today.** The four hard-coded mappings become seeded
  bindings in each scene type that emitted them, so all three scenes sound as they do now. A scene
  file with no `events:` section loads with no bindings, so older scenes are silent until bound.
* **Editing stays Stopped only.** What stands in for adjusting a sound while the scene plays is a test
  button on every reaction and a live view of events as they fire.

## What each scene type defines (first pass)

* **Platformer**, owner `platformer.player`. States: Idle, Running, Jumping and Falling, the four the
  animation function returns today. Event: the player is hit, which is a hazard or falling out of the
  world.
* **Simple shooter**, owners `simple_shooter.player` and `simple_shooter.enemy`. States: Standing and
  Walking, from the `is_moving` test in `update_player`. Events: the player fires, an enemy is
  destroyed.
* **Artillery**, owner `artillery.tank`, kept per tank. States: Waiting, Aiming and Shot in flight,
  from `current_turn` and `projectile_active`. Events: a tank is hit, and the round resets (owned by
  `artillery`, the scene type).

`player_jumped` becomes "Jumping starts" and artillery's `player_fired` becomes "Shot in flight
starts", so neither stays as an event. The shooter's shot has no duration worth attaching to, so it
stays an event. `player_hit` means two different things in two scene types today, and the owner in its
new id keeps them apart. `round_reset` is emitted today with nothing bound to it.

## Plan

Slice 0 is the only one that reworks built code, so it goes first. It also stands alone: the shooter
and artillery players can animate once it is in. Slices 1 to 3 are the events themselves, and slice 2
is interface over a data model that is settled by then.

0. **Player states and state-driven sprites.** Descriptors for each scene type's state sets, and one
   pure state function per scene type. The platformer's exists, the shooter's reads the player's
   velocity, and artillery's reads whose turn it is and whether a projectile is in flight. A report
   function records the state in `ObjectRuntimeState` and says whether it changed. It emits nothing
   yet. The animation slots lift out of `PlatformerSettings::animations` into the new bindings
   library: per state a sheet, a sprite, a speed and a loop flag, as today. The library, its `events:`
   section (a `states:` list for now), `EventBindingsChange` and its apply and undo in `WorldScene`
   arrive here, and each scene type's `reset_runtime_state()` clears or reseeds it as it does for the
   sheets. The framework, not the behaviour, writes `sprite_sheet_override`, after the scene's update
   and before `advance_sprite_animations`, with the animation ADR's rules unchanged: a state change
   restarts the frames, two states sharing a sprite keep playing, an empty entry leaves the object's
   own look, and the mirror stays the scene's job (the platformer sets it from `facing`).
   `WorldScene::sprite_sheet_users` counts the bindings, so the platformer's own override of it goes.
   The platformer's Animation section becomes a shared Player states section in the Scene tab that
   works for every scene type, and the `platformer: animations:` key goes. A new platformer scene is
   seeded as it is today: the `kenney` sheet, its four creature sprites, and the four states bound to
   them. The other two scene types are not seeded, so their players keep their own look until an
   author picks sprites.
   * Done means: a table of inputs and the state each should give, for each scene type; tests of the
     report function (the first report is silent, a change is seen, the same state is not, and Stop
     starts again); the platformer's sprite-choice behaviour tests moved over to read from the
     bindings; round-trip, validation and clamp tests for the new section; a contract test of change,
     undo, redo, save and load; a refused delete for a sheet that a state uses; and a click-through by
     hand of the section in all three scene types.
1. **Events and bindings, sound only.** Event descriptors per scene type. `SceneEvent` gains a subject
   (a `GameObjectId`), the five global ids and the `scene_events` constants go, and the emit sites
   (seven today) use descriptors. The report function now emits "exited" and "entered". The bindings
   library gains event entries, and the state entries gain starts, stops and a repeat. The reaction
   type starts with Play sound. A pure dispatcher turns the tick's events and the bindings into the
   reactions to run, and the scene runs them. Time in a state, for the repeat, is runtime state and
   advances only while playing. A sound list (`list_sounds`, beside `list_sheet_images`),
   `AudioSystem::play(name)`, `init_audio` loading every WAV it finds and `App` draining sound
   requests replace the hard-coded mappings. Proposed limits in `defaults.hpp`: eight reactions per
   hook, a repeat of 0.1 to 10 seconds, and names as for sheets. Until slice 2 the bindings are
   written by hand in the scene file, as the sheets were.
   * Done means: dispatcher tests (an event runs its reactions in order; an unbound event does
     nothing; an unknown sound or id is skipped; a state change runs "exited" before "entered"; a
     repeat fires every N seconds and starts again on a state change; a paused scene fires nothing);
     round-trip and validation tests; a scene test that a new platformer scene asks for its jump sound
     on entering Jumping and its hit sound on a hazard, and that Stop and Reset clear pending
     requests; and, by ear, all three scene types sound as they do today.
2. **The Events panel.** A tab beside Sprite Sheets. It lists the scene type's owners, and under each
   the events ("When it...") and the states ("While it is..."). An event shows its reactions. A state
   shows its sprite and its starts, stops and repeat. Reactions are added, removed and reordered, a
   sound is chosen from the folder list, and every reaction has a test button. A row that names
   something missing is flagged, and an entry for something the scene type no longer defines can be
   deleted. While playing, the row that fires flashes and a short list shows the latest events with
   their subject. That list is editor session state, not `WorldState`, because the simulation never
   reads it, and it is cleared on Stop. The panel is in `prune_editor`, and `Ui::build` reports a sound
   to test the way it reports `new_scene_requested`, for `App` to play. It reads like this, as
   information rather than layout:

       Platformer > Player
         When it...
           is hit .............. explosion.wav     [test]
         While it is...
           Idle ................ kenney / creature-idle
           Running ............. kenney / creature-run     every 0.3 s: step.wav   [test]
           Jumping ............. kenney / creature-jump    starts: jump.wav        [test]
           Falling ............. kenney / creature-fall

   `step.wav` is only an example, as the folder holds jump, shoot and explosion today.

   * Done means: tests for the command (apply, undo, redo, dirty, refused while running) and for the
     latest-events list (it keeps the last few, and Stop clears it), and a click-through by hand for
     the panel itself.
3. **More reactions, one at a time.** Each is a struct, a scene-file form with validation and limits,
   an executor, a widget, a test button and a test. Candidates, in no order: screen shake, a screen
   flash or fade, and playing an animation once on the subject. The screen effects need runtime effect
   state that the scene holds (timers, cleared on Stop) and a renderer hook: a shake offsets the drawn
   world, and a flash or fade draws a rectangle over the viewport. Whether a fade covers the HUD is
   decided when it starts. A one-shot animation writes the same `sprite_sheet_override` as a state's
   sprite and wins until it finishes. Spawning an object is not here, because it needs prefabs.
   * Done means: per reaction, a test of the executor and of its scene-file form, and a click-through
     of its test button.
4. **Docs.** A decision in DECISIONS.md for events and states, with "Audio remains a code baseline
   until effects UI is designed" and the platformer-owned slots in "Animation plays from runtime
   state" marked as superseded. NOTES.md. The README's event and audio lines and checklist items.
   `docs/SCENE_TYPE_CHECKLIST.md`, so a scene type is asked to define its events and its player's
   states.

## Out of scope

Conditions, variables and counters (a coin counter needs them, along with runtime-driven text, and is
a separate decision). Chaining a reaction into another event. Delays and sequences. Flow control: next
level, restart, win and lose. A level-end event, which needs a goal object and a way to move between
scenes, and neither exists. Looping sounds that stop when a state ends. Animation frame markers (a
footstep uses the repeat, and markers would be authored in the Sprite Sheets panel). States for
objects other than the player. Generic events for any object. Per-object bindings, and per-player
bindings in artillery. Volume, pitch and panning. Spawning an object as a reaction. Events defined by
the author. Editing bindings while the scene runs.

## Open points

* **Where a state's sprite is edited.** Slice 0 needs somewhere, and the cheapest is a shared Player
  states section in the Scene tab: the platformer's Animation section made generic. Slice 2 can leave
  it there or move it into the Events tab, so Running's sprite, sounds and footsteps sit in one row. I
  would move it. One state should be one place, and "only show what can do something" argues for a
  single list. If you would rather keep it in the Scene tab, slice 2 shows the starts, stops and repeat
  without the sprite.
* **The repeat.** It is in the plan as every N seconds, with the first run after N seconds. Footsteps
  are the headline use and it is one number per state. If you would rather leave it out of the first
  pass, slice 1 gets smaller and nothing else changes.
* **How a state's hooks read.** With `player_jumped` gone, the jump sound lives under Jumping, as
  "starts". A child looking for "when it jumps" will look under "When it...". I would word the hooks
  as "starts jumping" and "stops jumping" on the state's row. The labels are yours to word, and so are
  the events' (the platformer's hit is a hazard or a fall followed by a respawn, so "is hit" may be the
  wrong word).
* **Sounds added while the app runs.** A file dropped into `assets/sound-effects/` appears after the
  next build, as sheet images do. A Refresh button on the sound list is cheap if that is annoying for
  the children.
* **Artillery's two tanks share bindings.** "Aiming starts" fires for either tank. A different sound
  per player needs per-player bindings, which this plan does not have.
* **Flicker.** States come from physics. A one-tick flicker of `grounded` (ledge edges, rotated
  slopes) is invisible in an animation but would repeat a sound on every exit and entry. I have not
  checked whether it happens. The latest-events list in slice 2 would show it at once, and the fix
  belongs in the scene's state function, which could read the coyote timer the platformer already
  keeps, not in the framework.
* **Existing saves.** Scene files saved before slice 0 lose their platformer animation slots, because
  the `animations:` key goes, and files saved before slice 1 are silent. The save compatibility
  decision allows both, and New scene reseeds. It is also why slice 0 is best done before scene file
  versioning.
