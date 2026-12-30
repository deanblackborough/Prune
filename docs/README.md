# Documentation

- [Building Prune](BUILDING.md): dependencies, configure and build for Windows and Linux, running the app, and how CI is set up
- [What Prune does today](FEATURES.md): the current feature list and what each scene slice proves
- [Architecture direction](ARCHITECTURE.md): what the shared editor owns, what a scene type owns, and the editor model
- [Ready for users](READY_FOR_USERS.md): the checklists that decide when Prune is ready for other people, and the phases already completed
- [Scene type checklist](SCENE_TYPE_CHECKLIST.md): what to define when adding or reviewing a scene type
- [Review checklist](REVIEW_CHECKLIST.md): the mistakes to look for at the end of each slice, before the PR
- [Events and player states plan](EVENTS_PLAN.md): the plan that authored events, player states and reactions were built from
- [Behaviour toggles plan](BEHAVIOUR_PLAN.md): draft plan for adding and removing object behaviour in the editor

Two files sit at the top of the repository because they are read more often:

- [DECISIONS.md](../DECISIONS.md) records why certain paths are being taken or deliberately avoided
- [NOTES.md](../NOTES.md) tracks what is next

## Documentation stance

It is too early for heavy internal documentation.

Useful documentation now:

- The [README](../README.md) explaining the project goal and where to look next
- [NOTES.md](../NOTES.md) tracking what is next
- [DECISIONS.md](../DECISIONS.md) recording why
- Short comments where C++ intent is not obvious
- The [scene type checklist](SCENE_TYPE_CHECKLIST.md)
- The [review checklist](REVIEW_CHECKLIST.md)

Too early:

- Full API docs
- Deep class documentation
- Plugin author guide
- Long tutorials

The code is still moving too quickly. Documentation should help decision-making without fossilising unfinished architecture.
