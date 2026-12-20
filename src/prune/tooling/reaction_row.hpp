#pragma once

#include <optional>

#include "prune/scene/event_bindings.hpp"
#include "prune/scene/reactions.hpp"
#include "prune/tooling/editor/edit_tracker.hpp"

namespace prune::tooling {

  struct ReactionRowContext {
    editor::EditTracker<EventBindingLibrary>& tracker;
    const EventBindingLibrary& before;
    bool editable = true;
    bool background_missing = false;
  };

  struct ReactionRowResult {
    std::optional<EventBindingLibrary> finished_edit;
    bool test = false;
    bool remove = false;
  };

  [[nodiscard]] ReactionRowResult
  draw_reaction_row(Reaction& reaction, const ReactionRowContext& context);

} // namespace prune::tooling
