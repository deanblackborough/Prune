#include "prune/scene/scene_event_descriptors.hpp"

#include <algorithm>

namespace prune::scene_event_descriptors {

  const EventDescriptor*
  find(std::span<const EventDescriptor> scene_type_events,
       std::string_view id) noexcept {
    if (const auto shared = std::ranges::find(scene, id, &EventDescriptor::id);
        shared != scene.end()) {
      return &*shared;
    }

    const auto own =
        std::ranges::find(scene_type_events, id, &EventDescriptor::id);

    return own != scene_type_events.end() ? &*own : nullptr;
  }

} // namespace prune::scene_event_descriptors
