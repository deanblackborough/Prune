#include "prune/scene/event_dispatch.hpp"

namespace prune {

  std::vector<DispatchedReaction>
  reactions_for_events(std::span<const SceneEvent> events,
                       const EventBindingLibrary& bindings) {
    std::vector<DispatchedReaction> reactions;

    for (const SceneEvent& event : events) {
      const std::vector<Reaction>* bound =
          bindings.find_reactions(event.kind, event.id);

      if (bound == nullptr) {
        continue;
      }

      for (const Reaction& reaction : *bound) {
        reactions.push_back(DispatchedReaction{reaction, event.subject});
      }
    }

    return reactions;
  }

} // namespace prune
