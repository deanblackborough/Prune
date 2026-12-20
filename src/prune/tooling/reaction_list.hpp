#pragma once

#include <string_view>

#include "prune/scene/event_bindings.hpp"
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
  };

  void draw_reaction_list(const ReactionListContext& context,
                          SceneEventKind kind, std::string_view id,
                          std::string_view detail);

} // namespace prune::tooling
