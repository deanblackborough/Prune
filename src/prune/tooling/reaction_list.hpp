#pragma once

#include <string>
#include <string_view>

#include "prune/scene/event_bindings.hpp"
#include "prune/scene/event_descriptors.hpp"
#include "prune/scene/recent_events.hpp"
#include "prune/scene/scene_event.hpp"
#include "prune/tooling/editor/edit_tracker.hpp"
#include "prune/tooling/reaction_row.hpp"

namespace prune {

  class Scene;

} // namespace prune

namespace prune::tooling {

  struct ReactionListContext {
    Scene& scene;
    EventBindingLibrary& library;
    const EventBindingLibrary& before;
    editor::EditTracker<EventBindingLibrary>& tracker;
    SoundChoices& sounds;
    bool editable = true;
    bool background_missing = false;
    const SpriteSheetLibrary* sheets = nullptr;
  };

  void draw_reaction_list(const ReactionListContext& context,
                          SceneEventKind kind, std::string_view id,
                          std::string_view detail,
                          std::string_view subject_concept);

  void draw_event_block(const ReactionListContext& context,
                        const EventDescriptor& descriptor,
                        const RecentEvents* recent);

  [[nodiscard]] std::string state_hook_title(std::string_view owner,
                                             std::string_view state_label,
                                             SceneEventKind kind);

} // namespace prune::tooling
