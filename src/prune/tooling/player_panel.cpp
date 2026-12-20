#include "prune/tooling/player_panel.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <span>

#include <imgui.h>

#include "prune/editor/editor_command.hpp"
#include "prune/scene/object_state.hpp"
#include "prune/scene/scene.hpp"
#include "prune/tooling/imgui/literal.hpp"
#include "prune/tooling/imgui/property_table.hpp"
#include "prune/tooling/reaction_list.hpp"

namespace prune {

  namespace {

    constexpr ImVec4 k_warning_color = ImVec4(1.0f, 0.65f, 0.3f, 1.0f);
    constexpr int k_clear_option_id = -1;
    constexpr float k_drag_speed = 0.1f;
    constexpr float k_current_row_alpha = 0.35f;
    constexpr std::string_view k_edit_label = "Change player sprite";
    constexpr std::string_view k_hook_edit_label = "Change reaction";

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

    void apply_edit(Scene& scene, EventBindingLibrary& library,
                    const EventBindingLibrary& before,
                    std::string_view state_id, const StateSprite& edited) {
      StateBinding* binding = library.find_or_add_state(state_id);

      if (binding == nullptr) {
        return;
      }

      binding->sprite = edited;
      record(scene, k_edit_label, before, library, state_id);
    }

    [[nodiscard]] const char* status_warning(StateSpriteStatus status) {
      switch (status) {
      case StateSpriteStatus::NeedsSprite:
        return "Pick a sprite";
      case StateSpriteStatus::NotInSheets:
        return "Not in this scene's sheets";
      case StateSpriteStatus::NoDrawableCell:
        return "No cell to draw, so a placeholder is shown";
      case StateSpriteStatus::Unset:
      case StateSpriteStatus::Ready:
        break;
      }

      return nullptr;
    }

    [[nodiscard]] std::vector<StateDescriptor>
    states_owned_by(std::span<const StateDescriptor> descriptors,
                    std::string_view owner) {
      std::vector<StateDescriptor> owned;

      for (const StateDescriptor& descriptor : descriptors) {
        if (descriptor.owner == owner) {
          owned.push_back(descriptor);
        }
      }

      return owned;
    }

    [[nodiscard]] std::string reaction_count_text(const StateBinding* binding) {
      const std::size_t count =
          binding != nullptr ? binding->start.size() + binding->stop.size() : 0;

      if (count == 0) {
        return {};
      }

      return std::format("{} reaction{}", count, count == 1 ? "" : "s");
    }

    void hint_text(const char* text) {
      ImGui::PushStyleColor(ImGuiCol_Text,
                            ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
      ImGui::TextWrapped("%s", text);
      ImGui::PopStyleColor();
    }

  } // namespace

  void PlayerPanel::reset() {
    m_selected_state.clear();
    m_tracker.reset();
    m_hook_tracker.reset();
    m_sounds.reset();
  }

  void PlayerPanel::draw(Scene& scene) {
    const WorldSceneContext context = scene.world_scene_context();
    const std::string_view player = scene.player_concept_id();

    if (context.event_bindings == nullptr || player.empty()) {
      reset();
      return;
    }

    EventBindingLibrary& library = *context.event_bindings;
    const std::span<const StateDescriptor> defined = scene.state_descriptors();
    const std::vector<StateDescriptor> states =
        states_owned_by(defined, player);

    if (states.empty()) {
      reset();
      hint_text("This scene type does not define any player states.");
      return;
    }

    validate_selection(states);

    const bool editable = scene.runtime_stopped();
    const SpriteSheetLibrary* sheets = context.sprite_sheets;

    if (sheets == nullptr || sheets->empty()) {
      hint_text("Add a sprite sheet in the Sprites tab to animate the player.");
    } else {
      hint_text("Pick the sprite the player plays in each state. None keeps "
                "the player object's own look.");
    }

    const GameObjectManager& objects = scene.get_object_manager();

    if (const int count = count_active_objects_with_concept(objects, player);
        count > 1) {
      const std::string shared =
          "All " + std::to_string(count) +
          " player objects in this scene use these sprites.";
      hint_text(shared.c_str());
    }

    draw_state_list(states, library, sheets, objects, player);

    const auto selected =
        std::ranges::find(states, m_selected_state, &StateDescriptor::id);
    draw_state_fields(scene, library, sheets, *selected, editable);
    const bool background_missing =
        context.background == nullptr || !context.background->has_image();

    draw_state_hooks(scene, library, sheets, *selected, editable,
                     background_missing);
    draw_player_events(scene, library, sheets, editable, background_missing,
                       context.recent_events);
    draw_unused_bindings(scene, library, defined, editable);
    commit_abandoned_edit(scene, library);
  }

  void
  PlayerPanel::validate_selection(const std::vector<StateDescriptor>& states) {
    if (std::ranges::find(states, m_selected_state, &StateDescriptor::id) !=
        states.end()) {
      return;
    }

    m_selected_state = std::string(states.front().id);
    m_tracker.reset();
    m_hook_tracker.reset();
  }

  void PlayerPanel::draw_state_list(const std::vector<StateDescriptor>& states,
                                    const EventBindingLibrary& library,
                                    const SpriteSheetLibrary* sheets,
                                    const GameObjectManager& objects,
                                    std::string_view player) {
    ImGui::SeparatorText("States");

    if (!ImGui::BeginTable("##player_states", 3,
                           ImGuiTableFlags_SizingStretchProp)) {
      return;
    }

    ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthStretch, 0.4f);
    ImGui::TableSetupColumn("Sprite", ImGuiTableColumnFlags_WidthStretch,
                            0.35f);
    ImGui::TableSetupColumn("Reactions", ImGuiTableColumnFlags_WidthStretch,
                            0.25f);

    int row = 0;

    for (const StateDescriptor& state : states) {
      const StateBinding* binding = library.find_state(state.id);
      const StateSprite shown =
          binding != nullptr ? binding->sprite : StateSprite{};

      const bool current =
          any_active_object_in_state(objects, player, state.id);

      ImGui::TableNextRow();

      if (current) {
        ImGui::TableSetBgColor(
            ImGuiTableBgTarget_RowBg1,
            ImGui::GetColorU32(ImGuiCol_PlotHistogram, k_current_row_alpha));
      }

      ImGui::TableSetColumnIndex(0);

      std::string label(state.label);

      if (current) {
        label += " (now)";
      }

      if (tooling::imgui::literal::selectable(
              label, state.id == m_selected_state, row++,
              ImGuiSelectableFlags_SpanAllColumns)) {
        m_selected_state = std::string(state.id);
        m_tracker.reset();
      }

      ImGui::TableSetColumnIndex(2);
      ImGui::TextDisabled("%s", reaction_count_text(binding).c_str());

      ImGui::TableSetColumnIndex(1);

      const StateSpriteStatus status = state_sprite_status(sheets, shown);

      if (status == StateSpriteStatus::Unset) {
        ImGui::TextDisabled("None");
        continue;
      }

      const std::string name = shown.sprite.empty() ? "None" : shown.sprite;
      const bool warn = status != StateSpriteStatus::Ready;

      if (warn) {
        ImGui::PushStyleColor(ImGuiCol_Text, k_warning_color);
      }

      ImGui::TextUnformatted(name.c_str());

      if (warn) {
        ImGui::PopStyleColor();
      }
    }

    ImGui::EndTable();
  }

  void PlayerPanel::draw_state_fields(Scene& scene,
                                      EventBindingLibrary& library,
                                      const SpriteSheetLibrary* sheets,
                                      const StateDescriptor& state,
                                      bool editable) {
    const std::string title(state.label);
    ImGui::SeparatorText(title.c_str());

    const StateBinding* binding = library.find_state(state.id);
    const StateSprite shown =
        binding != nullptr ? binding->sprite : StateSprite{};

    ImGui::BeginDisabled(!editable);

    if (tooling::imgui::property_table::begin("##player_state_sprite")) {
      draw_sheet_row(scene, library, sheets, state.id, shown);
      draw_sprite_row(scene, library, sheets, state.id, shown);
      draw_speed_row(scene, library, state.id, shown);
      draw_loop_row(scene, library, state.id, shown);

      if (const char* warning =
              status_warning(state_sprite_status(sheets, shown))) {
        tooling::imgui::property_table::begin_row("Status");
        ImGui::PushStyleColor(ImGuiCol_Text, k_warning_color);
        ImGui::TextWrapped("%s", warning);
        ImGui::PopStyleColor();
      }

      tooling::imgui::property_table::end();
    }

    ImGui::EndDisabled();
  }

  void PlayerPanel::draw_sheet_row(Scene& scene, EventBindingLibrary& library,
                                   const SpriteSheetLibrary* sheets,
                                   std::string_view state_id,
                                   const StateSprite& shown) {
    const EventBindingLibrary before = library;

    tooling::imgui::property_table::begin_row("Sheet");

    tooling::imgui::literal::combo(
        "##state_sheet",
        shown.sheet.empty() ? std::string("None") : shown.sheet, [&] {
          if (tooling::imgui::literal::selectable("None", shown.sheet.empty(),
                                                  k_clear_option_id)) {
            StateSprite edited = shown;
            edited.sheet.clear();
            edited.sprite.clear();
            apply_edit(scene, library, before, state_id, edited);
          }

          if (sheets == nullptr) {
            return;
          }

          int id = 0;

          for (const SpriteSheet& sheet : sheets->sheets) {
            const bool selected = sheet.name == shown.sheet;

            if (tooling::imgui::literal::selectable(sheet.name, selected,
                                                    id++) &&
                !selected) {
              StateSprite edited = shown;
              edited.sheet = sheet.name;
              edited.sprite = sheet.sprites.empty()
                                  ? std::string()
                                  : sheet.sprites.front().name;
              apply_edit(scene, library, before, state_id, edited);
            }
          }
        });
  }

  void PlayerPanel::draw_sprite_row(Scene& scene, EventBindingLibrary& library,
                                    const SpriteSheetLibrary* sheets,
                                    std::string_view state_id,
                                    const StateSprite& shown) {
    const EventBindingLibrary before = library;
    const SpriteSheet* sheet =
        sheets != nullptr ? sheets->find_sheet(shown.sheet) : nullptr;

    tooling::imgui::property_table::begin_row("Sprite");

    ImGui::BeginDisabled(sheet == nullptr);

    tooling::imgui::literal::combo(
        "##state_sprite",
        shown.sprite.empty() ? std::string("None") : shown.sprite, [&] {
          if (sheet == nullptr) {
            return;
          }

          int id = 0;

          for (const SheetSprite& sprite : sheet->sprites) {
            const bool selected = sprite.name == shown.sprite;

            if (tooling::imgui::literal::selectable(sprite.name, selected,
                                                    id++) &&
                !selected) {
              StateSprite edited = shown;
              edited.sprite = sprite.name;
              apply_edit(scene, library, before, state_id, edited);
            }
          }
        });

    ImGui::EndDisabled();
  }

  void PlayerPanel::draw_speed_row(Scene& scene, EventBindingLibrary& library,
                                   std::string_view state_id,
                                   const StateSprite& shown) {
    const EventBindingLibrary before = library;
    float speed = shown.frames_per_second;

    const bool changed = tooling::imgui::property_table::drag_float(
        "Speed (fps)", "##state_fps", speed, k_drag_speed,
        k_min_frames_per_second, k_max_frames_per_second, "%.1f");

    if (changed) {
      speed = std::isfinite(speed) ? std::clamp(speed, k_min_frames_per_second,
                                                k_max_frames_per_second)
                                   : shown.frames_per_second;

      if (StateBinding* binding = library.find_or_add_state(state_id)) {
        binding->sprite.frames_per_second = speed;
      }
    }

    m_tracker.capture_if_activated(before);

    if (const std::optional<EventBindingLibrary> start =
            m_tracker.take_before_if_deactivated_after_edit()) {
      record(scene, k_edit_label, *start, library, state_id);
    }
  }

  void PlayerPanel::draw_loop_row(Scene& scene, EventBindingLibrary& library,
                                  std::string_view state_id,
                                  const StateSprite& shown) {
    const EventBindingLibrary before = library;
    bool loop = shown.loop;

    if (tooling::imgui::property_table::checkbox("Loop", "##state_loop",
                                                 loop)) {
      StateSprite edited = shown;
      edited.loop = loop;
      apply_edit(scene, library, before, state_id, edited);
    }
  }

  void PlayerPanel::draw_state_hooks(Scene& scene, EventBindingLibrary& library,
                                     const SpriteSheetLibrary* sheets,
                                     const StateDescriptor& state,
                                     bool editable, bool background_missing) {
    const EventBindingLibrary before = library;
    const std::string owner(scene.player_concept_label());
    const std::string state_label(state.label);

    const auto draw_hook = [&](SceneEventKind kind) {
      const std::string title =
          tooling::state_hook_title(owner, state_label, kind);
      ImGui::SeparatorText(title.c_str());
      tooling::draw_reaction_list(
          {scene, library, before, m_hook_tracker, m_sounds, editable,
           background_missing, sheets},
          kind, state.id, title, scene.player_concept_id());
    };

    draw_hook(SceneEventKind::StateStart);
    draw_hook(SceneEventKind::StateStop);
  }

  void PlayerPanel::draw_player_events(Scene& scene,
                                       EventBindingLibrary& library,
                                       const SpriteSheetLibrary* sheets,
                                       bool editable, bool background_missing,
                                       const RecentEvents* recent) {
    const std::string_view player = scene.player_concept_id();
    std::vector<EventDescriptor> owned;

    for (const EventDescriptor& descriptor : scene.event_descriptors()) {
      if (descriptor.owner == player) {
        owned.push_back(descriptor);
      }
    }

    if (owned.empty()) {
      return;
    }

    const EventBindingLibrary before = library;
    const tooling::ReactionListContext list_context{scene,
                                                    library,
                                                    before,
                                                    m_hook_tracker,
                                                    m_sounds,
                                                    editable,
                                                    background_missing,
                                                    sheets};

    ImGui::SeparatorText("Events");

    for (const EventDescriptor& descriptor : owned) {
      tooling::draw_event_block(list_context, descriptor, recent);
    }
  }

  void
  PlayerPanel::draw_unused_bindings(Scene& scene, EventBindingLibrary& library,
                                    std::span<const StateDescriptor> defined,
                                    bool editable) {
    std::vector<std::string> unused;

    for (const StateBinding& binding : library.states) {
      if (std::ranges::find(defined, binding.id, &StateDescriptor::id) ==
          defined.end()) {
        unused.push_back(binding.id);
      }
    }

    if (unused.empty()) {
      return;
    }

    ImGui::SeparatorText("Not used by this scene");
    hint_text("This scene does not define these states, so they never play.");

    ImGui::BeginDisabled(!editable);

    int row = 0;

    for (const std::string& id : unused) {
      ImGui::PushID(row++);
      ImGui::PushStyleColor(ImGuiCol_Text, k_warning_color);
      ImGui::TextWrapped("%s", id.c_str());
      ImGui::PopStyleColor();

      if (ImGui::SmallButton("Remove")) {
        const EventBindingLibrary before = library;
        std::erase_if(library.states, [&](const StateBinding& binding) {
          return binding.id == id;
        });
        record(scene, "Remove unused state binding", before, library, id);
      }

      ImGui::PopID();
    }

    ImGui::EndDisabled();
  }

  void PlayerPanel::commit_abandoned_edit(Scene& scene,
                                          const EventBindingLibrary& library) {
    if (!ImGui::IsMouseReleased(ImGuiMouseButton_Left) ||
        ImGui::IsAnyItemActive()) {
      return;
    }

    if (const std::optional<EventBindingLibrary> start =
            m_tracker.take_pending()) {
      record(scene, k_edit_label, *start, library);
    }

    if (const std::optional<EventBindingLibrary> start =
            m_hook_tracker.take_pending()) {
      record(scene, k_hook_edit_label, *start, library);
    }
  }

} // namespace prune
