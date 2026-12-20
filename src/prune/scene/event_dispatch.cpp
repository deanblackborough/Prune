#include "prune/scene/event_dispatch.hpp"

namespace prune {

  std::vector<Reaction>
  reactions_for_events(std::span<const SceneEvent> events,
                       const EventBindingLibrary& bindings) {
    std::vector<Reaction> reactions;

    for (const SceneEvent& event : events) {
      const std::vector<Reaction>* bound =
          bindings.find_reactions(event.kind, event.id);

      if (bound == nullptr) {
        continue;
      }

      reactions.insert(reactions.end(), bound->begin(), bound->end());
    }

    return reactions;
  }

} // namespace prune
