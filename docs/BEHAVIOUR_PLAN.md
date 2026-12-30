# Behaviour toggles: first-pass plan

Status: draft for review, 2026-12-30. Nothing here is built. The first draft's open points are
answered and folded in.

## Goal

Let an author change what an object does without writing code: a platform that kills, a word the
player can stand on, a wall a bullet breaks, a saw that slides back and forth.

An object's kind (platform, hazard, wall) gives it its default behaviour. Toggles add to that or take
away from it. A platform with Deadly ticked is a lava floor, and a hazard with Deadly unticked is
decoration.

## Where we are

Behaviour comes from the object's concept. The one switch is "Collision Solid", and it only partly
works:

* **Platformer:** only platforms are honoured. A solid text box is walked through.
* **Artillery:** it is never read. Tanks and terrain lines block shells whatever it says.
* **Shooter:** any solid object blocks movement, but bullets only stop on walls.

## Decisions

Agreed in discussion:

* Toggles can give an object behaviour its kind does not normally have, and remove behaviour it does.
* Collected objects come back when the player is hit. A vanishing block that stayed gone could leave
  part of a level out of reach until Reset.
* Collectible is in this pass, without a score.
* Artillery gets Solid only. Keeping an authored layout from round to round is a separate item in
  NOTES.md.

Proposed here:

* **Toggles are defined in code, per scene type.** A scene type says which toggles it offers for an
  object. Only a toggle that does something there is shown, as with events.
* **Behaviour code reads the toggle and not the concept.** "Is this deadly" is
  `behaviour.deadly`, not "is this a hazard". The concept still says what the object is, which
  toggles it is offered and what they start as.
* **The factory sets the defaults and the file stores the values.** There is no third "inherit" state.
* **A toggle is on or off, with at most a few numbers.** No conditions, counters, timers or "when X,
  do Y". What happens when a toggle fires is bound in the Events tab, as now.
* **Touching** means overlapping, or, for a solid object, resting against it on any side. Every
  on-touch toggle uses this one test.

## What each scene offers

| Scene | Offered to | Toggles |
|---|---|---|
| Platformer | Platform, Hazard, Text | Solid, Deadly, Collectible, Bouncy, Moves |
| Shooter | Wall, Text | Solid, Stops bullets, Breakable |
| Artillery | Terrain line, Text | Solid |

The player, the markers (Player Start, Enemy Spawn), enemies, runtime objects and camera-anchored
objects are offered nothing.

Defaults: a platform, a wall and a terrain line start Solid, a wall also starts with Stops bullets,
and a hazard starts Deadly. Everything else starts off.

| Toggle | Effect | Numbers |
|---|---|---|
| Solid | Blocks movement. In artillery it also blocks shells | none |
| Deadly | Touching it sends the player back to the start, and fires `Player:Hit` | none |
| Collectible | Touching it removes it until the player is hit, and fires `Player:Collected` | none |
| Bouncy | Landing on it launches the player upwards. Needs Solid | strength |
| Moves | Slides between where it was placed and an offset, carrying the player | offset x, y, speed |
| Stops bullets | A bullet ends here | none |
| Breakable | A bullet removes it until Reset, and fires `Shooter:Object broken` | none |

Combinations need no special rules. Solid and Collectible is a block that vanishes when touched.
Deadly and Moves is a saw. If an object is both Deadly and Collectible, Deadly wins.

Every collectible fires the same `Player:Collected`, so they all share one reaction, and nothing
counts them. Stop and Reset bring everything back.

## In the editor

A Behaviour section in the Object tab, open by default, above "Collision / Editor / Lifecycle":

```text
v Behaviour
    Solid         [x]
    Deadly        [x]
    Collectible   [ ]
    Bouncy        [ ]
    Moves         [x]
      Offset X    96
      Offset Y    0
      Speed       48
```

* It is editable only while Stopped, and each change is one undo step.
* Numbers show only when their toggle is on. Turning a toggle off keeps them.
* "Collision Solid" moves here from the flags section.
* The solid readouts in the scene sections ("Can Ground Player", "Blocks Player", "Stops
  Projectiles", "Projectile Collision") go, and the concept descriptions say they describe defaults.
* Bouncy is greyed out unless Solid is on.
* With the Bounds overlay on, a deadly object is outlined in red.

## Data

```cpp
struct Bounce {
  bool enabled = false;
  float strength = 400.0f;

  [[nodiscard]] bool operator==(const Bounce&) const = default;
};

struct Patrol {
  bool enabled = false;
  float offset_x = 96.0f;
  float offset_y = 0.0f;
  float speed = 48.0f;

  [[nodiscard]] bool operator==(const Patrol&) const = default;
};

struct ObjectBehaviour {
  bool persistent = true;
  bool deadly = false;
  bool collectible = false;
  bool stops_bullets = false;
  bool breakable = false;
  Bounce bounce{};
  Patrol patrol{};

  [[nodiscard]] bool operator==(const ObjectBehaviour&) const = default;
};
```

* `solid` stays in `CollisionSettings`, where shared collision and the camera-anchor rule use it.
* Collecting or breaking an object sets a new `removed` flag in `ObjectRuntimeState`. The authored
  `active` and `visible` fields are not touched, so bringing things back cannot turn on something
  the author switched off.
* A `GameObject::present()` helper, `lifecycle.active && !runtime.removed`, replaces the
  `lifecycle.active` test wherever code draws, collides or picks.
* `enabled` plus values, rather than `std::optional`, keeps the numbers when a toggle is off and lets
  the existing checkbox and drag widgets bind to the fields.
* A scene type returns a `std::span<const BehaviourToggle>` for an object, beside
  `state_descriptors()` and `event_descriptors()`.
* `ObjectChange` already snapshots the whole object, so undo needs no new command. The edit tracker
  compares named fields in `tracked_property_table.cpp`, so the new ones must be added there or an
  edit is silently not recorded.
* Toggles are saved per object under a `behaviour:` key. A missing value is a load error and not a
  silent "off", which would disarm a hazard. A scene saved before a slice adds a value has to be made
  again, which the no-old-saves decision allows.
* `behaviour.id` is only used to clean up finished runtime objects. The concept id can do that, so
  `behaviour.id` and its `runtime.behaviour` key can go in slice 1.

## Plan

Each slice works on its own and stops for review.

1. **Deadly, in the platformer.** The whole path for one toggle: field, offered list, Behaviour
   section, undo, save and load, hazard default, and the touching test. Without that test a solid
   deadly platform never hurts, because the player is pushed out before any overlap is checked.
   * Done means: a deadly platform kills from above, below and the side, including a rotated one;
     an unticked hazard is harmless; undo, save, load and Reset behave.
2. **Solid everywhere.** The checkbox moves into the section, and the platformer and artillery honour
   it on any object. Tanks always block, since they are the players.
   * Done means: a solid text box can be stood on in the platformer and stops a shell in artillery.
3. **Collectible**, with the `Player:Collected` event, the `removed` flag and `present()`. A player
   hit clears the flags. Stop and Reset rebuild the objects from the authored store as now.
   * Done means: a collected object is not drawn and does not collide, it comes back when the
     player is hit, and an object the author switched off stays off.
4. **Bouncy.** The resting check must ignore a pad that has just launched the player, or the player
   counts as grounded for one tick.
5. **Stops bullets and Breakable, in the shooter**, with the `Shooter:Object broken` event. A broken
   object uses the same `removed` flag.
6. **Moves, in the platformer.** The largest slice. The position is a pure function of elapsed time
   and the authored position, both runtime state. Movers update first, then carry a player resting on
   them. The selected object shows its end position in the viewport.
7. **Docs.** A DECISIONS.md entry, NOTES.md, FEATURES.md, the ready-for-users checklist and the scene
   type checklist.

## Out of scope

Conditions, counters, scores and timers, so no crumble-after-a-second. Changing an object's kind.
Toggles on the player. Toggles on enemies, because spawned ones come from the factory and would not
copy the authored one, which waits for prefabs. Deadly in the shooter, which needs a rule for what a
hit does to the player. New artillery toggles, because each round replaces the terrain: they wait for
the terrain setting in NOTES.md. Paths with more than two points. Being crushed between a mover and
a solid. Editing several objects at once.

## Open points

None. The three in the first draft were answered on 2026-12-30 and are under Decisions.
