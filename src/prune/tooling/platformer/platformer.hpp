#pragma once

#include <string_view>

#include "prune/scene/platformer/platformer_animation.hpp"
#include "prune/scene/platformer/platformer_state.hpp"
#include "prune/scene/scene.hpp"
#include "prune/scene/sprite_sheet.hpp"
#include "prune/tooling/editor/tracked_settings_table.hpp"

namespace prune {

  class Platformer {
  public:
    void draw(Scene& scene, PlatformerState& state);

  private:
    void draw_animation(Scene& scene, PlatformerState& state);
    void draw_animation_slot(Scene& scene, PlatformerState& state,
                             const SpriteSheetLibrary* library,
                             PlatformerAnimationState animation_state);
    void draw_slot_sheet_row(Scene& scene, PlatformerState& state,
                             const SpriteSheetLibrary* library,
                             PlatformerAnimationSlot& slot,
                             std::string_view slot_name);
    void draw_slot_sprite_row(Scene& scene, PlatformerState& state,
                              const SpriteSheetLibrary* library,
                              PlatformerAnimationSlot& slot,
                              std::string_view slot_name);

    tooling::editor::tracked_settings_table::SceneSettingsEditTracker
        m_settings_tracker;
  };

} // namespace prune
