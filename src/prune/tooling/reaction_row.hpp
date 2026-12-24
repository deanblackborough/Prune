#pragma once

#include <optional>
#include <string>
#include <vector>

#include "prune/scene/event_bindings.hpp"
#include "prune/scene/reactions.hpp"
#include "prune/tooling/editor/edit_tracker.hpp"

namespace prune::tooling {

  class SoundChoices {
  public:
    void refresh();
    void ensure_scanned();
    void reset() noexcept;

    [[nodiscard]] const std::vector<std::string>& names() const noexcept {
      return m_names;
    }

    [[nodiscard]] const std::string& error() const noexcept { return m_error; }

  private:
    std::vector<std::string> m_names;
    std::string m_error;
    bool m_scanned = false;
  };

  struct ReactionRowContext {
    editor::EditTracker<EventBindingLibrary>& tracker;
    const EventBindingLibrary& before;
    SoundChoices& sounds;
    bool editable = true;
    bool background_missing = false;
    const SpriteSheetLibrary* sheets = nullptr;
  };

  struct ReactionRowResult {
    std::optional<EventBindingLibrary> finished_edit;
    bool test = false;
    bool remove = false;
  };

  [[nodiscard]] ReactionRowResult
  draw_reaction_row(Reaction& reaction, const ReactionRowContext& context);

} // namespace prune::tooling
