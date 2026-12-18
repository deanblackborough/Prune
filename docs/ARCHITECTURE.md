# Architecture direction

The project is moving towards this rule:

> A new scene type should only need to define what makes it different.

That means a scene type should not need to reimplement generic viewport access, camera access, object manager access, grid access, generic rendering flow, generic editor interaction, or basic save/load plumbing.

The current architecture is intentionally not a plugin system, not an ECS, and not a general-purpose engine API. The code is still being shaped around concrete scene slices first.

Authored objects carry an explicit z-index so render order can be edited deliberately and persisted with the scene, and an architecture pass has since made the authoring boundary explicit: the authored store is the single source of truth for saved data, the live world is rebuilt from it, editing is only possible while a scene is Stopped, and editor presentation (Dear ImGui, tooling, scene editors) is structurally separated from runtime/scene code down to the CMake target level (`prune_runtime` has no ImGui dependency at all). See [DECISIONS.md](../DECISIONS.md) for the reasoning. With that in place, the next focus is picked up in [NOTES.md](../NOTES.md).

## Editor model

Prune separates shared object editing from scene-specific behaviour.

The generic inspector shows shared object data and scene meaning; the scene-specific inspectors show what that object does in the current scene type.

- Scene meaning: What this object is in the context of the scene, authored or created by the runtime, selectable, editable, the purpose and collision rules.
- Scene type section: What the object is doing in the scene; for example, if it is the player, are they ready to shoot, is there a cooldown, what is the current speed, and so on.
