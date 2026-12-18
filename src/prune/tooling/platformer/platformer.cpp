#include <cctype>
#include <string>

#include "imgui.h"

#include "prune/scene/platformer/platformer_animation.hpp"
#include "prune/scene/platformer/platformer_serializer.hpp"
#include "prune/tooling/imgui/layout.hpp"
#include "prune/tooling/imgui/literal.hpp"
#include "prune/tooling/imgui/property_table.hpp"
#include "prune/tooling/platformer/platformer.hpp"

namespace prune {

  namespace {
    constexpr ImVec4 k_warning_color = ImVec4(1.0f, 0.65f, 0.3f, 1.0f);
    constexpr int k_clear_option_id = -1;

    [[nodiscard]] YAML::Node
    settings_snapshot(const PlatformerSettings& settings) {
      YAML::Node node;
      PlatformerSerializer::save_settings_to_node(settings, node);
      return node;
    }

    [[nodiscard]] const char* slot_warning(PlatformerSlotStatus status) {
      switch (status) {
      case PlatformerSlotStatus::NeedsSprite:
        return "Pick a sprite";
      case PlatformerSlotStatus::NotInSheets:
        return "Not in this scene's sheets";
      case PlatformerSlotStatus::NoDrawableCell:
        return "No cell to draw, so a placeholder is shown";
      case PlatformerSlotStatus::Unset:
      case PlatformerSlotStatus::Ready:
        break;
      }

      return nullptr;
    }

    [[nodiscard]] std::string title_case(std::string_view name) {
      std::string title(name);

      if (!title.empty()) {
        title.front() = static_cast<char>(
            std::toupper(static_cast<unsigned char>(title.front())));
      }

      return title;
    }

    void record_slot_change(Scene& scene, const PlatformerState& state,
                            const YAML::Node& before,
                            std::string_view slot_name) {
      tooling::editor::tracked_settings_table::record_if_changed(
          scene, "Change platformer animation", before,
          settings_snapshot(state.settings), slot_name);
    }
  } // namespace

  void Platformer::draw(Scene& scene, PlatformerState& state) {
    if (tooling::imgui::layout::collapsing_header("Game")) {
      if (tooling::imgui::property_table::begin("##platformer_game")) {
        tooling::imgui::property_table::text(
            "Grounded", state.runtime.player_grounded ? "Yes" : "No");

        ImGui::BeginDisabled(!scene.runtime_stopped());

        tooling::editor::tracked_settings_table::slider_float(
            m_settings_tracker, scene,
            [&state] { return settings_snapshot(state.settings); },
            "Change move speed", "Move Speed", "##platformer_move_speed",
            state.settings.move_speed, 40.0f, 220.0f, "%.2f");

        tooling::editor::tracked_settings_table::slider_float(
            m_settings_tracker, scene,
            [&state] { return settings_snapshot(state.settings); },
            "Change jump velocity", "Jump Velocity",
            "##platformer_jump_velocity", state.settings.jump_velocity, 120.0f,
            420.0f, "%.2f");

        tooling::editor::tracked_settings_table::slider_float(
            m_settings_tracker, scene,
            [&state] { return settings_snapshot(state.settings); },
            "Change gravity", "Gravity", "##platformer_gravity",
            state.settings.gravity, 300.0f, 1400.0f, "%.2f");

        tooling::editor::tracked_settings_table::slider_float(
            m_settings_tracker, scene,
            [&state] { return settings_snapshot(state.settings); },
            "Change max fall speed", "Max Fall Speed",
            "##platformer_max_fall_speed", state.settings.max_fall_speed,
            160.0f, 720.0f, "%.2f");

        tooling::editor::tracked_settings_table::slider_float(
            m_settings_tracker, scene,
            [&state] { return settings_snapshot(state.settings); },
            "Change coyote time", "Coyote Time (s)", "##platformer_coyote_time",
            state.settings.coyote_time_seconds, 0.0f, 0.3f, "%.3f");

        tooling::editor::tracked_settings_table::slider_float(
            m_settings_tracker, scene,
            [&state] { return settings_snapshot(state.settings); },
            "Change jump buffer", "Jump Buffer (s)", "##platformer_jump_buffer",
            state.settings.jump_buffer_seconds, 0.0f, 0.3f, "%.3f");

        ImGui::EndDisabled();
        tooling::imgui::property_table::end();
      }
    }

    draw_animation(scene, state);

    if (tooling::imgui::layout::collapsing_header("Slice Rules", false)) {
      ImGui::TextWrapped("One player, one player start marker, authored "
                         "platform objects, and authored hazard triggers.");
      ImGui::BulletText("A/D moves horizontally.");
      ImGui::BulletText("W or Space jumps only when grounded.");
      ImGui::BulletText("Hazards and falling out of the level reset the player "
                        "to Player Start.");
    }

    m_settings_tracker.commit_pending_if_abandoned(
        scene, "Change settings", settings_snapshot(state.settings));
  }

  void Platformer::draw_animation(Scene& scene, PlatformerState& state) {
    if (!tooling::imgui::layout::collapsing_header("Animation")) {
      return;
    }

    const WorldSceneContext context = scene.world_scene_context();
    const SpriteSheetLibrary* library = context.sprite_sheets;

    ImGui::PushStyleColor(ImGuiCol_Text,
                          ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    if (library == nullptr || library->empty()) {
      ImGui::TextWrapped("Add a sprite sheet in the Sprite Sheets tab to "
                         "animate the player.");
    } else {
      ImGui::TextWrapped("Pick the sprite the player plays in each state. "
                         "None keeps the player object's own look.");
    }
    ImGui::PopStyleColor();

    ImGui::BeginDisabled(!scene.runtime_stopped());

    for (const PlatformerAnimationState animation_state :
         k_platformer_animation_states) {
      draw_animation_slot(scene, state, library, animation_state);
    }

    ImGui::EndDisabled();
  }

  void
  Platformer::draw_animation_slot(Scene& scene, PlatformerState& state,
                                  const SpriteSheetLibrary* library,
                                  PlatformerAnimationState animation_state) {
    PlatformerAnimationSlot& slot =
        animation_slot(state.settings.animations, animation_state);
    const std::string_view slot_name =
        platformer_animation_state_name(animation_state);
    const std::string title = title_case(slot_name);

    ImGui::PushID(title.c_str());
    ImGui::SeparatorText(title.c_str());

    if (tooling::imgui::property_table::begin("##animation_slot")) {
      draw_slot_sheet_row(scene, state, library, slot, slot_name);
      draw_slot_sprite_row(scene, state, library, slot, slot_name);

      tooling::editor::tracked_settings_table::drag_float(
          m_settings_tracker, scene,
          [&state] { return settings_snapshot(state.settings); },
          "Change platformer animation", "Speed (fps)", "##slot_fps",
          slot.frames_per_second, 0.1f, k_min_frames_per_second,
          k_max_frames_per_second, "%.1f", slot_name);

      tooling::editor::tracked_settings_table::checkbox(
          scene, [&state] { return settings_snapshot(state.settings); },
          "Change platformer animation", "Loop", "##slot_loop", slot.loop,
          slot_name);

      if (const char* warning =
              slot_warning(animation_slot_status(library, slot))) {
        tooling::imgui::property_table::begin_row("Status");
        ImGui::PushStyleColor(ImGuiCol_Text, k_warning_color);
        ImGui::TextWrapped("%s", warning);
        ImGui::PopStyleColor();
      }

      tooling::imgui::property_table::end();
    }

    ImGui::PopID();
  }

  void Platformer::draw_slot_sheet_row(Scene& scene, PlatformerState& state,
                                       const SpriteSheetLibrary* library,
                                       PlatformerAnimationSlot& slot,
                                       std::string_view slot_name) {
    const YAML::Node before = settings_snapshot(state.settings);

    tooling::imgui::property_table::begin_row("Sheet");

    tooling::imgui::literal::combo(
        "##slot_sheet", slot.sheet.empty() ? std::string("None") : slot.sheet,
        [&] {
          if (tooling::imgui::literal::selectable("None", slot.sheet.empty(),
                                                  k_clear_option_id)) {
            slot.sheet.clear();
            slot.sprite.clear();
            record_slot_change(scene, state, before, slot_name);
          }

          if (library == nullptr) {
            return;
          }

          int id = 0;

          for (const SpriteSheet& sheet : library->sheets) {
            const bool selected = sheet.name == slot.sheet;

            if (tooling::imgui::literal::selectable(sheet.name, selected,
                                                    id++) &&
                !selected) {
              slot.sheet = sheet.name;
              slot.sprite = sheet.sprites.empty() ? std::string()
                                                  : sheet.sprites.front().name;
              record_slot_change(scene, state, before, slot_name);
            }
          }
        });
  }

  void Platformer::draw_slot_sprite_row(Scene& scene, PlatformerState& state,
                                        const SpriteSheetLibrary* library,
                                        PlatformerAnimationSlot& slot,
                                        std::string_view slot_name) {
    const YAML::Node before = settings_snapshot(state.settings);
    const SpriteSheet* sheet =
        library != nullptr ? library->find_sheet(slot.sheet) : nullptr;

    tooling::imgui::property_table::begin_row("Sprite");

    ImGui::BeginDisabled(sheet == nullptr);

    tooling::imgui::literal::combo(
        "##slot_sprite",
        slot.sprite.empty() ? std::string("None") : slot.sprite, [&] {
          if (sheet == nullptr) {
            return;
          }

          int id = 0;

          for (const SheetSprite& sprite : sheet->sprites) {
            const bool selected = sprite.name == slot.sprite;

            if (tooling::imgui::literal::selectable(sprite.name, selected,
                                                    id++) &&
                !selected) {
              slot.sprite = sprite.name;
              record_slot_change(scene, state, before, slot_name);
            }
          }
        });

    ImGui::EndDisabled();
  }

} // namespace prune
