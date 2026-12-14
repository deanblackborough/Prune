#include <algorithm>
#include <array>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "imgui.h"

#include "prune/editor/editor_actions.hpp"
#include "prune/resources/fonts.hpp"
#include "prune/scene/object_concept.hpp"
#include "prune/scene/sprite_sheet_layout.hpp"
#include "prune/tooling/imgui/layout.hpp"
#include "prune/tooling/imgui/property_table.hpp"
#include "prune/tooling/inspector.hpp"

namespace prune {

  using tooling::editor::tracked_property_table::TrackedField;

  namespace {

    constexpr std::array<RenderType, 4> k_render_types{
        RenderType::Rectangle, RenderType::Sprite, RenderType::Text,
        RenderType::SpriteSheet};
    constexpr std::array<const char*, 4> k_render_type_labels{
        "Rectangle", "Sprite", "Text", "Sprite Sheet"};

    constexpr std::array<RenderAnchor, 2> k_render_anchors{
        RenderAnchor::World, RenderAnchor::Camera};
    constexpr std::array<const char*, 2> k_render_anchor_labels{"World",
                                                                "Camera"};

    [[nodiscard]] int render_type_index(RenderType type) noexcept {
      const auto found = std::ranges::find(k_render_types, type);

      return found == k_render_types.end()
                 ? 0
                 : static_cast<int>(found - k_render_types.begin());
    }

    [[nodiscard]] const std::vector<const char*>& font_labels() {
      static const std::vector<const char*> labels = [] {
        std::vector<const char*> result;

        for (const FontResource& resource : font_resources()) {
          result.push_back(resource.label.data());
        }

        return result;
      }();

      return labels;
    }

    [[nodiscard]] int font_index(const std::string& font_key) {
      const std::vector<FontResource>& fonts = font_resources();

      for (std::size_t i = 0; i < fonts.size(); ++i) {
        if (fonts[i].key == font_key) {
          return static_cast<int>(i);
        }
      }

      return -1;
    }

  } // namespace

  void Inspector::draw_editing(Scene& scene) {
    GameObjectManager& objects = scene.get_object_manager();
    EditorSelection& selection = scene.selection();

    draw_selected(scene);
    draw_properties(scene, objects, selection);
  }

  void Inspector::draw_details(Scene& scene, const Camera& camera) {
    GameObjectManager& objects = scene.get_object_manager();
    EditorSelection& selection = scene.selection();

    draw_scene_meaning(scene);
    draw_computed(objects, selection, camera);
    draw_flags(scene, objects, selection);
  }

  void Inspector::draw_selected(Scene& scene) {
    GameObjectManager& objects = scene.get_object_manager();
    EditorSelection& selection = scene.selection();
    GameObject* selected = selection.selected_object(objects);

    if (!selected) {
      return;
    }

    const bool can_edit = scene.object_is_editable(*selected);
    const bool can_rename = selected->editor.renameable && can_edit;

    if (tooling::imgui::property_table::begin("##selected")) {
      if (!can_rename) {
        tooling::imgui::property_table::text("Name",
                                             selected->identity.name.c_str());
      } else {
        sync_rename_buffer(selected);

        tooling::imgui::property_table::input_text(
            "Name", "##name", m_rename_buffer.data(), m_rename_buffer.size());

        if (ImGui::IsItemDeactivatedAfterEdit()) {
          const GameObject before = *selected;
          selected->identity.name = objects.make_unique_name(
              m_rename_buffer.data(), selected->identity.id);

          if (before.identity.name != selected->identity.name) {
            scene.record_editor_command(make_object_change(
                "Rename object", before, *selected, selected->identity.name));
          }

          std::snprintf(m_rename_buffer.data(), m_rename_buffer.size(), "%s",
                        selected->identity.name.c_str());
        }
      }

      tooling::imgui::property_table::text(
          "Id", std::to_string(selected->identity.id).c_str());

      if (selection.selected_count() > 1) {
        tooling::imgui::property_table::text_wrapped(
            "Selection", (std::to_string(selection.selected_count()) +
                          " objects, editing active")
                             .c_str());
      }

      tooling::imgui::property_table::end();
    }

    draw_selected_actions(scene);
  }

  void Inspector::draw_selected_actions(Scene& scene) {
    const SelectedObjectActionAvailability actions =
        selected_object_action_availability(scene);
    const WorldSceneContext context = scene.world_scene_context();

    ImGui::BeginDisabled(!actions.can_clone_active || !context.available());
    if (ImGui::Button("Clone")) {
      clone_active_selected_object(scene, *context.grid_options);
    }
    ImGui::EndDisabled();

    ImGui::SameLine();

    ImGui::BeginDisabled(!actions.can_delete_selection);
    if (ImGui::Button("Delete")) {
      delete_selected_objects(scene);
    }
    ImGui::EndDisabled();

    ImGui::Spacing();
  }

  void Inspector::draw_scene_meaning(Scene& scene) {
    GameObject* selected =
        scene.selection().selected_object(scene.get_object_manager());
    if (!selected) {
      return;
    }

    if (tooling::imgui::layout::collapsing_header("Scene Meaning", false)) {
      if (tooling::imgui::property_table::begin("##scene_meaning")) {
        const ObjectConcept object_concept =
            scene.object_concept_for(*selected);

        tooling::imgui::property_table::text("Concept",
                                             object_concept.label.data());
        tooling::imgui::property_table::text(
            "Runtime Created", object_concept.runtime_only ? "Yes" : "No");
        tooling::imgui::property_table::text(
            "Selectable", object_concept.selectable ? "Yes" : "No");
        tooling::imgui::property_table::text(
            "Editable", object_concept.editable ? "Yes" : "No");
        tooling::imgui::property_table::text_wrapped(
            "Purpose", object_concept.purpose.data());
        tooling::imgui::property_table::text_wrapped(
            "Collision Rule", object_concept.collision_rule.data());

        tooling::imgui::property_table::end();
      }
    }
  }

  void Inspector::draw_properties(Scene& scene, GameObjectManager& objects,
                                  EditorSelection& selection) {
    const bool text_field_was_active =
        std::exchange(m_text_field_active, false);

    GameObject* selected = selection.selected_object(objects);
    if (!selected) {

      const char* title = "No object selected";
      const char* hint1 = "Click an object in the scene";
      const char* hint2 = "or select one from the Outliner";

      const float window_width = ImGui::GetContentRegionAvail().x;

      auto center_text = [&](const char* text) {
        const float text_width = ImGui::CalcTextSize(text).x;
        ImGui::SetCursorPosX((window_width - text_width) * 0.5f);
        ImGui::TextUnformatted(text);
      };

      center_text(title);

      ImGui::Spacing();
      ImGui::Spacing();

      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.6f, 0.6f, 0.6f, 1.0f));

      center_text(hint1);
      center_text(hint2);

      ImGui::PopStyleColor();

      ImGui::Spacing();
      ImGui::Separator();

      return;
    }

    const bool can_edit = scene.object_is_editable(*selected);
    const bool can_move = scene.object_is_movable(*selected);
    const bool can_scale = scene.object_is_scalable(*selected);
    const bool can_rotate = scene.object_is_rotatable(*selected);

    if (!can_edit) {
      ImGui::TextWrapped("This object is protected by the scene and cannot be "
                         "edited from the generic inspector.");
    }

    const bool camera_anchored = selected->anchored_to_camera();

    if (tooling::imgui::layout::collapsing_header("Transform")) {
      if (tooling::imgui::property_table::begin("##transform")) {
        ImGui::BeginDisabled(!can_move);

        tooling::editor::tracked_property_table::drag_float(
            m_object_edit_tracker, scene, TrackedField::Position, *selected,
            camera_anchored ? "Screen X" : "X", "transform_x",
            selected->transform.x, 1.0f, 0.0f, 0.0f, "%.3f", "X");

        tooling::editor::tracked_property_table::drag_float(
            m_object_edit_tracker, scene, TrackedField::Position, *selected,
            camera_anchored ? "Screen Y" : "Y", "transform_y",
            selected->transform.y, 1.0f, 0.0f, 0.0f, "%.3f", "Y");

        ImGui::EndDisabled();

        ImGui::BeginDisabled(!can_rotate);

        tooling::editor::tracked_property_table::drag_float(
            m_object_edit_tracker, scene, TrackedField::Rotation, *selected,
            "Rotation", "transform_rotation",
            selected->transform.rotation_degrees, 1.0f, 0.0f, 0.0f, "%.1f",
            "Rotation");

        ImGui::EndDisabled();
        tooling::imgui::property_table::end();
      }
    }

    if (tooling::imgui::layout::collapsing_header("Size")) {
      if (tooling::imgui::property_table::begin("##size")) {
        ImGui::BeginDisabled(!can_scale);

        tooling::editor::tracked_property_table::slider_int(
            m_object_edit_tracker, scene, TrackedField::Size, *selected,
            "Width", "##width", selected->size.width, k_min_object_size,
            max_object_size(*selected), "Width");

        tooling::editor::tracked_property_table::slider_int(
            m_object_edit_tracker, scene, TrackedField::Size, *selected,
            "Height", "##height", selected->size.height, k_min_object_size,
            max_object_size(*selected), "Height");

        ImGui::EndDisabled();
        tooling::imgui::property_table::end();
      }
    }

    if (tooling::imgui::layout::collapsing_header("Render")) {
      if (tooling::imgui::property_table::begin("##rendering")) {
        ImGui::BeginDisabled(!can_edit);
        int render_type = render_type_index(selected->render.type);

        if (tooling::imgui::property_table::combo(
                "Type", "##render_type", render_type,
                k_render_type_labels.data(),
                static_cast<int>(k_render_type_labels.size()))) {
          const GameObject before = *selected;
          selected->render.type =
              k_render_types[static_cast<std::size_t>(render_type)];

          tooling::editor::tracked_property_table::commit_if_changed(
              scene, TrackedField::RenderType, before, *selected,
              k_render_type_labels[static_cast<std::size_t>(render_type)]);
        }

        switch (selected->render.type) {
        case RenderType::Rectangle: {
          tooling::editor::tracked_property_table::color3(
              m_object_edit_tracker, scene, TrackedField::Colour, *selected,
              "Colour", "##colour", selected->render.rectangle.color,
              "Rectangle colour");
        } break;

        case RenderType::Sprite: {
          tooling::editor::tracked_property_table::sprite_picker(
              scene, TrackedField::Sprite, *selected, "Sprite", "##sprite_key",
              selected->render.sprite.sprite_key, "Sprite key");
        }
          {
            tooling::editor::tracked_property_table::checkbox(
                scene, TrackedField::Sprite, *selected, "Flip X",
                "##sprite_flip_x", selected->render.sprite.flip_x, "Flip X");
          }
          break;

        case RenderType::Text:
          draw_text_properties(scene, *selected, text_field_was_active);
          break;

        case RenderType::SpriteSheet:
          draw_sprite_sheet_properties(scene, *selected);
          break;
        }

        if (object_concepts::supports_camera_anchor(*selected) ||
            camera_anchored) {
          int anchor = selected->anchored_to_camera() ? 1 : 0;

          if (tooling::imgui::property_table::combo(
                  "Anchor", "##render_anchor", anchor,
                  k_render_anchor_labels.data(),
                  static_cast<int>(k_render_anchor_labels.size()))) {
            const GameObject before = *selected;
            set_render_anchor(
                *selected, k_render_anchors[static_cast<std::size_t>(anchor)]);

            tooling::editor::tracked_property_table::commit_if_changed(
                scene, TrackedField::Anchor, before, *selected,
                k_render_anchor_labels[static_cast<std::size_t>(anchor)]);
          }

          if (selected->anchored_to_camera()) {
            tooling::imgui::property_table::text_wrapped(
                "", "Position and size are in pixels from the top-left of the "
                    "view. It ignores camera movement and zoom.");
          }
        }

        tooling::editor::tracked_property_table::drag_int(
            m_object_edit_tracker, scene, TrackedField::ZIndex, *selected,
            "Z Index", "##z_index", selected->render.z_index, 1.0f, 0, 0,
            "Z Index");

        {
          const bool can_reorder = can_edit && selection.selected_count() == 1;
          ImGui::BeginDisabled(!can_reorder);

          tooling::imgui::property_table::begin_row("");
          if (ImGui::SmallButton("-1")) {
            nudge_selected_object_render_order(scene, -1);
          }
          ImGui::SameLine();
          if (ImGui::SmallButton("+1")) {
            nudge_selected_object_render_order(scene, 1);
          }

          ImGui::EndDisabled();
        }

        ImGui::EndDisabled();
        tooling::imgui::property_table::end();
      }
    }
  }

  void Inspector::draw_sprite_sheet_properties(Scene& scene,
                                               GameObject& selected) {
    SpriteSheetVisual& visual = selected.render.sprite_sheet;
    const SpriteSheetLibrary* library =
        std::as_const(scene).world_scene_context().sprite_sheets;

    if (!library || library->empty()) {
      tooling::imgui::property_table::text_wrapped(
          "Sheet", "This scene has no sprite sheets.");
    } else {
      std::vector<const char*> sheet_labels;
      sheet_labels.reserve(library->sheets.size());
      int current_sheet = -1;

      for (std::size_t i = 0; i < library->sheets.size(); ++i) {
        sheet_labels.push_back(library->sheets[i].name.c_str());

        if (library->sheets[i].name == visual.sheet) {
          current_sheet = static_cast<int>(i);
        }
      }

      if (tooling::imgui::property_table::combo(
              "Sheet", "##sprite_sheet_sheet", current_sheet,
              sheet_labels.data(), static_cast<int>(sheet_labels.size())) &&
          current_sheet >= 0) {
        const GameObject before = selected;
        const SpriteSheet& chosen =
            library->sheets[static_cast<std::size_t>(current_sheet)];

        visual.sheet = chosen.name;
        visual.sprite = chosen.sprites.empty() ? std::string{}
                                               : chosen.sprites.front().name;

        tooling::editor::tracked_property_table::commit_if_changed(
            scene, TrackedField::SpriteSheet, before, selected, chosen.name);
      }

      if (const SpriteSheet* sheet = library->find_sheet(visual.sheet)) {
        if (sheet->sprites.empty()) {
          tooling::imgui::property_table::text_wrapped(
              "Sprite", "This sheet has no sprites.");
        } else {
          std::vector<const char*> sprite_labels;
          sprite_labels.reserve(sheet->sprites.size());
          int current_sprite = -1;

          for (std::size_t i = 0; i < sheet->sprites.size(); ++i) {
            sprite_labels.push_back(sheet->sprites[i].name.c_str());

            if (sheet->sprites[i].name == visual.sprite) {
              current_sprite = static_cast<int>(i);
            }
          }

          if (tooling::imgui::property_table::combo(
                  "Sprite", "##sprite_sheet_sprite", current_sprite,
                  sprite_labels.data(),
                  static_cast<int>(sprite_labels.size())) &&
              current_sprite >= 0) {
            const GameObject before = selected;
            const SheetSprite& chosen =
                sheet->sprites[static_cast<std::size_t>(current_sprite)];

            visual.sprite = chosen.name;

            tooling::editor::tracked_property_table::commit_if_changed(
                scene, TrackedField::SpriteSheet, before, selected,
                chosen.name);
          }
        }
      } else if (!visual.sheet.empty()) {
        tooling::imgui::property_table::text_wrapped(
            "", "This object names a sheet the scene does not have.");
      }

      if (!resolve_sprite_sheet_frame(*library, visual, 0)) {
        tooling::imgui::property_table::text_wrapped(
            "", "No cell to draw, so a placeholder is shown.");
      }
    }

    if (library) {
      if (const SpriteSheet* sheet = library->find_sheet(visual.sheet)) {
        if (const SheetSprite* sprite = sheet->find_sprite(visual.sprite)) {
          if (const std::optional<int> count =
                  sprite_frame_count(*sheet, *sprite)) {
            const std::string frames = std::to_string(*count);
            tooling::imgui::property_table::text("Frames", frames.c_str());
          }
        }
      }
    }

    tooling::editor::tracked_property_table::drag_float(
        m_object_edit_tracker, scene, TrackedField::SpriteSheet, selected,
        "Speed (fps)", "##sprite_sheet_fps", visual.frames_per_second, 0.1f,
        k_min_frames_per_second, k_max_frames_per_second, "%.1f", "Speed");

    tooling::editor::tracked_property_table::checkbox(
        scene, TrackedField::SpriteSheet, selected, "Loop",
        "##sprite_sheet_loop", visual.loop, "Loop");

    tooling::editor::tracked_property_table::checkbox(
        scene, TrackedField::SpriteSheet, selected, "Flip X",
        "##sprite_sheet_flip_x", visual.flip_x, "Flip X");
  }

  void Inspector::draw_text_properties(Scene& scene, GameObject& selected,
                                       bool text_field_was_active) {
    TextVisual& text = selected.render.text;

    if (!text_field_was_active) {
      std::snprintf(m_text_buffer.data(), m_text_buffer.size(), "%s",
                    text.text.c_str());
    }

    tooling::editor::tracked_property_table::input_text(
        m_object_edit_tracker, scene, TrackedField::Text, selected, "Text",
        "##text", m_text_buffer.data(), m_text_buffer.size(), text.text,
        "Text");
    m_text_field_active = ImGui::IsItemActive();

    const std::vector<FontResource>& fonts = font_resources();
    const std::vector<const char*>& labels = font_labels();
    int current_font = font_index(text.font_key);

    if (tooling::imgui::property_table::combo(
            "Font", "##text_font", current_font, labels.data(),
            static_cast<int>(labels.size())) &&
        current_font >= 0 &&
        static_cast<std::size_t>(current_font) < fonts.size()) {
      const FontResource& chosen =
          fonts[static_cast<std::size_t>(current_font)];
      const GameObject before = selected;
      text.font_key = std::string(chosen.key);

      tooling::editor::tracked_property_table::commit_if_changed(
          scene, TrackedField::Font, before, selected, chosen.label);
    }

    tooling::editor::tracked_property_table::slider_int(
        m_object_edit_tracker, scene, TrackedField::FontSize, selected,
        "Font Size", "##text_size", text.size_px, k_min_text_size,
        k_max_text_size, "Font size");

    tooling::editor::tracked_property_table::color3(
        m_object_edit_tracker, scene, TrackedField::Colour, selected, "Colour",
        "##text_colour", text.color, "Text colour");
  }

  void Inspector::draw_computed(GameObjectManager& objects,
                                EditorSelection& selection,
                                const Camera& camera) {
    GameObject* selected = selection.selected_object(objects);
    if (!selected) {
      return;
    }

    if (tooling::imgui::layout::collapsing_header("Computed", false)) {
      if (tooling::imgui::property_table::begin("##computed")) {
        const Transform screen_pos =
            selected->anchored_to_camera()
                ? Transform{selected->transform.x, selected->transform.y}
                : Transform{selected->transform.x - camera.x,
                            selected->transform.y - camera.y};

        char screen_pos_buffer[64];
        std::snprintf(screen_pos_buffer, sizeof(screen_pos_buffer),
                      "x %.1f, y %.1f", screen_pos.x, screen_pos.y);

        tooling::imgui::property_table::text("Screen Position",
                                             screen_pos_buffer);
        tooling::imgui::property_table::end();
      }
    }
  }

  void Inspector::draw_flags(Scene& scene, GameObjectManager& objects,
                             EditorSelection& selection) {
    GameObject* selected = selection.selected_object(objects);
    if (!selected) {
      return;
    }

    if (tooling::imgui::layout::collapsing_header(
            "Collision / Editor / Lifecycle", false)) {
      if (tooling::imgui::property_table::begin("##flags")) {
        const bool can_edit = scene.object_is_editable(*selected);
        ImGui::BeginDisabled(!can_edit);

        {
          tooling::editor::tracked_property_table::checkbox(
              scene, TrackedField::Flag, *selected, "Lifecycle Active",
              "##active", selected->lifecycle.active, "Lifecycle Active");
        }

        {
          tooling::editor::tracked_property_table::checkbox(
              scene, TrackedField::Flag, *selected, "Render Visible",
              "##visible", selected->render.visible, "Render Visible");
        }

        {
          ImGui::BeginDisabled(selected->anchored_to_camera());
          tooling::editor::tracked_property_table::checkbox(
              scene, TrackedField::Flag, *selected, "Collision Solid",
              "##solid", selected->collision.solid, "Collision Solid");
          ImGui::EndDisabled();
        }
        ImGui::EndDisabled();

        tooling::imgui::property_table::checkbox_readonly(
            "Editor Selectable", "##editor_selectable",
            selected->editor.selectable);
        tooling::imgui::property_table::checkbox_readonly(
            "Editor Renameable", "##editor_renameable",
            selected->editor.renameable);
        tooling::imgui::property_table::checkbox_readonly(
            "Editor Cloneable", "##editor_cloneable",
            selected->editor.cloneable);
        tooling::imgui::property_table::checkbox_readonly(
            "Runtime Persistent", "##runtime_persistent",
            selected->behaviour.persistent);

        tooling::imgui::property_table::end();
      }
    }
  }

  void Inspector::sync_rename_buffer(const GameObject* selected) {
    if (!selected) {
      m_rename_target_id.reset();
      m_rename_buffer[0] = '\0';
      return;
    }

    if (m_rename_target_id.has_value() &&
        m_rename_target_id.value() == selected->identity.id) {
      return;
    }

    m_rename_target_id = selected->identity.id;
    std::snprintf(m_rename_buffer.data(), m_rename_buffer.size(), "%s",
                  selected->identity.name.c_str());
  }

} // namespace prune
