#pragma once

#include <array>
#include <span>
#include <string_view>

#include "prune/scene/event_descriptors.hpp"
#include "prune/scene/scene_event.hpp"

namespace prune::scene_event_descriptors {

  inline constexpr std::string_view owner = "scene";

  inline constexpr std::array<EventDescriptor, 1> scene{{
      {scene_events::started, "Scene:Start", owner},
  }};

  [[nodiscard]] const EventDescriptor*
  find(std::span<const EventDescriptor> scene_type_events,
       std::string_view id) noexcept;

} // namespace prune::scene_event_descriptors
