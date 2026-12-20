#include "prune/scene/event_dispatch.hpp"

namespace prune {

  std::vector<Reaction>
  reactions_for_events(std::span<const SceneEvent> events,
                       const EventBindingLibrary& bindings) {
    std::vector<Reaction> reactions;

    for (const SceneEvent& event : events) {
      const EventBinding* binding = bindings.find_event(event.id);

      if (binding == nullptr) {
        continue;
      }

      reactions.insert(reactions.end(), binding->reactions.begin(),
                       binding->reactions.end());
    }

    return reactions;
  }

} // namespace prune
