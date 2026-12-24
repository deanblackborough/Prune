# Events and player states: first-pass plan

Status: built, slices 0 to 5. This is the plan the work followed, kept for its reasoning and the
mock-ups. The decision it led to is "Events, states and reactions are defined in code and bound in one
scene-level table" in DECISIONS.md, and what was left for later is in NOTES.md. Where this text and the
code differ, the code wins. The first seven decisions below were agreed in discussion, and the answers
to the open points on 2026-12-20 are folded into the rest of the plan.

## Goal

Let an author say what happens when something occurs in a scene, without writing code: "when the
scene starts, fade the background in", "when the player is hit, play this sound", or "while the player
runs, show this sprite". Later, "shake the screen", "flash it red" or "play a footstep every third of
a second while the player runs".

The code decides what can happen: each scene type defines its events and the states of its player. The
editor decides what happens in response, from two tabs: Player for everything about the player, and
Events for the scene and everything else. Prune stays a sandbox for quick scaffolding that children
can use, so the model is deliberately small. An event runs a list of reactions and forgets them. There
are no conditions, variables, counters, chaining or flow control.

This is the finished result, drawn as a mock-up in the editor's colours and not as a screenshot:

![The finished Player and Events tabs](images/events-plan-overview.svg)

*The platformer's Player tab while editing, and the shooter's Events tab while playing, with the row
that fires outlined. A dashed frame names the slice that builds each part. The small pictures beside
the states are first-frame thumbnails, which slice 0 adds if the Sprite Sheets panel's drawing can be
reused. All the pictures in this plan show what it describes and do not fix the layout.*

## Decisions

* **Events and states are defined in code, per scene type.** They are static descriptors, the same
  shape as `ObjectConcept` and `SceneDescriptor`, with no dynamic registration. A descriptor has an id,
  a label and an owner: the concept it is about (`platformer.player`, `artillery.tank`) or, for
  something about the whole scene, the scene (`scene`) or its scene type (`artillery`). A scene type
  lists its own the way it lists `scene_creation_actions()` today, and names its player concept if it
  has one. An event id is `<owner>.<name>` and a state id is `<owner>.<set>.<name>`, and those ids are
  what the scene file stores. An id is an opaque key: owners contain dots, and `artillery` is a prefix
  of `artillery.tank`, so an id cannot be split back into its parts. The descriptor's owner field is the
  only source of grouping, and nothing parses an id.
* **Only what a scene type really emits exists.** There are no generic events such as "any object was
  touched", so every row the editor shows can fire. The panel never lists something that cannot do
  anything.
* **Bindings are one scene-level table**, grouped by owner, not per object. Bullets and spawned enemies
  are runtime objects with nothing authored to hang a binding on, so an event about one names its
  concept and carries no subject.
* **Reactions are fire and forget.** An event runs its reactions in order and forgets them. There are
  no conditions, variables, counters, chaining, delays or flow control such as next level or restart.
* **Everything on the player is a first-class state.** A state is a named condition of an object within
  a set, and a set holds one state at a time. The platformer's movement set is Idle, Running, Jumping
  and Falling. A concept can later have more than one set, such as movement and facing. If something
  lasts and the author might want to attach something to it, it is a state. A moment with no duration
  (hit, fired, destroyed) is an event.
* **The editor shows the table through two tabs.** They are filters on the owner, not two stores, and a
  binding appears in exactly one of them. The **Player** tab shows the scene type's player concept: its
  states, with a sprite for each and what each starts and stops, and the events about it, such as
  being hit. It exists only for a scene type that names a player concept, and is always labelled
  Player. The **Events** tab shows every other owner, the scene first, and the live list of recent
  events. A state's sprite is edited in the Player tab from slice 0 and never moves.
* **The scene is an owner from the first events slice.** Every world scene emits `scene.started`,
  labelled `Scene:Start`, when play begins from the initial state. That is Play from Stopped, and
  Reset, which is the same thing again. Resuming from Pause does not fire it. A scene type adds events
  of its own, such as artillery's `Artillery:Round reset`, which is emitted today with nothing bound to
  it. Neither has a subject. This makes the Events tab real in every scene type from the start, so the
  tab bar does not change from one scene type to the next. It also lets the first events slice prove
  the whole pipeline on the smallest case, before any existing emit site is moved. The scene has no
  states in this plan.
* **Selecting the player selects the Player tab.** The player is the one object with a tab of its own,
  so when the selection changes to an object of the scene type's player concept, in the Outliner or by
  a click in the viewport, `Ui` selects the Player tab on the next frame. It acts on the change and not
  on the selection, so the Object tab stays usable while the player stays selected. Only a user's
  click counts as a change. `Ui` compares the selected object's id with the previous frame's, and
  takes the new scene's selection as the previous id when the scene is replaced, so a new or loaded
  scene, which selects the player itself, does not ask for the tab, and neither does Stop or Reset
  selecting the same id again.
  This is a first answer to an awkward case, and it is looked at again when other objects get states.
* **Labels are terse: the entity, then the event.** A state's hooks read `Player Running:Start` and
  `Player Running:Stop`, and any other event reads `Scene:Start`, `Player:Hit` or `Enemy:Destroyed`.
  The entity is the owner's label, and a state hook adds the state's label. The wording is plain on
  purpose for this version, and friendlier wording for children is a later pass. The labels live in the
  descriptors and the scene file stores ids, so rewording them touches no saved file.
* **Behaviours report state, and the framework derives the events.** Each tick a scene's behaviour
  works out which state its player is in, with a pure function (the platformer's
  `platformer_animation_state` is the model), and reports it. The framework compares that with what it
  recorded last tick. On a change it emits the old state's Stop and then the new state's Start, into
  the same queue as ordinary events. Nobody emits those by hand, so a scene cannot forget one or fire
  it twice. The first report after Stop or Reset is recorded silently, so no state starts just because
  play began.
* **The current state is runtime state.** It lives in `ObjectRuntimeState` beside the animation fields,
  is never saved, and Stop and Reset start it again from nothing (see "Runtime state has one home on
  `GameObject`" in DECISIONS.md).
* **A state has a sprite and two hooks.** The sprite is a sustained binding, held for as long as the
  state lasts, which is what the platformer's animation slots are today. The hooks are what happens
  when the state starts and when it stops. A reaction that repeats while a state lasts, such as a
  footstep every third of a second, is out for now, and so is a looping sound that has to stop when a
  state ends, because that is not fire and forget.
* **A reaction is one of a closed set, held in a `std::variant`**, the idiom `EditorCommandPayload`
  already uses. It acts on the event's subject (the object the event is about), on the scene or on the
  screen, never on an object picked by hand. The first reaction is Fade background and the second is
  Play sound (slice 2). Screen shake, a screen flash and a one-shot animation come later (slice 4). A
  reaction that needs a subject is offered only on events that have one, so the panel never offers
  something that cannot run.
* **The first reaction is Fade background.** It moves the background's alpha from one value to another
  over a number of seconds, so a scene can fade its background in when it starts. It needs no asset,
  it shows in every scene type, and it proves that a reaction can change what is drawn and not only
  what is heard. It changes a runtime alpha and nothing authored: the background gains no opacity
  field. From and to are both explicit, so a fade in at the start is one reaction that does not
  depend on what the alpha is now. A fade to a value alone would need an authored starting opacity,
  which is a new field in the Background section, in `BackgroundChange`, in the scene file and in the
  renderer, so it waits. Another change to the background, such as a colour tint, slots in the same
  way.
* **Bindings are scene data.** They are held on `SceneState` as a library beside `background` and
  `sprite_sheets`, saved under an `events:` key (states from slice 0, events from slice 1), and kept
  out of the authored store and `WorldState` for the reasons given for the sheets. One command,
  `EventBindingsChange`, carries whole-library before and after snapshots, so dirty state, undo, redo
  and the Stopped gate need no new machinery. Editing a binding enters the undo history. The events a
  running scene emits never do (see "Undo/redo through editor commands").
* **Effect state is runtime state, and lives in `WorldState`.** A fade changes what is drawn for the
  whole scene, not for an object, so it goes beside the event queue and not in `ObjectRuntimeState`.
  The rules are the same as for the current state: never saved, never undoable, never in the authored
  store, and Stop and Reset clear it where they clear the queue. The renderer reads it through the
  `SceneState` it already receives.
* **The scene dispatches, not `App`.** After its own update the scene turns the tick's events into
  reactions. A reaction that changes the world, or the effect state, runs inside the tick, so it obeys
  Pause, Stop and Reset. A Play sound reaction becomes a request that the scene holds until `App`
  collects it, as it collects `pending_scene_events()` today, so scene code still never touches audio.
* **`AudioSystem` plays sounds and knows nothing about events.** `map_event_to_sound`, `handle_events`,
  `play_event` and the `scene_event.hpp` include go, and `App::init_audio` stops hard-coding sounds and
  mappings. This supersedes "Audio remains a code baseline until effects UI is designed".
* **A sound is a WAV file in `assets/sound-effects/`, referred to by its file name.** The folder is
  scanned the way sheet images are (`list_sheet_images`), so a new sound needs no code change. This is
  the first piece of the asset browser, brought forward, and the browser takes the list over later.
* **A missing reference warns and never crashes.** A binding that names a sound that is not there, or
  an event or state the scene type no longer defines, still loads. The panel flags it and the
  dispatcher skips it. A fade in a scene with no background image is flagged too, and runs without
  effect.
* **New scenes are seeded to sound as they do today.** The four hard-coded mappings become seeded
  bindings in each scene type that emitted them, so all three scenes sound as they do now, with one
  limit. A state is sampled at the end of a tick, so a transition that begins and ends inside one tick
  never fires: a jump into a ceiling ends the tick falling, so it plays no sound where today's event
  would. Artillery also reports its tank states between the controls and the projectile, so a shot that
  hits terrain on its first update still starts and stops Shot in flight. No scene is seeded with a
  fade: a new scene has no background, so there would be nothing to fade, and the fade is there to be
  bound.
* **Old scene files are not supported.** The save compatibility decision in DECISIONS.md already lets
  scene files break during this phase, and this plan adds no migration. The `platformer: animations:`
  key goes, and a file with no `events:` section loads with no bindings. Each release provides a valid
  scene file for each scene type, and compatibility waits for the first release that is not a
  pre-release.
* **Editing stays Stopped only.** What stands in for adjusting a reaction while the scene plays is a
  Test button on every reaction, which a fade offers while Stopped, and a live view of events as they
  fire.
* **The tab bar stays narrow, and a state is a list with its fields under it.** The sidebar is 24% of
  the window, 320 to 380 px (`editor_layout.cpp`), and by the README screenshots a character is about
  7 px wide. Five tabs with today's labels would need about 380 px for the Simple Shooter, against
  300 to 330 available. With the scene-type tab renamed Scene and Sprite Sheets renamed Sprites they
  need about 270. A row for one state with every field on it would be about 80 characters wide and the
  sidebar holds 42 to 45, so the Player tab shows the states as a short list and the selected state's
  fields under it, the way the Sprite Sheets tab shows a selector and then its fields.

![Today's tab labels overflow a 304 px sidebar and the renamed ones fit](images/events-plan-tab-bar.svg)

*The tab bar at its narrowest, a 320 px sidebar with 304 px inside. A 1440 px window gives 330 px, which
today's labels would still overflow.*

## What each scene type defines (first pass)

Every scene type also lists `scene.started`, `Scene:Start`, and every state also has a Start and a Stop
hook, such as `Player Running:Start`.

| Scene type | Player concept | Player tab: states | Player tab: events | Events tab |
| --- | --- | --- | --- | --- |
| Platformer | `platformer.player` | Idle, Running, Jumping, Falling | `Player:Hit` | `Scene:Start` |
| Simple shooter | `simple_shooter.player` | Standing, Walking | `Player:Fired` | `Scene:Start`, `Enemy:Destroyed` (`simple_shooter.enemy`) |
| Artillery | `artillery.tank`, kept per tank | Waiting, Aiming, Shot in flight | `Tank:Hit` | `Scene:Start`, `Artillery:Round reset` (`artillery`) |

The platformer's states are the four the animation function returns today, and its hit is a hazard or
falling out of the world. The shooter's come from the `is_moving` test in `update_player`. Artillery's
come from `current_turn` and `projectile_active`. Artillery's two tanks share their bindings, so
`Tank Aiming:Start` fires for either one and the Player tab says so. A different sound for each tank
would need per-player bindings, which this plan does not have.

`player_jumped` becomes `Player Jumping:Start` and artillery's `player_fired` becomes
`Tank Shot in flight:Start`, so neither stays as an event. The shooter's shot has no duration worth
attaching to, so it stays an event. `player_hit` means two different things in two scene types today,
and the owner in its new id keeps them apart. `round_reset` becomes `artillery.round_reset`, the scene
type's first event.

## Plan

Slice 0 reworks built code and stands alone, in two parts: 0a is a behaviour-neutral platformer
refactor, and the shooter and artillery players can animate once 0b is in. Slice 1 is the smallest whole case of an event, the scene's own, so it proves the pipeline before
any existing emit site is touched. Slices 2 and 3 move today's sounds onto it, states first and then
events. Slice 4 adds reactions.

The pipeline that slices 1 to 3 build is drawn below. A tag on a box says which slice builds it, and a
box with no tag exists today.

![How an event travels, from the scene's behaviour through the queue and the dispatcher to the
renderer and the audio system](images/events-plan-flow.svg)

0. **Player states and the Player tab**, in two parts. 0a is a behaviour-neutral refactor of the
   platformer, so a regression in its animation shows up apart from the new panel's extras, and 0b adds
   the shooter and artillery. **0a:** Descriptors for the platformer's state set, and its one pure state
   function, which exists today. A report function
   records the state in `ObjectRuntimeState` and says whether it changed. It emits nothing yet. `Scene`
   gains a virtual that names the player concept, beside the ones it has today. The animation slots lift
   out of `PlatformerSettings::animations` into the new bindings library: per state a sheet, a sprite,
   a speed and a loop flag, as today. The library, its `events:` section (a `states:` list for now),
   `EventBindingsChange` and its apply and undo in `WorldScene` arrive here, and each scene type's
   `reset_runtime_state()` clears or reseeds it as it does for the sheets. The framework, not the
   behaviour, writes `sprite_sheet_override`, after the scene's update and `advance_sprite_animations`,
   so a finished one-shot gets its sprite back that tick, with the animation ADR's rules unchanged: a state change restarts the
   frames, two states sharing a sprite keep playing, an empty entry leaves the object's own look, and
   the mirror stays the scene's job (the platformer sets it from `facing`) and combines with the
   object's own authored flip, so a state sprite keeps a mirror set on the object, as artillery's
   second tank has (`GameObject::mirrored()`).
   `WorldScene::sprite_sheet_users` counts the bindings, so the platformer's own override of it goes.
   The Player tab arrives with it, in `prune_editor`, drawn from the descriptors so one panel serves
   every scene type that names a player. The tab bar becomes Object, Scene, Player and Sprites, and
   `scene_tools_label()`, which only the tab reads, goes. The platformer's Animation section and its
   `draw_animation` code leave `tooling/platformer`, and the `platformer: animations:` key goes. The
   tab lists the states, one row each with the sprite's name, and shows the selected state's sheet,
   sprite, speed and loop under the list. Edits are disabled unless Stopped. A new platformer scene is
   seeded as it is today: the `kenney` sheet, its four creature sprites, and the four states bound to
   them. It reads like this, as information rather than layout:

       Platformer > Player tab
         States
           Idle ........ creature-idle
           Running ..... creature-run      now
           Jumping ..... creature-jump
           Falling ..... creature-fall
         Running: sheet kenney, sprite creature-run, 12 fps, loop on

   ![Slice 0: the Player tab in the platformer while Stopped, and in artillery while
   playing](images/events-plan-slice-0.svg)

   *One panel serves both scene types, drawn from their descriptors. Artillery's two tanks are in two
   states, so two rows are marked, a note says the bindings apply to both tanks, and edits are disabled
   while it plays. The small pictures are the thumbnails, if they can be reused.*

   * Done means for 0a: a table of inputs and the state each should give, for the platformer; tests of
     the report function (the first report is silent, a change is seen, the same state is not, and Stop
     starts again); the platformer's sprite-choice behaviour tests moved over to read from the
     bindings; round-trip, validation and clamp tests for the new section; a contract test of change,
     undo, redo, save and load; a refused delete for a sheet that a state uses; and, by hand, the tab
     bar fitting at 320 px in the platformer and a click-through of its Player tab.

   **0b:** The shooter's state function reads the player's velocity, and artillery's reads whose turn it
   is and whether a projectile is in flight. Both scene types name their player concept and get
   descriptors, so the Player tab appears for them. A row starts with a thumbnail of the sprite's first
   frame if the Sprite Sheets panel's drawing of sheet images can be reused for it, and if not the
   thumbnails wait and nothing else changes. While playing the tab marks every state a player is in,
   read from the runtime state, so artillery's two tanks can light two rows, and artillery's tab says
   that its bindings apply to both tanks. `Ui` gains a one-shot request to select a tab, which it
   honours on the next frame, and asks for the Player tab when the selection changes to an object of
   the scene type's player concept, in the Outliner or by a click in the viewport. The other two scene
   types are not seeded, so their players keep their own look until an author picks sprites. The
   artillery half of the picture above is 0b.

   * Done means for 0b: a table of inputs and the state each should give, for the shooter and
     artillery; a test of the check that turns a selection change into a request for the Player tab (a
     change to a player-concept object asks, the same selection again does not, and neither does any
     other object); and, by hand, the tab bar fitting at 320 px in the other two scene types, the
     current state marked while playing, selecting the player in the Outliner and in the viewport
     opening the Player tab without trapping the Object tab, and a click-through of the tab in all
     three scene types.
1. **Scene events and the Events tab.** The whole pipeline on its smallest case: events that belong to
   the scene, with no subject, no state and no existing emit site to move.
   * Event descriptors (id, label, owner), with the scene as an owner. The shared scene layer defines
     `scene.started` once and each scene type lists its events, adding its own. Artillery's
     `round_reset` becomes `artillery.round_reset`, labelled `Artillery:Round reset`, with its constant
     gone and its emit site changed only in the id. The other four global ids and `AudioSystem`'s
     mappings stay until slice 3.
   * `scene.started`, labelled `Scene:Start`, is emitted when play begins from the initial state, which
     is Play from Stopped and Reset, since Reset is the same thing again, and not when a Paused scene
     resumes. `WorldScene::play_runtime()` is `noexcept` and a queue push can allocate, so it sets a
     flag and the scene emits the event at the start of its next `update()`. Stop clears the flag with
     the queue. A frame can render before any tick runs, and Stop and Reset have already put the
     background back to opaque, so the first frame would show it fully before the fade's `from` applies.
     The scene therefore reports that a start is pending, and `App` runs one tick before rendering when
     it does.
   * The bindings library gains an event list: an event id and its reactions. The reaction type is a
     `std::variant` with one alternative for now, `FadeBackground {from_alpha, to_alpha, seconds}`,
     with a scene-file form, validation and limits. Proposed limits in `defaults.hpp`: alpha 0 to 1,
     0.1 to 30 seconds, and eight reactions per event.
   * A pure dispatcher turns the tick's events and the bindings into the reactions to run, and the
     scene runs them after its own update. A paused or Stopped scene fires nothing.
   * `WorldState` gains an effects member beside the event queue: the background's alpha and the fade
     running on it. `enter_stopped_state()` clears it where it clears the queue. Running a fade sets
     the alpha to `from` at once, moves it in a straight line to `to` and leaves it there until Stop or
     Reset. A fade started while another runs replaces it. A pure `advance_fade(fade, dt)` does the
     stepping, in the manner of `advance_animation`, and the scene calls it only while playing.
   * `SceneRenderer::draw_background` applies the alpha to the cached texture on every frame, back to
     opaque when no fade runs because the texture outlives the frame, and skips the draw at zero. The
     shipped backgrounds are RGB PNGs with no alpha channel, which SDL loads with no blending, and SDL
     ignores the alpha on such a texture, so `background_texture()` sets `SDL_BLENDMODE_BLEND` when it
     creates the texture.
   * The Events tab arrives beside the Player tab, so the tab bar becomes Object, Scene, Player, Events
     and Sprites. It lists the scene's events, each with a list of reactions. A reaction is a row with
     its type, its fields, a Test button and a remove button, and the row widget is shared with the
     Player tab later. A scene with no background image flags the fade. While playing, the row that
     fires flashes and a short list shows the latest events. That list is editor session state, not
     `WorldState`, because the simulation never reads it, and it is cleared on Stop. It reads like
     this, as information rather than layout:

         Events tab
           Scene:Start ........ Fade background 0 to 1 over 2 s    [test]
           Latest events (while playing)
             0:00.0  Scene:Start

     ![Slice 1: the Events tab in the platformer while Stopped and while playing, and the background
     fading in](images/events-plan-slice-1.svg)

     *While playing, the row that fires is outlined and its fields are locked. A fade's Test button is
     offered while Stopped.*

   * Test on a fade runs it in the viewport while Stopped. The Events tab calls
     `Scene::preview_reaction()` directly, as the transport buttons call `play_runtime()`, and `App`
     is not involved. The scene starts the fade with a preview flag that lets it advance while
     Stopped, the fade clears itself when it finishes, and Play, Reset and Stop clear it. A Play
     sound reaction's Test in slice 2 takes the same route, and the scene holds the sound request
     until `App` collects it, as it does for a sound a running scene asks for.
   * Done means: tests that `scene.started` is emitted once when play begins from Stopped and again on
     Reset, and not on resume from Pause or on Stop, and that artillery emits `artillery.round_reset`
     when a round resets; dispatcher tests (an event runs its reactions in order; an unbound event
     does nothing; an unknown id is skipped; a paused or Stopped scene fires nothing); `advance_fade`
     tests (it starts at `from`, reaches `to` and stays there, a long frame still lands on `to`, and a
     new fade replaces a running one); a test of the alpha to texture mapping, a pure function;
     round-trip, validation and clamp tests for the event list; a contract test of change, undo, redo,
     save, load and refusal while running; tests that Stop and Reset clear the effect state and that a
     preview advances while Stopped, clears itself and is cleared by Play; and, by hand in all three
     scene types, pick a background (`tile-pattern.png` too, which has no alpha channel), bind the fade
     to `Scene:Start` and press Play to see it fade,
     then Pause to hold it, Reset to run it again, Stop to restore the background and Test to see it
     while Stopped, with the Events tab fitting at 320 px.
2. **State hooks and Play sound.** `SceneEvent` gains a subject (a `GameObjectId`). The report function
   now emits the old state's Stop and then the new state's Start, with the player as the subject.
   State entries in the bindings library gain a Start list and a Stop list of reactions. The reaction
   type gains `PlaySound {name}`, so scene events can play a sound too. The sound plumbing arrives
   with it: a sound list (`list_sounds`, beside `list_sheet_images`), `AudioSystem::play(name)`,
   `init_audio` loading every WAV it finds, and `App` draining the sound requests the scene holds.
   Sounds are keyed by file name from here, and the three mappings that stay until slice 3 switch from
   the `sound_ids` ids to those names at the same time, so each WAV is loaded once.
   `player_jumped` and artillery's `player_fired` stop being events: their emit sites go, along with
   the `player_jumped` mapping, and a new platformer scene is seeded with a jump sound on
   `Player Jumping:Start` and a new artillery scene with a shot sound on `Tank Shot in flight:Start`.
   The other three global ids keep their mappings until slice 3. Proposed limits in `defaults.hpp`:
   eight reactions per hook, and sound names as for sheet image names (file names of up to 64
   characters). The Player tab gains, under the selected state, its Start and Stop hooks, each with
   its reactions and a Test button, titled with the scene's name for its player ("Player", or "Tank"
   in artillery). An empty hook says "Nothing yet." beside its Add button, and so does an unbound
   event on the Events tab. A state's row says how many reactions it has bound. It reads like this:

       Platformer > Player tab
         Jumping: sheet kenney, sprite creature-jump, 8 fps, loop on
           Player Jumping:Start ...... jump.wav    [test]
           Player Jumping:Stop ....... nothing yet

   ![Slice 2: the Player tab with a state's hooks, and one run of the platformer as the framework
   sees it](images/events-plan-slice-2.svg)

   *On the right the platformer runs Idle, Running, Jumping, Falling and Idle. At each change the
   framework emits the old state's Stop and then the new state's Start, and the reactions bound to a
   hook run.*

   * Done means: dispatcher tests (a state change runs the old state's Stop before the new state's
     Start; a hook with nothing bound does nothing; a paused scene fires nothing); round-trip and
     validation tests; a scene test that a new platformer scene asks for its jump sound on entering
     Jumping, and that Stop and Reset clear pending sound requests; tests for the sound list; and, by
     ear, the jump and artillery shot sounds are as they are today.
3. **Player, enemy and tank events.** The four emit sites that remain use descriptors:
   `platformer.player.hit`, `simple_shooter.player.fired`, `simple_shooter.enemy.destroyed` and
   `artillery.tank.hit`. The player's and the tank's events carry their subject, the authored object
   the event is about. The enemy's carries none, because an event about a runtime object names its
   concept and not the object: the shooter removes a destroyed runtime enemy in the same update that
   emits the event, so an id would no longer resolve when the event is logged or run. The last three
   global ids go and the `scene_events` constants with them, apart from `scene.started`, and so do
   `map_event_to_sound`, `handle_events`, `play_event` and `AudioSystem`'s use of `scene_event.hpp`. `App::init_audio` stops hard-coding mappings. New scenes are seeded to sound as
   they do today: hit and enemy destroyed play the explosion, and the shooter's shot plays the shoot
   sound. The Player tab gains an Events section with the player's events, such as `Player:Hit`, and
   the Events tab gains the other owners, so the shooter's enemy appears, with a line saying that the
   player's events are in the Player tab. The latest events list now shows the subject's name where an
   event has one, and it lists state hooks too, such as `Player Walking:Start`, so a flickering state
   shows at once. It reads like this:

       Platformer > Player tab
         Player:Hit ............. explosion.wav    [test]
       Simple shooter > Events tab
         Enemy:Destroyed ........ explosion.wav    [test]

   ![Slice 3: the shooter's Player tab with its fire event, and its Events tab with the enemy's
   destroyed event and the latest events naming their subjects](images/events-plan-slice-3.svg)

   *The shooter's two tabs when the slice is in, with the new parts framed. The latest events list now
   names the subject of each event that has one, and the enemy's has none.*

   * Done means: scene tests that a new platformer scene asks for its hit sound on a hazard, a new
     shooter scene for its shot and enemy sounds, and a new artillery scene for its tank hit sound;
     tests for the latest events list (it keeps the last few, shows the subject and lists state
     hooks, an enemy destroyed has no subject whether the enemy is authored or runtime, and Stop clears
     it); the old mapping code gone; and, by ear, all three scene types sound as they do today.
4. **More reactions, one at a time.** Each is a struct, a scene-file form with validation and limits,
   an executor, a widget, a test button and a test. Decided on 2026-12-20: four reactions, built in
   this order with a stop for review after each: Flash screen, Fade screen, Screen shake and a
   one-shot animation on the subject. The screen effects reuse the effects member and the renderer
   hook from slice 1: a shake offsets the drawn world, and a flash or fade draws a rectangle over the
   viewport. Flash screen has a colour, a strength (its peak opacity), a time and a Cover HUD
   checkbox; it fades from its strength to nothing and then clears, and a new flash replaces a running
   one. Fade screen has a colour (black by default), a from and a to opacity, a time and the same
   checkbox, and like the background fade it holds its last opacity until Stop or Reset; it has its
   own slot in the effects, so a flash can play over a held fade, and a flash that finishes or a
   preview that ends never clears it. Cover HUD is off by default: the
   overlay is then drawn under the camera-anchored objects, so a damage flash leaves the HUD readable,
   and with it on the overlay is drawn over everything. Shake screen has a strength in pixels and a
   time; it is a fixed function of how long it has run (a jolt along x that starts at full strength,
   then a wobble in both directions that shrinks linearly to nothing), so it looks the same at any
   frame rate and can be tested exactly. It moves the camera the world is drawn with, so the
   background and the world shake and the camera-anchored HUD stays still; it clears itself, and a new
   shake replaces a running one. Play animation is a sheet, a sprite and a speed, played once
   through with every frame shown for its full time, and it writes the same `sprite_sheet_override`
   as a state's sprite. It wins until it finishes, even if the object's state changes meanwhile,
   and then the object goes back to its state's sprite or its own look. It acts on the event's
   subject (the dispatcher now hands each reaction its event's subject), so it is offered only on
   state hooks and on events whose descriptor says `has_subject`, not on the scene's events or on
   events about runtime objects, such as an enemy destroyed. Decided on 2026-12-20: a one-shot that
   is triggered while another is playing on the same object is ignored, so every animation is seen
   through; and Test, while Stopped, plays it on every object of the owning kind (both tanks in
   artillery), advancing only those objects and clearing itself when done, and Play, Stop and Reset
   clear it. Spawning an object is not here, because it needs prefabs.
   * Done means: per reaction, a test of the executor and of its scene-file form, and a click-through
     of its test button.
5. **Docs.** A decision in DECISIONS.md for events and states, with "Audio remains a code baseline
   until effects UI is designed" and the platformer-owned slots in "Animation plays from runtime state"
   marked as superseded. The save compatibility decision there gets a line saying that compatibility
   starts with the first release that is not a pre-release, and that each release provides a valid
   scene file for each scene type. NOTES.md. The README's event and audio lines and checklist items.
   `docs/SCENE_TYPE_CHECKLIST.md`, so a scene type is asked to name its player, define its events and
   its player's states. The README, FEATURES.md and the sprite sheets decision name the Animation
   section and the Sprite Sheets tab, which slice 0 changes, so those lines are fixed with slice 0 and
   not left for here.

## Out of scope

Conditions, variables and counters (a coin counter needs them, along with runtime-driven text, and is
a separate decision). Chaining a reaction into another event. Delays and sequences. Flow control: next
level, restart, win and lose. A level-end event, which needs a goal object and a way to move between
scenes, and neither exists. Looping sounds that stop when a state ends. A repeat while a state lasts,
such as a footstep every third of a second, which would be one number per state and a time in the
state held as runtime state. Animation frame markers, which would be authored in the Sprite Sheets
panel and are the other way to time a footstep. States for the scene itself, and for objects other
than the player: when enemies get states they have no tab of their own, so either the Player tab
becomes an owner picker or the Events tab takes states too, and the bindings are already per owner,
so either works. Generic events for any object. Per-object bindings, and per-player bindings in
artillery, so a different sound for each tank has to wait. An authored background opacity, which the
fade does not need. Volume, pitch and panning. Spawning an object as a reaction. Events defined by the
author. Editing bindings while the scene runs. Friendlier labels for children, which is a later pass
over the descriptors. Compatibility with old scene files. Tiling ("Tile in X" and "Tile in Y") of
sprite and sprite sheet objects, which is rendering work listed in NOTES.md. It does not touch the
bindings, but it decides where the flags live: on the object's render data, because a state's sprite
and a one-shot animation both replace the whole `SpriteSheetVisual` through `sprite_sheet_override`
and would reset flags stored there.

Deferred until they matter. A file added to the source `assets/sound-effects/` folder appears after the
next build, as sheet images do, and the asset library covers it later. One dropped into the running
app's own copy of that folder shows in the sound list and is loaded when it is first played. A
flickering state is not handled: states come from physics, so a one-tick change of
`grounded` at a ledge or on a rotated slope would run a Stop and a Start hook each time, which an
animation hides and a sound would not. If it turns out to be a problem, the latest events list shows it
at once, and the fix belongs in the scene's state function, which could read the coyote timer the
platformer already keeps, not in the framework.

Levels. Nothing is built for them and the tabs reserve no room for them. Bindings are scene data, so
if a level turns out to be a scene file, each level has its own states and events with no change here.
Reusing one player across levels is the prefab problem (NOTES.md), and per-level sections in the tabs
would not fix it.

## Open points

None. The open points of the first draft were answered on 2026-12-20 and are folded in above: the
scene's start line, Fade background as the first reaction, no repeat, terse `Entity State:Start`
labels, selecting the player to select the Player tab, thumbnails if the sheet drawing can be reused,
one set of bindings for artillery's two tanks, and no support for old scene files. Sounds added while
the app runs and a flickering state are left until they matter, and are listed under out of scope.
