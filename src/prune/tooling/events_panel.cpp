#include "prune/tooling/events_panel.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "prune/editor/editor_command.hpp"
#include "prune/scene/scene.hpp"
#include "prune/scene/scene_event_descriptors.hpp"
#include "prune/tooling/reaction_list.hpp"

namespace prune {

  namespace {

    constexpr ImVec4 k_warning_color = ImVec4(1.0f, 0.65f, 0.3f, 1.0f);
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

    [[nodiscard]] std::string describe_event(const Scene& scene,
                                             const RecentEvent& entry) {
      if (entry.kind == SceneEventKind::Event) {
        const EventDescriptor* descriptor =
            scene_event_descriptors::find(scene.event_descriptors(), entry.id);

        return descriptor != nullptr ? std::string(descriptor->label)
                                     : entry.id;
      }

      const std::span<const StateDescriptor> states = scene.state_descriptors();
      const auto described =
          std::ranges::find(states, entry.id, &StateDescriptor::id);
      const std::string_view label = described != states.end()
                                         ? described->label
                                         : std::string_view(entry.id);

      return tooling::state_hook_title(scene.player_concept_label(), label,
                                       entry.kind);
    }

    void hint_text(const char* text) {
      ImGui::PushStyleColor(ImGuiCol_Text,
                            ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
      ImGui::TextWrapped("%s", text);
      ImGui::PopStyleColor();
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

    const std::string_view player = scene.player_concept_id();
    const std::span<const EventDescriptor> defined = scene.event_descriptors();

    if (std::ranges::any_of(defined, [&](const EventDescriptor& descriptor) {
          return !player.empty() && descriptor.owner == player;
        })) {
      hint_text("Player events are in the Player tab.");
    }

    const tooling::ReactionListContext list_context{scene,
                                                    library,
                                                    before,
                                                    m_tracker,
                                                    m_sounds,
                                                    editable,
                                                    background_missing,
                                                    context.sprite_sheets};

    for (const EventDescriptor& descriptor : scene_event_descriptors::scene) {
      tooling::draw_event_block(list_context, descriptor,
                                context.recent_events);
    }

    for (const EventDescriptor& descriptor : defined) {
      if (descriptor.owner != player) {
        tooling::draw_event_block(list_context, descriptor,
                                  context.recent_events);
      }
    }

    draw_unused_events(scene, library, editable);
    draw_latest_events(scene, context.recent_events);
    commit_abandoned_edit(scene, library);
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

    if (!ImGui::BeginTable("##latest_events", 3,
                           ImGuiTableFlags_SizingStretchProp)) {
      return;
    }

    ImGui::TableSetupColumn("Time", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("Event", ImGuiTableColumnFlags_WidthStretch, 0.6f);
    ImGui::TableSetupColumn("Subject", ImGuiTableColumnFlags_WidthStretch,
                            0.4f);

    for (auto entry = recent->entries.rbegin(); entry != recent->entries.rend();
         ++entry) {
      ImGui::TableNextRow();

      ImGui::TableSetColumnIndex(0);
      ImGui::TextUnformatted(format_event_time(entry->time).c_str());

      ImGui::TableSetColumnIndex(1);
      ImGui::TextWrapped("%s", describe_event(scene, *entry).c_str());

      ImGui::TableSetColumnIndex(2);
      ImGui::PushStyleColor(ImGuiCol_Text,
                            ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
      ImGui::TextWrapped("%s", entry->subject.c_str());
      ImGui::PopStyleColor();
    }

    ImGui::EndTable();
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
