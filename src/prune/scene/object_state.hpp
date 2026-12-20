#pragma once

#include <string_view>

#include "prune/scene/event_bindings.hpp"
#include "prune/scene/game_object.hpp"
#include "prune/scene/game_object_manager.hpp"
#include "prune/scene/scene_event.hpp"

namespace prune {

  bool report_state(ObjectRuntimeState& runtime, std::string_view state);

  bool report_state(GameObject& object, std::string_view state,
                    SceneEventQueue& events);

  void apply_state_sprite(GameObject& object,
                          const EventBindingLibrary& bindings);

  void apply_state_sprites(GameObjectManager& objects,
                           const EventBindingLibrary& bindings);

  [[nodiscard]] int
  count_active_objects_with_concept(const GameObjectManager& objects,
                                    std::string_view concept_id) noexcept;

  [[nodiscard]] bool
  any_active_object_in_state(const GameObjectManager& objects,
                             std::string_view concept_id,
                             std::string_view state_id) noexcept;

} // namespace prune
