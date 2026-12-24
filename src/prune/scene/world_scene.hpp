#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <SDL2/SDL.h>
#include <yaml-cpp/yaml.h>

#include "prune/core/input.hpp"
#include "prune/editor/editor_command.hpp"
#include "prune/scene/authored_store.hpp"
#include "prune/scene/game_object.hpp"
#include "prune/scene/scene.hpp"
#include "prune/scene/scene_camera.hpp"
#include "prune/scene/scene_interaction.hpp"
#include "prune/scene/scene_renderer.hpp"
#include "prune/scene/scene_state.hpp"

namespace prune {

  class WorldScene : public Scene {
  public:
    void on_enter() final;

    void update(float dt, const Input& input) final;
    void update_editor(float dt, const Input& input) final;
    void render(SDL_Renderer* renderer) final;

    void reset_runtime() final;
    void pause_runtime() noexcept final;
    void play_runtime() noexcept final;
    [[nodiscard]] bool runtime_paused() const noexcept final;
    void stop_runtime() final;
    [[nodiscard]] bool runtime_stopped() const noexcept final;
    [[nodiscard]] bool needs_continuous_updates() const noexcept final;
    [[nodiscard]] bool scene_start_pending() const noexcept final;
    void preview_reaction(const Reaction& reaction,
                          std::string_view subject_concept) final;

    [[nodiscard]] bool save_to_file(std::string_view path,
                                    std::string& error) final;
    [[nodiscard]] bool load_from_file(std::string_view path,
                                      std::string& error) final;
    [[nodiscard]] bool is_dirty() const noexcept final {
      return m_state.editor.dirty;
    }

    void set_viewport(const SceneViewport& viewport) noexcept final;
    [[nodiscard]] const SceneViewport& get_viewport() const noexcept final {
      return m_state.editor.viewport;
    }
    [[nodiscard]] int get_viewport_width() const noexcept final {
      return m_state.editor.viewport.width;
    }
    [[nodiscard]] int get_viewport_height() const noexcept final {
      return m_state.editor.viewport.height;
    }

    GameObjectManager& get_object_manager() final;
    [[nodiscard]] EditorSelection& selection() noexcept final;
    [[nodiscard]] const EditorSelection& selection() const noexcept final;
    void record_editor_command(EditorCommand command) final;
    [[nodiscard]] const EditorCommandHistory&
    editor_command_history() const noexcept final;
    bool undo_editor_command() final;
    bool redo_editor_command() final;
    SceneOptions& get_scene_options() final;
    [[nodiscard]] std::span<const SceneEvent>
    pending_scene_events() const noexcept final;
    void clear_scene_events() noexcept final;
    [[nodiscard]] std::span<const std::string>
    pending_sound_requests() const noexcept final;
    void clear_sound_requests() noexcept final;
    [[nodiscard]] EditorTool current_editor_tool() const noexcept final;
    void set_current_editor_tool(EditorTool tool) noexcept final;
    bool execute_scene_creation_action(std::string_view action_id) final;

    [[nodiscard]] std::vector<std::string>
    sprite_sheet_users(std::string_view sheet_name,
                       std::string_view sprite_name) const override;

    [[nodiscard]] WorldSceneContext world_scene_context() noexcept final;
    [[nodiscard]] ConstWorldSceneContext
    world_scene_context() const noexcept final;

  protected:
    explicit WorldScene(GridOptions& grid_options) noexcept;

    [[nodiscard]] bool scene_keyboard_input_enabled() const noexcept;
    [[nodiscard]] bool scene_mouse_input_enabled() const noexcept;

    [[nodiscard]] Transform view_center_spawn_position(int width,
                                                       int height) const;
    [[nodiscard]] Transform
    first_free_view_center_spawn_position(const GameObject& object) const;
    [[nodiscard]] bool
    is_space_free(const GameObject& candidate) const noexcept;
    [[nodiscard]] GameObjectId add_text_at_view_center();

    virtual void on_scene_enter() {}
    virtual void update_runtime(WorldState& world, float dt, const Input& input,
                                bool keyboard_input_enabled) = 0;
    virtual void restart_runtime() = 0;
    virtual void save_scene_data(YAML::Node& root) const = 0;
    [[nodiscard]] virtual bool load_scene_data(const YAML::Node& root,
                                               std::string& error) = 0;

    // Loads a scene-settings snapshot (one produced by the scene's own
    // serializer) back into the authored settings struct. Used by
    // SceneSettingsChange apply/undo; never touches objects or runtime state.
    virtual void apply_scene_settings_snapshot(const YAML::Node& node) = 0;

    [[nodiscard]] virtual bool restore_loaded_scene(SceneState& state,
                                                    std::string& error) = 0;

    void capture_authored_baseline(const GameObjectManager& objects);

    [[nodiscard]] virtual GameObject* game_camera_target() noexcept {
      return nullptr;
    }
    virtual void render_overlay(SDL_Renderer*) {}
    virtual void establish_game_camera() {}
    void request_camera_framing() noexcept { m_camera_framing_pending = true; }
    void frame_editor_camera() noexcept;

    SceneState m_state;
    GridOptions* const m_grid_options;
    SceneCamera m_camera;

  private:
    void sanitize_loaded_selection() noexcept;
    void enter_stopped_state();
    void run_event_reactions();
    void log_recent_events();
    void apply_editor_command(const EditorCommand& command,
                              bool use_after_state);

    SceneRenderer m_renderer;
    SceneInteraction m_interaction;
    AuthoredStore m_authored_store;
    bool m_stopped = true;
    bool m_start_pending = false;
    bool m_camera_framing_pending = false;
    std::size_t m_last_sanitized_removal_generation = 0;
  };
} // namespace prune
