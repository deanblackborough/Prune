#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "prune/scene/event_bindings.hpp"
#include "prune/scene/event_descriptors.hpp"
#include "prune/scene/game_object_manager.hpp"
#include "prune/scene/recent_events.hpp"
#include "prune/scene/sprite_sheet.hpp"
#include "prune/tooling/editor/edit_tracker.hpp"
#include "prune/tooling/reaction_row.hpp"

namespace prune {

  class Scene;

  class PlayerPanel {
  public:
    void draw(Scene& scene);
    void reset();
    void discard_pending_edits() noexcept {
      m_tracker.reset();
      m_hook_tracker.reset();
    }

  private:
    void validate_selection(const std::vector<StateDescriptor>& states);
    void draw_state_list(const std::vector<StateDescriptor>& states,
                         const EventBindingLibrary& library,
                         const SpriteSheetLibrary* sheets,
                         const GameObjectManager& objects,
                         std::string_view player);
    void draw_state_fields(Scene& scene, EventBindingLibrary& library,
                           const SpriteSheetLibrary* sheets,
                           const StateDescriptor& state, bool editable);
    void draw_sheet_row(Scene& scene, EventBindingLibrary& library,
                        const SpriteSheetLibrary* sheets,
                        std::string_view state_id, const StateSprite& shown);
    void draw_sprite_row(Scene& scene, EventBindingLibrary& library,
                         const SpriteSheetLibrary* sheets,
                         std::string_view state_id, const StateSprite& shown);
    void draw_speed_row(Scene& scene, EventBindingLibrary& library,
                        std::string_view state_id, const StateSprite& shown);
    void draw_loop_row(Scene& scene, EventBindingLibrary& library,
                       std::string_view state_id, const StateSprite& shown);
    void draw_state_hooks(Scene& scene, EventBindingLibrary& library,
                          const SpriteSheetLibrary* sheets,
                          const StateDescriptor& state, bool editable,
                          bool background_missing);
    void draw_player_events(Scene& scene, EventBindingLibrary& library,
                            const SpriteSheetLibrary* sheets, bool editable,
                            bool background_missing,
                            const RecentEvents* recent);
    void draw_unused_bindings(Scene& scene, EventBindingLibrary& library,
                              std::span<const StateDescriptor> defined,
                              bool editable);
    void commit_abandoned_edit(Scene& scene,
                               const EventBindingLibrary& library);

    std::string m_selected_state;
    tooling::editor::EditTracker<EventBindingLibrary> m_tracker;
    tooling::editor::EditTracker<EventBindingLibrary> m_hook_tracker;
    tooling::SoundChoices m_sounds;
  };

} // namespace prune
