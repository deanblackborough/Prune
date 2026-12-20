#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <SDL2/SDL.h>

#include "prune/core/input.hpp"
#include "prune/editor/editor_command.hpp"
#include "prune/editor/editor_tool.hpp"
#include "prune/scene/event_bindings.hpp"
#include "prune/scene/event_descriptors.hpp"
#include "prune/scene/game_object_manager.hpp"
#include "prune/scene/object_concept.hpp"
#include "prune/scene/reactions.hpp"
#include "prune/scene/recent_events.hpp"
#include "prune/scene/scene_camera.hpp"
#include "prune/scene/scene_event.hpp"
#include "prune/scene/scene_state.hpp"

namespace prune {

  struct WorldSceneContext {
    GridOptions* grid_options = nullptr;
    SceneCamera* camera = nullptr;
    SceneBackground* background = nullptr;
    SpriteSheetLibrary* sprite_sheets = nullptr;
    EventBindingLibrary* event_bindings = nullptr;
    const RecentEvents* recent_events = nullptr;

    [[nodiscard]] bool available() const noexcept {
      return grid_options != nullptr && camera != nullptr;
    }
  };

  struct ConstWorldSceneContext {
    const GridOptions* grid_options = nullptr;
    const SceneCamera* camera = nullptr;
    const SceneBackground* background = nullptr;
    const SpriteSheetLibrary* sprite_sheets = nullptr;
    const EventBindingLibrary* event_bindings = nullptr;
    const RecentEvents* recent_events = nullptr;

    [[nodiscard]] bool available() const noexcept {
      return grid_options != nullptr && camera != nullptr;
    }
  };

  struct SceneCreationAction {
    std::string_view id;
    std::string_view label;
  };

  class Scene {
  public:
    virtual ~Scene() = default;

    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    // Called when an already-created scene becomes active. Must not create or
    // restore default content.
    virtual void on_enter() = 0;

    // Creates the default authored content for a new scene. Must not be called
    // after loading a scene from disk.
    virtual void new_scene() = 0;

    virtual void on_exit() = 0;
    virtual void update(float dt, const Input& input) = 0;
    virtual void update_editor(float, const Input&) {}
    virtual void render(SDL_Renderer* renderer) = 0;

    // Restores runtime state and leaves execution playing, including when reset
    // while paused.
    virtual void reset_runtime() = 0;
    virtual void pause_runtime() noexcept = 0;
    virtual void play_runtime() noexcept = 0;
    [[nodiscard]] virtual bool runtime_paused() const noexcept = 0;

    // Rebuilds runtime state from the authored baseline and holds it paused,
    // entering the editable state. A freshly created or loaded scene starts
    // here.
    virtual void stop_runtime() = 0;
    [[nodiscard]] virtual bool runtime_stopped() const noexcept = 0;

    [[nodiscard]] virtual bool save_to_file(std::string_view path,
                                            std::string& error) = 0;
    [[nodiscard]] virtual bool load_from_file(std::string_view path,
                                              std::string& error) = 0;
    [[nodiscard]] virtual bool is_dirty() const noexcept = 0;
    [[nodiscard]] virtual std::string_view
    default_file_path() const noexcept = 0;
    [[nodiscard]] virtual std::string_view scene_type_id() const noexcept = 0;

    virtual void set_viewport(const SceneViewport& viewport) noexcept = 0;
    [[nodiscard]] virtual const SceneViewport&
    get_viewport() const noexcept = 0;
    [[nodiscard]] virtual int get_viewport_width() const noexcept = 0;
    [[nodiscard]] virtual int get_viewport_height() const noexcept = 0;

    [[nodiscard]] virtual std::string_view scene_name() const noexcept = 0;

    [[nodiscard]] virtual bool
    object_is_selectable(const GameObject& object) const {
      return object.editor.selectable && object_concept_for(object).selectable;
    }

    [[nodiscard]] virtual bool
    object_is_editable(const GameObject& object) const {
      const ObjectConcept concept_for = object_concept_for(object);

      return runtime_stopped() && object.editor.selectable &&
             concept_for.editable && !concept_for.runtime_only &&
             object.identity.type != GameObjectType::Runtime;
    }

    [[nodiscard]] virtual bool
    object_is_movable(const GameObject& object) const {
      return object_is_selectable(object) && object_is_editable(object) &&
             object.editor.movable;
    }

    [[nodiscard]] virtual bool
    object_is_scalable(const GameObject& object) const {
      return object_is_selectable(object) && object_is_editable(object);
    }

    [[nodiscard]] virtual bool
    object_is_rotatable(const GameObject& object) const {
      return object_is_selectable(object) && object_is_editable(object);
    }

    [[nodiscard]] virtual ObjectConcept
    object_concept_for(const GameObject& object) const {
      return object_concepts::fallback_for(object);
    }

    [[nodiscard]] virtual std::string
    object_role_label(const GameObject& object) const {
      return std::string(object_concept_for(object).label);
    }

    [[nodiscard]] virtual std::span<const SceneCreationAction>
    scene_creation_actions() const noexcept {
      return {};
    }

    virtual GameObjectId create_scene_object(std::string_view) {
      return k_invalid_game_object_id;
    }

    virtual bool execute_scene_creation_action(std::string_view) {
      return false;
    }

    [[nodiscard]] virtual std::string_view player_concept_id() const noexcept {
      return {};
    }

    [[nodiscard]] virtual std::span<const StateDescriptor>
    state_descriptors() const noexcept {
      return {};
    }

    [[nodiscard]] virtual std::span<const EventDescriptor>
    event_descriptors() const noexcept {
      return {};
    }

    [[nodiscard]] virtual std::string_view
    player_concept_label() const noexcept {
      return "Player";
    }

    [[nodiscard]] virtual bool needs_continuous_updates() const noexcept {
      return true;
    }

    [[nodiscard]] virtual bool scene_start_pending() const noexcept {
      return false;
    }

    virtual void preview_reaction(const Reaction&,
                                  std::string_view /*subject_concept*/) {}

    virtual GameObjectManager& get_object_manager() = 0;
    [[nodiscard]] virtual EditorSelection& selection() noexcept = 0;
    [[nodiscard]] virtual const EditorSelection& selection() const noexcept = 0;
    virtual void record_editor_command(EditorCommand command) = 0;
    [[nodiscard]] virtual const EditorCommandHistory&
    editor_command_history() const noexcept = 0;
    virtual bool undo_editor_command() = 0;
    virtual bool redo_editor_command() = 0;

    virtual SceneOptions& get_scene_options() = 0;

    [[nodiscard]] virtual std::span<const SceneEvent>
    pending_scene_events() const noexcept = 0;
    virtual void clear_scene_events() noexcept = 0;

    [[nodiscard]] virtual std::span<const std::string>
    pending_sound_requests() const noexcept {
      return {};
    }

    virtual void clear_sound_requests() noexcept {}

    [[nodiscard]] virtual EditorTool current_editor_tool() const noexcept {
      return EditorTool::Select;
    }
    virtual void set_current_editor_tool(EditorTool) noexcept {}

    [[nodiscard]] virtual std::vector<std::string>
    sprite_sheet_users(std::string_view /*sheet_name*/,
                       std::string_view /*sprite_name*/) const {
      return {};
    }

    [[nodiscard]] virtual WorldSceneContext world_scene_context() noexcept {
      return {};
    }
    [[nodiscard]] virtual ConstWorldSceneContext
    world_scene_context() const noexcept {
      return {};
    }

  protected:
    Scene() = default;
  };
} // namespace prune
