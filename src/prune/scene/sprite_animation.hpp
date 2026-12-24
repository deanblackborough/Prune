#pragma once

#include "prune/scene/game_object.hpp"
#include "prune/scene/game_object_manager.hpp"
#include "prune/scene/sprite_sheet.hpp"

namespace prune {

  void advance_animation(ObjectRuntimeState& state, int frame_count,
                         float frames_per_second, bool loop, float dt) noexcept;

  [[nodiscard]] float one_shot_duration(int frame_count,
                                        float frames_per_second) noexcept;

  void advance_sprite_animations(GameObjectManager& objects,
                                 const SpriteSheetLibrary& library, float dt);

  void advance_preview_one_shots(GameObjectManager& objects,
                                 const SpriteSheetLibrary& library, float dt);

} // namespace prune
