#include <algorithm>
#include <array>
#include <cfloat>
#include <format>
#include <span>
#include <string>
#include <utility>

#include "imgui.h"

#include "prune/editor/editor_tool.hpp"
#include "prune/scene/editor_selection.hpp"
#include "prune/scene/scene.hpp"
#include "prune/scene/scene_editor_factory.hpp"
#include "prune/tooling/editor_layout.hpp"
#include "prune/tooling/imgui/shortcut.hpp"
#include "prune/tooling/theme.hpp"
#include "prune/tooling/ui.hpp"

namespace prune {

  namespace {

    constexpr float k_transport_button_width = 56.0f;
    constexpr const char* k_scene_window_name = "Scene";
    constexpr float k_status_text_gap = 16.0f;
    constexpr float k_tooltip_wrap_chars = 35.0f;
    constexpr float k_active_border_thickness = 2.0f;
    constexpr float k_active_border_inset = k_active_border_thickness * 0.5f;

    constexpr std::array<EditorTool, 4> k_editor_tools{
        EditorTool::Select, EditorTool::Move, EditorTool::Scale,
        EditorTool::Rotate};

    [[nodiscard]] std::string elide_to_width(const std::string& text,
                                             const float max_width) {
      if (ImGui::CalcTextSize(text.c_str()).x <= max_width) {
        return text;
      }

      constexpr const char* k_ellipsis = "...";
      const float limit = max_width - ImGui::CalcTextSize(k_ellipsis).x;

      std::size_t length = text.size();
      while (length > 0 &&
             ImGui::CalcTextSize(text.c_str(), text.c_str() + length).x >
                 limit) {
        --length;
        while (length > 0 &&
               (static_cast<unsigned char>(text[length]) & 0xC0) == 0x80) {
          --length;
        }
      }

      return text.substr(0, length) + k_ellipsis;
    }

    [[nodiscard]] bool highlighted_button(const char* label, const ImVec2& size,
                                          const bool highlighted) {
      if (highlighted) {
        ImGui::PushStyleColor(ImGuiCol_Button,
                              ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                              ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
      }

      const bool pressed = ImGui::Button(label, size);

      if (highlighted) {
        ImGui::PopStyleColor(2);
      }

      return pressed;
    }

  } // namespace

  Ui::Ui() = default;
  Ui::~Ui() { destroy_scene_render_target(); }

  void Ui::save_scene(Scene& scene) {
    const std::string scene_file_path{scene.default_file_path()};

    if (scene_file_path.empty()) {
      m_file_status = "Save failed: no scene file path is available.";
      m_file_status_is_error = true;
      return;
    }

    std::string error;
    if (scene.save_to_file(scene_file_path, error)) {
      m_file_status = "Saved scene to " + scene_file_path;
      m_file_status_is_error = false;
    } else {
      m_file_status = "Save failed: " + error;
      m_file_status_is_error = true;
    }
  }

  SceneEditor& Ui::ensure_scene_editor(const Scene& scene) {
    const SceneDescriptor* descriptor =
        scene_descriptor_for_id(scene.scene_type_id());
    const SceneType desired_type =
        descriptor ? descriptor->type : SceneType::SimpleShooter;

    if (!m_has_scene_editor || m_scene_editor_type != desired_type ||
        m_scene_editor_scene != &scene) {
      m_scene_editor = SceneEditorFactory::create(desired_type);
      m_scene_editor_type = desired_type;
      m_has_scene_editor = true;
      m_scene_editor_scene = &scene;
      m_previous_selected_id = scene.selection().selected_id();
      m_requested_tab.reset();
      m_background_panel.discard_pending_edits();
      m_player_panel.reset();
      m_events_panel.reset();
      m_sprite_sheets_panel.reset();
    }

    return *m_scene_editor;
  }

  void Ui::build(Scene& scene, SDL_Renderer* renderer,
                 bool& new_scene_requested, SceneType& new_scene_type,
                 bool& load_scene_requested, bool& audio_enabled,
                 bool audio_available) {
    SceneEditor& scene_editor = ensure_scene_editor(scene);

    draw_menu_bar(scene, new_scene_requested, new_scene_type,
                  load_scene_requested, audio_enabled, audio_available);

    if (tooling::imgui::shortcut::pressed(ImGuiMod_Ctrl | ImGuiKey_S)) {
      save_scene(scene);
    }
    if (tooling::imgui::shortcut::pressed(ImGuiMod_Ctrl | ImGuiKey_Z)) {
      scene.undo_editor_command();
    }
    if (tooling::imgui::shortcut::pressed(ImGuiMod_Ctrl | ImGuiKey_Y)) {
      scene.redo_editor_command();
    }

    draw_scene_viewport(scene, scene_editor, renderer);
    draw_tool_rail(scene);
    draw_outliner(scene);
    draw_inspector(scene, scene_editor, renderer);
    draw_status_bar(scene);
    draw_floating_windows(scene);
  }

  void Ui::draw_menu_bar(Scene& scene, bool& new_scene_requested,
                         SceneType& new_scene_type, bool& load_scene_requested,
                         bool& audio_enabled, bool audio_available) {
    if (!ImGui::BeginMainMenuBar()) {
      return;
    }

    ImGui::Text("%.*s%s", static_cast<int>(scene.scene_name().size()),
                scene.scene_name().data(), scene.is_dirty() ? " *" : "");
    ImGui::Separator();

    if (ImGui::BeginMenu("File")) {
      if (ImGui::BeginMenu("New Scene")) {
        for (const SceneDescriptor& descriptor : k_scene_descriptors) {
          if (ImGui::MenuItem(descriptor.label.data())) {
            new_scene_type = descriptor.type;
            new_scene_requested = true;
          }
        }

        ImGui::EndMenu();
      }

      ImGui::Separator();

      if (ImGui::MenuItem("Save Scene", "Ctrl+S")) {
        save_scene(scene);
      }

      if (ImGui::MenuItem("Load Scene")) {
        load_scene_requested = true;
      }

      ImGui::Separator();
      ImGui::MenuItem("Options", nullptr, &m_show_view_grid_options);

      ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Edit")) {
      const EditorCommandHistory& history = scene.editor_command_history();
      const bool can_undo_redo = scene.runtime_stopped();

      if (ImGui::MenuItem("Undo", "Ctrl+Z", false,
                          history.can_undo() && can_undo_redo)) {
        scene.undo_editor_command();
      }

      if (ImGui::MenuItem("Redo", "Ctrl+Y", false,
                          history.can_redo() && can_undo_redo)) {
        scene.redo_editor_command();
      }

      ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Audio")) {
      if (!audio_available) {
        ImGui::BeginDisabled();
      }

      ImGui::MenuItem("Sound Enabled", nullptr, &audio_enabled);

      if (!audio_available) {
        ImGui::EndDisabled();
        ImGui::TextDisabled("Audio device unavailable");
      }

      ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("View")) {
      ImGui::MenuItem("Command History", nullptr, &m_show_command_history);
      ImGui::MenuItem("Stats", nullptr, &m_show_stats);
      ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Help")) {
      ImGui::MenuItem("Controls", nullptr, &m_show_controls);
      ImGui::MenuItem("ImGui Demo", nullptr, &m_show_imgui_demo);
      ImGui::EndMenu();
    }

    draw_transport(scene);

    ImGui::EndMainMenuBar();
  }

  void Ui::draw_transport(Scene& scene) {
    const ImGuiStyle& style = ImGui::GetStyle();
    const ImVec2 button_size(k_transport_button_width, 0.0f);

    const float group_width =
        (k_transport_button_width * 3.0f) + (style.ItemSpacing.x * 2.0f);
    const float centred_x = (ImGui::GetWindowWidth() - group_width) * 0.5f;

    ImGui::SetCursorPosX(
        std::max(centred_x, ImGui::GetCursorPosX() + style.ItemSpacing.x));

    if (ImGui::Button("Reset", button_size)) {
      scene.reset_runtime();
      ImGui::SetWindowFocus(k_scene_window_name);
    }

    const bool show_play = scene.runtime_stopped() || scene.runtime_paused();
    if (highlighted_button(show_play ? "Play" : "Pause", button_size, true)) {
      if (show_play) {
        scene.play_runtime();
        ImGui::SetWindowFocus(k_scene_window_name);
      } else {
        scene.pause_runtime();
      }
    }

    ImGui::BeginDisabled(scene.runtime_stopped());
    if (ImGui::Button("Stop", button_size)) {
      scene.stop_runtime();
    }
    ImGui::EndDisabled();
  }

  void Ui::draw_tool_rail(Scene& scene) {
    tooling::EditorLayout::tool_rail();

    if (ImGui::Begin("Tools", nullptr,
                     tooling::EditorLayout::fixed_panel_flags() |
                         ImGuiWindowFlags_NoScrollbar |
                         ImGuiWindowFlags_NoScrollWithMouse)) {
      const ImVec2 full_width(-FLT_MIN, 0.0f);

      ImGui::TextDisabled("Tools");

      for (const EditorTool tool : k_editor_tools) {
        if (highlighted_button(editor_tool_label(tool), full_width,
                               scene.current_editor_tool() == tool)) {
          scene.set_current_editor_tool(tool);
        }
      }

      const std::span<const SceneCreationAction> actions =
          scene.scene_creation_actions();

      if (!actions.empty()) {
        ImGui::Separator();

        ImGui::BeginDisabled(!scene.runtime_stopped());
        if (ImGui::Button("+ Add", full_width)) {
          ImGui::OpenPopup("##add_object");
        }
        ImGui::EndDisabled();

        const ImVec2 popup_position(ImGui::GetItemRectMax().x +
                                        ImGui::GetStyle().ItemSpacing.x,
                                    ImGui::GetItemRectMin().y);

        ImGui::SetNextWindowPos(popup_position);
        if (ImGui::BeginPopup("##add_object")) {
          for (const SceneCreationAction& action : actions) {
            const std::string label(action.label);
            ImGui::PushID(action.id.data(),
                          action.id.data() + action.id.size());

            if (ImGui::Selectable(label.c_str())) {
              scene.execute_scene_creation_action(action.id);
            }

            ImGui::PopID();
          }

          ImGui::EndPopup();
        }
      }

      const WorldSceneContext context = scene.world_scene_context();
      const ImGuiStyle& style = ImGui::GetStyle();

      const float section_height = ImGui::GetTextLineHeightWithSpacing() +
                                   (style.ItemSpacing.y * 2.0f) + 1.0f;
      const float grid_block_height =
          context.available()
              ? section_height + (ImGui::GetFrameHeightWithSpacing() * 2.0f)
              : 0.0f;
      const float overlay_block_height =
          section_height + (ImGui::GetFrameHeightWithSpacing() * 4.0f);
      const float bottom_blocks_y = ImGui::GetWindowHeight() -
                                    style.WindowPadding.y - grid_block_height -
                                    overlay_block_height;

      if (bottom_blocks_y > ImGui::GetCursorPosY()) {
        ImGui::SetCursorPosY(bottom_blocks_y);
      }

      if (context.available()) {
        GridOptions& grid = *context.grid_options;

        ImGui::Separator();
        ImGui::TextDisabled("Grid");
        ImGui::Checkbox("Snap", &grid.snap_to_grid);

        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::SliderInt("##grid_size", &grid.grid_size, grid.min_grid_size,
                         grid.max_grid_size, "%d px");
      }

      SceneOptions& scene_options = scene.get_scene_options();
      DebugOverlayOptions& overlays = scene_options.debug_overlays;

      ImGui::Separator();
      ImGui::TextDisabled("Overlays");
      ImGui::Checkbox("Image", &scene_options.show_background_while_editing);
      ImGui::SetItemTooltip("Background image while editing");
      ImGui::Checkbox("Bounds", &overlays.show_collision_bounds);
      ImGui::SetItemTooltip("Collision bounds");
      ImGui::Checkbox("Markers", &overlays.show_runtime_markers);
      ImGui::SetItemTooltip("Runtime object markers");
      ImGui::Checkbox("Labels", &overlays.show_role_labels);
      ImGui::SetItemTooltip("Scene role labels");
    }

    ImGui::End();
  }

  void Ui::draw_outliner(Scene& scene) {
    tooling::EditorLayout::outliner();

    if (ImGui::Begin("Outliner", nullptr,
                     tooling::EditorLayout::fixed_panel_flags() |
                         ImGuiWindowFlags_NoScrollbar |
                         ImGuiWindowFlags_NoScrollWithMouse)) {
      ImGui::SeparatorText("Objects");

      m_outliner.draw(scene.get_object_manager(), scene.selection(), scene);
    }

    ImGui::End();
  }

  void Ui::draw_inspector(Scene& scene, SceneEditor& scene_editor,
                          SDL_Renderer* renderer) {
    tooling::EditorLayout::inspector();

    if (ImGui::Begin("Inspector", nullptr,
                     tooling::EditorLayout::fixed_panel_flags() |
                         ImGuiWindowFlags_NoScrollbar |
                         ImGuiWindowFlags_NoScrollWithMouse)) {
      bool show_object_tab = false;
      bool show_scene_tab = false;
      bool show_player_tab = false;
      bool show_events_tab = false;
      bool show_sheets_tab = false;

      request_player_tab_on_selection_change(scene);

      const std::optional<InspectorTab> requested_tab =
          std::exchange(m_requested_tab, std::nullopt);
      const auto tab_flags = [&](InspectorTab tab) {
        return requested_tab == tab ? ImGuiTabItemFlags_SetSelected
                                    : ImGuiTabItemFlags_None;
      };

      if (ImGui::BeginTabBar("##inspector_tabs")) {
        show_object_tab = ImGui::BeginTabItem("Object", nullptr,
                                              tab_flags(InspectorTab::Object));
        if (show_object_tab) {
          ImGui::EndTabItem();
        }

        show_scene_tab = ImGui::BeginTabItem("Scene", nullptr,
                                             tab_flags(InspectorTab::Scene));
        if (show_scene_tab) {
          ImGui::EndTabItem();
        }

        if (!scene.player_concept_id().empty() &&
            scene.world_scene_context().event_bindings != nullptr) {
          show_player_tab = ImGui::BeginTabItem(
              "Player", nullptr, tab_flags(InspectorTab::Player));
          if (show_player_tab) {
            ImGui::EndTabItem();
          }
        }

        if (scene.world_scene_context().event_bindings != nullptr) {
          show_events_tab = ImGui::BeginTabItem(
              "Events", nullptr, tab_flags(InspectorTab::Events));
          if (show_events_tab) {
            ImGui::EndTabItem();
          }
        }

        if (scene.world_scene_context().sprite_sheets != nullptr) {
          show_sheets_tab = ImGui::BeginTabItem(
              "Sprites", nullptr, tab_flags(InspectorTab::Sprites));
          if (show_sheets_tab) {
            ImGui::EndTabItem();
          }
        }

        ImGui::EndTabBar();
      }

      if (!show_scene_tab) {
        m_background_panel.discard_pending_edits();
        scene_editor.discard_pending_edits();
      }
      if (!show_player_tab) {
        m_player_panel.discard_pending_edits();
      }
      if (!show_events_tab) {
        m_events_panel.discard_pending_edits();
      }
      if (!show_sheets_tab) {
        m_sprite_sheets_panel.discard_pending_edits();
      }

      if (ImGui::BeginChild("##inspector_body", ImVec2(0.0f, 0.0f))) {
        if (show_object_tab) {
          draw_object_tab(scene, scene_editor);
        } else if (show_scene_tab) {
          m_background_panel.draw(scene);
          scene_editor.draw_scene_tools(scene);
        } else if (show_player_tab) {
          m_player_panel.draw(scene);
        } else if (show_events_tab) {
          m_events_panel.draw(scene);
        } else if (show_sheets_tab) {
          m_sprite_sheets_panel.draw(scene, renderer);
        }
      }
      ImGui::EndChild();
    }

    ImGui::End();
  }

  void Ui::request_player_tab_on_selection_change(Scene& scene) {
    const GameObject* selected =
        scene.selection().selected_object(scene.get_object_manager());

    if (selection_changed_to_concept(m_previous_selected_id, selected,
                                     scene.player_concept_id())) {
      m_requested_tab = InspectorTab::Player;
    }

    m_previous_selected_id =
        selected != nullptr ? selected->identity.id : k_invalid_game_object_id;
  }

  void Ui::draw_object_tab(Scene& scene, SceneEditor& scene_editor) {
    const WorldSceneContext context = scene.world_scene_context();

    if (context.available()) {
      m_inspector.draw_editing(scene);
    }

    if (GameObject* selected =
            scene.selection().selected_object(scene.get_object_manager())) {
      scene_editor.draw_scene_inspector(scene, *selected);
    }

    if (context.available()) {
      m_inspector.draw_details(scene, context.camera->active());
    }
  }

  void Ui::draw_status_bar(Scene& scene) {
    tooling::EditorLayout::status_bar();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                        tooling::EditorLayout::status_bar_padding());
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(0.0f, 0.0f));
    const bool visible = ImGui::Begin(
        "##status_bar", nullptr,
        tooling::EditorLayout::fixed_panel_flags() |
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(2);

    if (visible) {
      std::string summary = std::format("{} selected, {} objects",
                                        scene.selection().selected_count(),
                                        scene.get_object_manager().count());

      const WorldSceneContext context = scene.world_scene_context();
      if (context.available()) {
        const Camera& camera = context.camera->active();
        summary += std::format("   cam {:.0f}, {:.0f}", camera.x, camera.y);
      }

      summary += std::format("   {:.0f} fps", ImGui::GetIO().Framerate);

      const float summary_x = ImGui::GetWindowWidth() -
                              ImGui::CalcTextSize(summary.c_str()).x -
                              ImGui::GetStyle().WindowPadding.x;

      const std::string message =
          m_file_status.empty() ? std::string("Ready") : m_file_status;
      const std::string shown =
          elide_to_width(message, std::max(summary_x - k_status_text_gap -
                                               ImGui::GetCursorPosX(),
                                           0.0f));

      if (!m_file_status.empty() && m_file_status_is_error) {
        ImGui::TextColored(ImVec4(0.90f, 0.35f, 0.40f, 1.0f), "%s",
                           shown.c_str());
      } else {
        ImGui::TextDisabled("%s", shown.c_str());
      }

      if (shown != message && ImGui::BeginItemTooltip()) {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * k_tooltip_wrap_chars);
        ImGui::TextUnformatted(message.c_str());
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
      }

      ImGui::SameLine();
      ImGui::SetCursorPosX(
          std::max(summary_x, ImGui::GetCursorPosX() + k_status_text_gap));
      ImGui::TextDisabled("%s", summary.c_str());
    }

    ImGui::End();
  }

  void Ui::draw_floating_windows(Scene& scene) {
    if (m_show_view_grid_options) {
      tooling::EditorLayout::options();

      if (ImGui::Begin("Options", &m_show_view_grid_options)) {
        WorldSceneContext context = scene.world_scene_context();
        if (context.available()) {
          m_options.draw(scene.get_scene_options(), *context.grid_options,
                         *context.camera);
        } else {
          ImGui::TextUnformatted(
              "This scene does not expose generic world options.");
        }
      }
      ImGui::End();
    }

    if (m_show_command_history) {
      tooling::EditorLayout::command_history();

      if (ImGui::Begin("Command History", &m_show_command_history)) {
        m_command_history.draw(scene);
      }
      ImGui::End();
    }

    if (m_show_controls) {
      tooling::EditorLayout::controls();

      if (ImGui::Begin("Controls", &m_show_controls)) {
        m_controls.draw();
      }
      ImGui::End();
    }

    if (m_show_stats) {
      tooling::EditorLayout::stats();

      if (ImGui::Begin("Stats", &m_show_stats)) {
        WorldSceneContext context = scene.world_scene_context();
        if (context.available()) {
          m_stats.draw(scene.get_object_manager(), scene.selection(),
                       scene.get_viewport(), *context.camera);
        } else {
          ImGui::TextUnformatted(
              "This scene does not expose generic world stats.");
        }
      }
      ImGui::End();
    }

    if (m_show_imgui_demo) {
      ImGui::ShowDemoWindow(&m_show_imgui_demo);
    }
  }

  void Ui::destroy_scene_render_target() {
    if (m_scene_render_target) {
      SDL_DestroyTexture(m_scene_render_target);
      m_scene_render_target = nullptr;
    }

    m_scene_render_target_width = 0;
    m_scene_render_target_height = 0;
  }

  void Ui::ensure_scene_render_target(SDL_Renderer* renderer, int width,
                                      int height) {
    width = std::max(1, width);
    height = std::max(1, height);

    if (m_scene_render_target && m_scene_render_target_width == width &&
        m_scene_render_target_height == height) {
      return;
    }

    destroy_scene_render_target();

    m_scene_render_target =
        SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888,
                          SDL_TEXTUREACCESS_TARGET, width, height);

    if (!m_scene_render_target) {
      return;
    }

    SDL_SetTextureBlendMode(m_scene_render_target, SDL_BLENDMODE_BLEND);

    m_scene_render_target_width = width;
    m_scene_render_target_height = height;
  }

  void Ui::draw_scene_viewport(Scene& scene, SceneEditor& scene_editor,
                               SDL_Renderer* renderer) {
    tooling::EditorLayout::scene_viewport();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    const bool visible = ImGui::Begin(
        k_scene_window_name, nullptr,
        tooling::EditorLayout::fixed_panel_flags() |
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();

    if (!visible) {
      scene.set_viewport({});
      ImGui::End();
      return;
    }

    const ImVec2 viewport_pos = ImGui::GetCursorScreenPos();
    ImVec2 viewport_size = ImGui::GetContentRegionAvail();

    viewport_size.x = std::max(viewport_size.x, 1.0f);
    viewport_size.y = std::max(viewport_size.y, 1.0f);

    SceneViewport viewport{};
    viewport.screen_x = static_cast<int>(viewport_pos.x);
    viewport.screen_y = static_cast<int>(viewport_pos.y);
    viewport.width = static_cast<int>(viewport_size.x);
    viewport.height = static_cast<int>(viewport_size.y);
    viewport.focused =
        ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);

    const ImGuiIO& io = ImGui::GetIO();
    viewport.keyboard_input_enabled =
        viewport.focused && !io.WantCaptureKeyboard && !io.WantTextInput;

    ensure_scene_render_target(renderer, viewport.width, viewport.height);

    if (m_scene_render_target) {
      const ImVec2 viewport_max{viewport_pos.x + viewport_size.x,
                                viewport_pos.y + viewport_size.y};

      ImGui::InvisibleButton("##scene_viewport_input", viewport_size);
      viewport.hovered = ImGui::IsItemHovered(
                             ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
                         ImGui::IsMouseHoveringRect(viewport_pos, viewport_max);

      ImDrawList* draw_list = ImGui::GetWindowDrawList();
      draw_list->AddImage(reinterpret_cast<ImTextureID>(m_scene_render_target),
                          viewport_pos, viewport_max);

      scene.set_viewport(viewport);
      scene_editor.draw_viewport_overlays(scene);

      if (viewport.keyboard_input_enabled) {
        draw_list->AddRect(ImVec2(viewport_pos.x + k_active_border_inset,
                                  viewport_pos.y + k_active_border_inset),
                           ImVec2(viewport_max.x - k_active_border_inset,
                                  viewport_max.y - k_active_border_inset),
                           tooling::viewport_active_border_colour(), 0.0f, 0,
                           k_active_border_thickness);
      }
    } else {
      ImGui::Dummy(viewport_size);
      ImGui::TextUnformatted("Failed to create scene render target.");
      viewport.hovered = false;
    }

    if (!m_scene_render_target) {
      scene.set_viewport(viewport);
    }

    ImGui::End();
  }

  void Ui::render_scene_viewport_content(Scene& scene, SDL_Renderer* renderer) {
    const SceneViewport& viewport = scene.get_viewport();

    if (!viewport.has_area()) {
      return;
    }

    ensure_scene_render_target(renderer, viewport.width, viewport.height);

    if (!m_scene_render_target) {
      return;
    }

    SDL_Texture* previous_target = SDL_GetRenderTarget(renderer);

    SDL_SetRenderTarget(renderer, m_scene_render_target);
    SDL_SetRenderDrawColor(renderer, 18, 14, 24, 255);
    SDL_RenderClear(renderer);

    scene.render(renderer);

    SDL_SetRenderTarget(renderer, previous_target);
  }

  void Ui::set_file_status(std::string status, bool is_error) {
    m_file_status = std::move(status);
    m_file_status_is_error = is_error;
  }
} // namespace prune
