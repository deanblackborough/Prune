#include "prune/tooling/events_panel.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include "prune/editor/editor_command.hpp"
#include "prune/scene/scene.hpp"
#include "prune/scene/scene_event_descriptors.hpp"
#include "prune/tooling/reaction_list.hpp"

namespace prune {

  namespace {

    constexpr ImVec4 k_warning_color = ImVec4(1.0f, 0.65f, 0.3f, 1.0f);
    constexpr float k_fired_outline_seconds = 0.5f;
    constexpr std::string_view k_edit_label = "Change reaction";

    void record(Scene& scene, std::string_view label,
                const EventBindingLibrary& before,
                const EventBindingLibrary& after,
                std::string_view detail = {}) {
      if (before == after) {
        return;
      }

      scene.record_editor_command(
          make_event_bindings_change(label, before, after, detail));
    }

    void hint_text(const char* text) {
      ImGui::PushStyleColor(ImGuiCol_Text,
                            ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
      ImGui::TextWrapped("%s", text);
      ImGui::PopStyleColor();
    }

    [[nodiscard]] bool is_playing(const Scene& scene) {
      return !scene.runtime_stopped() && !scene.runtime_paused();
    }

  } // namespace

  void EventsPanel::reset() {
    m_tracker.reset();
    m_sounds.reset();
  }

  void EventsPanel::draw(Scene& scene) {
    const WorldSceneContext context = scene.world_scene_context();

    if (context.event_bindings == nullptr) {
      reset();
      return;
    }

    EventBindingLibrary& library = *context.event_bindings;
    const EventBindingLibrary before = library;
    const bool editable = scene.runtime_stopped();
    const bool background_missing =
        context.background == nullptr || !context.background->has_image();

    hint_text("Pick what happens when something occurs in the scene.");

    for (const EventDescriptor& descriptor : scene_event_descriptors::scene) {
      draw_event(scene, library, before, descriptor, editable,
                 background_missing, context.recent_events);
    }

    for (const EventDescriptor& descriptor : scene.event_descriptors()) {
      draw_event(scene, library, before, descriptor, editable,
                 background_missing, context.recent_events);
    }

    draw_unused_events(scene, library, editable);
    draw_latest_events(scene, context.recent_events);
    commit_abandoned_edit(scene, library);
  }

  void EventsPanel::draw_event(Scene& scene, EventBindingLibrary& library,
                               const EventBindingLibrary& before,
                               const EventDescriptor& descriptor, bool editable,
                               bool background_missing,
                               const RecentEvents* recent) {
    ImGui::PushID(std::string(descriptor.id).c_str());

    const bool fired =
        recent != nullptr && is_playing(scene) &&
        recent->fired_within(descriptor.id, k_fired_outline_seconds);
    const ImVec2 outline_start = ImGui::GetCursorScreenPos();

    const std::string title(descriptor.label);
    ImGui::SeparatorText(title.c_str());

    tooling::draw_reaction_list({scene, library, before, m_tracker, m_sounds,
                                 editable, background_missing},
                                SceneEventKind::Event, descriptor.id,
                                descriptor.id);

    if (fired) {
      const ImVec2 outline_end(outline_start.x +
                                   ImGui::GetContentRegionAvail().x,
                               ImGui::GetCursorScreenPos().y);
      ImGui::GetWindowDrawList()->AddRect(
          outline_start, outline_end,
          ImGui::GetColorU32(ImGuiCol_PlotHistogram));
    }

    ImGui::PopID();
  }

  void EventsPanel::draw_unused_events(Scene& scene,
                                       EventBindingLibrary& library,
                                       bool editable) {
    std::vector<std::string> unused;

    for (const EventBinding& binding : library.events) {
      if (scene_event_descriptors::find(scene.event_descriptors(),
                                        binding.id) == nullptr) {
        unused.push_back(binding.id);
      }
    }

    if (unused.empty()) {
      return;
    }

    ImGui::SeparatorText("Not used by this scene");
    hint_text("This scene does not define these events, so they never fire.");

    ImGui::BeginDisabled(!editable);

    int row = 0;

    for (const std::string& id : unused) {
      ImGui::PushID(row++);
      ImGui::PushStyleColor(ImGuiCol_Text, k_warning_color);
      ImGui::TextWrapped("%s", id.c_str());
      ImGui::PopStyleColor();

      if (ImGui::SmallButton("Remove")) {
        const EventBindingLibrary before = library;
        std::erase_if(library.events, [&](const EventBinding& binding) {
          return binding.id == id;
        });
        record(scene, "Remove unused event binding", before, library, id);
      }

      ImGui::PopID();
    }

    ImGui::EndDisabled();
  }

  void EventsPanel::draw_latest_events(Scene& scene,
                                       const RecentEvents* recent) {
    ImGui::SeparatorText("Latest events");

    if (recent == nullptr || recent->entries.empty()) {
      ImGui::TextDisabled("Nothing yet.");
      return;
    }

    for (auto entry = recent->entries.rbegin(); entry != recent->entries.rend();
         ++entry) {
      const EventDescriptor* descriptor =
          scene_event_descriptors::find(scene.event_descriptors(), entry->id);
      const std::string label =
          descriptor != nullptr ? std::string(descriptor->label) : entry->id;

      ImGui::Text("%s  %s", format_event_time(entry->time).c_str(),
                  label.c_str());
    }
  }

  void EventsPanel::commit_abandoned_edit(Scene& scene,
                                          const EventBindingLibrary& library) {
    if (!ImGui::IsMouseReleased(ImGuiMouseButton_Left) ||
        ImGui::IsAnyItemActive()) {
      return;
    }

    if (const std::optional<EventBindingLibrary> start =
            m_tracker.take_pending()) {
      record(scene, k_edit_label, *start, library);
    }
  }

} // namespace prune
