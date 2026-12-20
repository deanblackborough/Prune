#pragma once

#include <span>
#include <string>
#include <string_view>

#include <SDL2/SDL.h>
#include <yaml-cpp/yaml.h>

#include "prune/scene/simple_shooter/simple_shooter_behaviour.hpp"
#include "prune/scene/simple_shooter/simple_shooter_state.hpp"
#include "prune/scene/world_scene.hpp"

namespace prune {

  class SimpleShooterScene : public WorldScene {
  public:
    SimpleShooterScene(int window_width, int window_height,
                       GridOptions& grid_options);
    SimpleShooterScene(const SimpleShooterScene&) = delete;
    SimpleShooterScene& operator=(const SimpleShooterScene&) = delete;
    void on_exit() override;

    void new_scene() override;

    [[nodiscard]] std::string_view default_file_path() const noexcept override;
    [[nodiscard]] std::string_view scene_type_id() const noexcept override;
    [[nodiscard]] std::string_view scene_name() const noexcept override {
      return "Simple Shooter";
    }
    [[nodiscard]] std::string_view player_concept_id() const noexcept override;
    [[nodiscard]] std::span<const StateDescriptor>
    state_descriptors() const noexcept override;
    [[nodiscard]] std::span<const EventDescriptor>
    event_descriptors() const noexcept override;
    [[nodiscard]] ObjectConcept
    object_concept_for(const GameObject& object) const override;
    [[nodiscard]] std::span<const SceneCreationAction>
    scene_creation_actions() const noexcept override;
    GameObjectId create_scene_object(std::string_view action_id) override;

    // Exposed for SimpleShooterEditor, which owns the ImGui-facing tools and
    // inspector panels. The scene still owns the data; the editor just binds
    // widgets to it.
    [[nodiscard]] SimpleShooterState& simple_shooter_state() noexcept {
      return m_simple_shooter_state;
    }

  protected:
    void update_runtime(WorldState& world, float dt, const Input& input,
                        bool keyboard_input_enabled) override;
    void restart_runtime() override;
    void save_scene_data(YAML::Node& root) const override;
    [[nodiscard]] bool load_scene_data(const YAML::Node& root,
                                       std::string& error) override;
    void apply_scene_settings_snapshot(const YAML::Node& node) override;
    [[nodiscard]] bool restore_loaded_scene(SceneState& state,
                                            std::string& error) override;
    [[nodiscard]] GameObject* game_camera_target() noexcept override;
    void render_overlay(SDL_Renderer* renderer) override;
    void establish_game_camera() override;

  private:
    void reset_runtime_state();
    void restore_defaults();

    GameObjectId create_wall_at_view_center();

    void draw_player_facing_indicator(SDL_Renderer* renderer) const;

    [[nodiscard]] GameObject* player_object() noexcept;
    [[nodiscard]] const GameObject* player_object() const noexcept;

    SimpleShooterState m_simple_shooter_state;

    SimpleShooterBehaviour m_simple_shooter;
  };
} // namespace prune
