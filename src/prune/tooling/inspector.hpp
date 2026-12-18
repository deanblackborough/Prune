#pragma once

#include <array>
#include <optional>

#include "prune/core/defaults.hpp"
#include "prune/editor/editor_command.hpp"
#include "prune/scene/editor_selection.hpp"
#include "prune/scene/game_object.hpp"
#include "prune/scene/game_object_manager.hpp"
#include "prune/scene/scene.hpp"
#include "prune/tooling/editor/tracked_property_table.hpp"

namespace prune {

  class Inspector {
  public:
    void draw_editing(Scene& scene);
    void draw_details(Scene& scene, const Camera& camera);

  private:
    void draw_selected(Scene& scene);
    void draw_selected_actions(Scene& scene);
    void draw_scene_meaning(Scene& scene);
    void draw_properties(Scene& scene, GameObjectManager& objects,
                         EditorSelection& selection);
    void draw_text_properties(Scene& scene, GameObject& selected,
                              bool text_field_was_active);
    void draw_sprite_sheet_properties(Scene& scene, GameObject& selected);
    void draw_computed(GameObjectManager& objects, EditorSelection& selection,
                       const Camera& camera);
    void draw_flags(Scene& scene, GameObjectManager& objects,
                    EditorSelection& selection);

    void sync_rename_buffer(const GameObject* selected);
    std::optional<GameObjectId> m_rename_target_id;
    tooling::editor::tracked_property_table::ObjectEditTracker
        m_object_edit_tracker;
    std::array<char, 128> m_rename_buffer{};
    std::array<char, k_max_text_length + 1> m_text_buffer{};
    bool m_text_field_active = false;
  };
} // namespace prune
