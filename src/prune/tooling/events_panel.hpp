#pragma once

#include <span>
#include <string_view>

#include "prune/scene/event_bindings.hpp"
#include "prune/scene/event_descriptors.hpp"
#include "prune/scene/recent_events.hpp"
#include "prune/tooling/editor/edit_tracker.hpp"
#include "prune/tooling/reaction_row.hpp"

namespace prune {

  class Scene;

  class EventsPanel {
  public:
    void draw(Scene& scene);
    void reset();

  private:
    void draw_event(Scene& scene, EventBindingLibrary& library,
                    const EventBindingLibrary& before,
                    const EventDescriptor& descriptor, bool editable,
                    bool background_missing, const RecentEvents* recent);
    void draw_unused_events(Scene& scene, EventBindingLibrary& library,
                            bool editable);
    void draw_latest_events(Scene& scene, const RecentEvents* recent);
    void commit_abandoned_edit(Scene& scene,
                               const EventBindingLibrary& library);

    tooling::editor::EditTracker<EventBindingLibrary> m_tracker;
    tooling::SoundChoices m_sounds;
  };

} // namespace prune
