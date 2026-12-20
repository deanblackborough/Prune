#pragma once

#include <memory>
#include <optional>
#include <string>

#include <SDL2/SDL.h>

#include "prune/scene/scene_factory.hpp"
#include "prune/tooling/background_panel.hpp"
#include "prune/tooling/command_history.hpp"
#include "prune/tooling/controls.hpp"
#include "prune/tooling/events_panel.hpp"
#include "prune/tooling/inspector.hpp"
#include "prune/tooling/options.hpp"
#include "prune/tooling/outliner.hpp"
#include "prune/tooling/player_panel.hpp"
#include "prune/tooling/sprite_sheets_panel.hpp"
#include "prune/tooling/stats.hpp"

namespace prune {

  class Scene;
  class SceneEditor;

  class Ui {
  public:
    Ui();
    ~Ui();

    void build(Scene& scene, SDL_Renderer* renderer, bool& new_scene_requested,
               SceneType& new_scene_type, bool& load_scene_requested,
               bool& audio_enabled, bool audio_available);
    void render_scene_viewport_content(Scene& scene, SDL_Renderer* renderer);
    void set_file_status(std::string status, bool is_error);

  private:
    void save_scene(Scene& scene);
    void draw_menu_bar(Scene& scene, bool& new_scene_requested,
                       SceneType& new_scene_type, bool& load_scene_requested,
                       bool& audio_enabled, bool audio_available);
    void draw_transport(Scene& scene);
    void draw_tool_rail(Scene& scene);
    void draw_outliner(Scene& scene);
    void draw_inspector(Scene& scene, SceneEditor& scene_editor,
                        SDL_Renderer* renderer);
    void draw_object_tab(Scene& scene, SceneEditor& scene_editor);
    void request_player_tab_on_selection_change(Scene& scene);
    void draw_status_bar(Scene& scene);
    void draw_floating_windows(Scene& scene);
    void draw_scene_viewport(Scene& scene, SceneEditor& scene_editor,
                             SDL_Renderer* renderer);
    void ensure_scene_render_target(SDL_Renderer* renderer, int width,
                                    int height);
    void destroy_scene_render_target();
    SceneEditor& ensure_scene_editor(const Scene& scene);

    enum class InspectorTab { Object, Scene, Player, Events, Sprites };

    SDL_Texture* m_scene_render_target = nullptr;
    int m_scene_render_target_width = 0;
    int m_scene_render_target_height = 0;

    Outliner m_outliner;
    Inspector m_inspector;
    BackgroundPanel m_background_panel;
    PlayerPanel m_player_panel;
    EventsPanel m_events_panel;
    SpriteSheetsPanel m_sprite_sheets_panel;
    Controls m_controls;
    CommandHistoryPanel m_command_history;
    Stats m_stats;
    Options m_options;

    std::unique_ptr<SceneEditor> m_scene_editor;
    SceneType m_scene_editor_type = SceneType::SimpleShooter;
    bool m_has_scene_editor = false;
    const Scene* m_scene_editor_scene = nullptr;

    GameObjectId m_previous_selected_id = k_invalid_game_object_id;
    std::optional<InspectorTab> m_requested_tab;

    std::string m_file_status;
    bool m_file_status_is_error = false;

    bool m_show_view_grid_options = false;
    bool m_show_controls = false;
    bool m_show_stats = false;
    bool m_show_command_history = false;
    bool m_show_imgui_demo = false;
  };
} // namespace prune
