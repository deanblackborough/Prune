#include "prune/scene/world_scene.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "prune/scene/collision.hpp"
#include "prune/scene/event_dispatch.hpp"
#include "prune/scene/object_state.hpp"
#include "prune/scene/reaction_executor.hpp"
#include "prune/scene/scene_event_descriptors.hpp"
#include "prune/scene/scene_serializer.hpp"
#include "prune/scene/sprite_animation.hpp"
#include "prune/scene/sprite_sheet_edit.hpp"
#include "prune/scene/text_factory.hpp"

namespace prune {

  namespace {
    constexpr float k_framing_fill = 0.9f;
    constexpr float k_min_framing_zoom = 0.01f;
    constexpr float k_min_stepped_framing_zoom = 1.0f;
    constexpr float k_max_framing_zoom = 3.0f;
  } // namespace

  WorldScene::WorldScene(GridOptions& grid_options) noexcept
      : m_grid_options(&grid_options) {}

  void WorldScene::update(float dt, const Input& input) {
    if (m_start_pending && !m_state.world.paused) {
      m_start_pending = false;
      m_state.world.events.emit(scene_events::started);
    }

    update_runtime(m_state.world, dt, input, scene_keyboard_input_enabled());

    if (!m_state.world.paused) {
      advance_sprite_animations(m_state.world.objects, m_state.sprite_sheets,
                                dt);
      apply_state_sprites(m_state.world.objects, m_state.event_bindings);
      m_state.editor.recent_events.advance(dt);
    } else {
      advance_preview_one_shots(m_state.world.objects, m_state.sprite_sheets,
                                dt);
    }

    if (!m_state.world.paused || has_preview_effect(m_state.world.effects)) {
      advance_effects(m_state.world.effects, dt);
    }

    if (!m_state.world.paused) {
      log_recent_events();
      run_event_reactions();
    }

    const std::size_t removal_generation =
        m_state.world.objects.removal_generation();
    if (removal_generation != m_last_sanitized_removal_generation) {
      m_state.editor.selection.sanitize(m_state.world.objects);
      m_last_sanitized_removal_generation = removal_generation;
    }

    m_camera.update_game_camera(m_state.editor.viewport, game_camera_target());
  }

  void WorldScene::update_editor(float dt, const Input& input) {
    m_interaction.update(*this, m_state, m_camera, *m_grid_options, dt, input);
    m_camera.update_game_camera(m_state.editor.viewport, game_camera_target());
  }

  void WorldScene::render(SDL_Renderer* renderer) {
    m_renderer.render(renderer, *this, m_state, m_camera, *m_grid_options);
    render_overlay(renderer);
  }

  void WorldScene::on_enter() {
    on_scene_enter();
    m_authored_store.capture(m_state.world.objects);
    enter_stopped_state();
  }

  void WorldScene::capture_authored_baseline(const GameObjectManager& objects) {
    m_authored_store.capture(objects);
  }

  void WorldScene::enter_stopped_state() {
    const std::vector<GameObjectId> selected_ids(
        m_state.editor.selection.selected_ids().begin(),
        m_state.editor.selection.selected_ids().end());

    m_state.world.objects = m_authored_store.objects();
    m_state.editor.selection.select_many(m_state.world.objects, selected_ids);
    m_state.world.events.clear();
    m_state.world.effects = {};
    m_state.world.sounds.clear();
    m_state.editor.recent_events.clear();
    m_state.editor.drag_state = {};

    restart_runtime();
    m_state.world.paused = true;
    m_stopped = true;
    m_start_pending = false;
    m_camera.update_game_camera(m_state.editor.viewport, game_camera_target());
  }

  void WorldScene::reset_runtime() {
    enter_stopped_state();
    play_runtime();
  }

  void WorldScene::pause_runtime() noexcept { m_state.world.paused = true; }

  void WorldScene::play_runtime() noexcept {
    if (m_stopped) {
      m_start_pending = true;
      m_state.world.effects = {};
      clear_preview_one_shots(m_state.world.objects);
    }

    m_state.world.paused = false;
    m_stopped = false;
  }

  bool WorldScene::runtime_paused() const noexcept {
    return m_state.world.paused;
  }

  void WorldScene::stop_runtime() { enter_stopped_state(); }

  bool WorldScene::runtime_stopped() const noexcept { return m_stopped; }

  bool WorldScene::needs_continuous_updates() const noexcept {
    return !m_state.world.paused || has_preview_effect(m_state.world.effects) ||
           has_preview_one_shot(m_state.world.objects);
  }

  bool WorldScene::scene_start_pending() const noexcept {
    return m_start_pending && !m_state.world.paused;
  }

  void WorldScene::preview_reaction(const Reaction& reaction,
                                    std::string_view subject_concept) {
    if (!m_stopped) {
      return;
    }

    const ReactionTargets targets{m_state.world.effects, m_state.world.sounds,
                                  m_state.world.objects};

    if (!reaction_needs_subject(reaction)) {
      apply_reaction(targets, reaction, k_invalid_game_object_id, true);
      return;
    }

    if (subject_concept.empty()) {
      return;
    }

    std::vector<GameObjectId> subjects;

    for (const GameObject& object : m_state.world.objects.objects()) {
      if (object.lifecycle.active &&
          object.semantics.concept_id == subject_concept) {
        subjects.push_back(object.identity.id);
      }
    }

    for (const GameObjectId subject : subjects) {
      apply_reaction(targets, reaction, subject, true);
    }
  }

  void WorldScene::run_event_reactions() {
    const std::vector<DispatchedReaction> reactions = reactions_for_events(
        m_state.world.events.pending(), m_state.event_bindings);

    const ReactionTargets targets{m_state.world.effects, m_state.world.sounds,
                                  m_state.world.objects};

    for (const DispatchedReaction& dispatched : reactions) {
      apply_reaction(targets, dispatched.reaction, dispatched.subject, false);
    }
  }

  void WorldScene::log_recent_events() {
    const std::span<const StateDescriptor> states = state_descriptors();

    for (const SceneEvent& event : m_state.world.events.pending()) {
      const bool known =
          event.kind == SceneEventKind::Event
              ? scene_event_descriptors::find(event_descriptors(), event.id) !=
                    nullptr
              : std::ranges::find(states, event.id, &StateDescriptor::id) !=
                    states.end();

      if (!known) {
        continue;
      }

      const GameObject* subject =
          m_state.world.objects.get_by_id(event.subject);

      m_state.editor.recent_events.record(
          event.id, event.kind,
          subject != nullptr ? std::string_view(subject->identity.name)
                             : std::string_view{});
    }
  }

  bool WorldScene::execute_scene_creation_action(std::string_view action_id) {
    if (!runtime_stopped()) {
      return false;
    }

    for (const SceneCreationAction& action : scene_creation_actions()) {
      if (action.id != action_id) {
        continue;
      }

      const GameObjectId created_id = create_scene_object(action.id);
      if (created_id == k_invalid_game_object_id) {
        return false;
      }

      const GameObject* created = m_state.world.objects.get_by_id(created_id);
      if (!created) {
        return false;
      }

      record_editor_command(make_object_create(*created, action.label));
      return true;
    }

    return false;
  }

  bool WorldScene::save_to_file(std::string_view path, std::string& error) {
    try {
      YAML::Node root;
      root["scene_type"] = std::string(scene_type_id());

      SceneState authored_state = m_state;
      authored_state.world.objects = m_authored_store.objects();
      SceneSerializer::save_to_node(authored_state, root);
      save_scene_data(root);

      std::ofstream output{std::string(path)};

      if (!output.is_open()) {
        error = "Could not open save file for writing.";
        return false;
      }

      output << root;

      if (!output) {
        error = "Failed to write scene data to file.";
        return false;
      }

      m_state.editor.dirty = false;
      return true;
    } catch (const YAML::Exception& ex) {
      error = ex.what();
      return false;
    } catch (const std::exception& ex) {
      error = ex.what();
      return false;
    }
  }

  bool WorldScene::load_from_file(std::string_view path, std::string& error) {
    try {
      const YAML::Node root = YAML::LoadFile(std::string(path));

      if (!root["scene_type"] ||
          root["scene_type"].as<std::string>() != scene_type_id()) {
        error = "Save file is not a " + std::string(scene_name()) + " scene.";
        return false;
      }

      SceneState loaded_state = m_state;
      loaded_state.world.events.clear();

      if (!SceneSerializer::load_from_node(loaded_state, root, error)) {
        return false;
      }

      if (!load_scene_data(root, error)) {
        return false;
      }

      if (!restore_loaded_scene(loaded_state, error)) {
        return false;
      }

      m_state = std::move(loaded_state);
      m_state.world.events.clear();
      m_state.editor.drag_state = {};
      m_state.editor.editor_commands.clear();
      m_state.editor.dirty = false;

      sanitize_loaded_selection();
      m_camera.reset();
      request_camera_framing();

      return true;
    } catch (const YAML::Exception& ex) {
      error = ex.what();
      return false;
    } catch (const std::exception& ex) {
      error = ex.what();
      return false;
    }
  }

  void WorldScene::sanitize_loaded_selection() noexcept {
    if (GameObject* selected =
            m_state.editor.selection.selected_object(m_state.world.objects);
        selected != nullptr && object_is_selectable(*selected)) {
      return;
    }

    for (const auto& object : m_state.world.objects.objects()) {
      if (object_is_selectable(object)) {
        m_state.editor.selection.set_selected_id(m_state.world.objects,
                                                 object.identity.id);
        return;
      }
    }

    m_state.editor.selection.set_selected_id(m_state.world.objects,
                                             k_invalid_game_object_id);
  }

  void WorldScene::set_viewport(const SceneViewport& viewport) noexcept {
    m_state.editor.viewport = viewport;

    if (m_camera_framing_pending && viewport.has_area()) {
      m_camera_framing_pending = false;
      establish_game_camera();
    }
  }

  void WorldScene::frame_editor_camera() noexcept {
    const SceneViewport& viewport = m_state.editor.viewport;
    const std::vector<GameObject>& objects = m_state.world.objects.objects();

    if (!viewport.has_area()) {
      return;
    }

    bool has_world_object = false;
    float min_x = 0.0f;
    float min_y = 0.0f;
    float max_x = 0.0f;
    float max_y = 0.0f;

    for (const GameObject& object : objects) {
      if (object.anchored_to_camera()) {
        continue;
      }

      const RectF bounds = object.bounds();

      if (!has_world_object) {
        min_x = bounds.x;
        min_y = bounds.y;
        max_x = bounds.x + bounds.width;
        max_y = bounds.y + bounds.height;
        has_world_object = true;
        continue;
      }

      min_x = std::min(min_x, bounds.x);
      min_y = std::min(min_y, bounds.y);
      max_x = std::max(max_x, bounds.x + bounds.width);
      max_y = std::max(max_y, bounds.y + bounds.height);
    }

    if (!has_world_object) {
      return;
    }

    const float view_width = static_cast<float>(viewport.width);
    const float view_height = static_cast<float>(viewport.height);
    const float fit =
        std::min(view_width * k_framing_fill / std::max(max_x - min_x, 1.0f),
                 view_height * k_framing_fill / std::max(max_y - min_y, 1.0f));

    float zoom = std::min(fit, k_max_framing_zoom);
    if (zoom >= k_min_stepped_framing_zoom) {
      zoom = std::floor(zoom * 2.0f) / 2.0f;
    }

    Camera& camera = m_camera.editor();
    camera.zoom = std::max(zoom, k_min_framing_zoom);
    camera.x = ((min_x + max_x) * 0.5f) - (view_width / (camera.zoom * 2.0f));
    camera.y = ((min_y + max_y) * 0.5f) - (view_height / (camera.zoom * 2.0f));
  }

  GameObjectManager& WorldScene::get_object_manager() {
    return m_state.world.objects;
  }

  EditorSelection& WorldScene::selection() noexcept {
    return m_state.editor.selection;
  }

  const EditorSelection& WorldScene::selection() const noexcept {
    return m_state.editor.selection;
  }

  std::vector<std::string>
  WorldScene::sprite_sheet_users(std::string_view sheet_name,
                                 std::string_view sprite_name) const {
    std::vector<std::string> users =
        sprite_name.empty()
            ? objects_using_sheet(m_state.world.objects, sheet_name)
            : objects_using_sprite(m_state.world.objects, sheet_name,
                                   sprite_name);

    const auto uses = [&](std::string_view sheet, std::string_view sprite) {
      return sheet == sheet_name &&
             (sprite_name.empty() || sprite == sprite_name);
    };
    const auto plays = [&](const std::vector<Reaction>& reactions) {
      return std::ranges::any_of(reactions, [&](const Reaction& reaction) {
        const auto* animation = std::get_if<PlayAnimation>(&reaction);
        return animation != nullptr &&
               uses(animation->sheet, animation->sprite);
      });
    };

    const std::span<const StateDescriptor> descriptors = state_descriptors();

    for (const StateBinding& binding : m_state.event_bindings.states) {
      const auto described =
          std::ranges::find(descriptors, binding.id, &StateDescriptor::id);
      const std::string_view label = described != descriptors.end()
                                         ? described->label
                                         : std::string_view(binding.id);

      if (uses(binding.sprite.sheet, binding.sprite.sprite)) {
        users.push_back(std::format("the Player {} state", label));
      }

      if (plays(binding.start)) {
        users.push_back(state_hook_title(player_concept_label(), label,
                                         SceneEventKind::StateStart));
      }

      if (plays(binding.stop)) {
        users.push_back(state_hook_title(player_concept_label(), label,
                                         SceneEventKind::StateStop));
      }
    }

    for (const EventBinding& binding : m_state.event_bindings.events) {
      if (!plays(binding.reactions)) {
        continue;
      }

      const EventDescriptor* described =
          scene_event_descriptors::find(event_descriptors(), binding.id);
      users.emplace_back(described != nullptr ? described->label
                                              : std::string_view(binding.id));
    }

    return users;
  }

  void WorldScene::record_editor_command(EditorCommand command) {
    m_authored_store.apply(command, true);

    if (command.makes_dirty) {
      m_state.editor.dirty = true;
    }

    m_state.editor.editor_commands.record(std::move(command));
  }

  const EditorCommandHistory&
  WorldScene::editor_command_history() const noexcept {
    return m_state.editor.editor_commands;
  }

  bool WorldScene::undo_editor_command() {
    if (!runtime_stopped()) {
      return false;
    }

    const EditorCommand* command =
        m_state.editor.editor_commands.undo_command();
    if (!command) {
      return false;
    }

    apply_editor_command(*command, false);
    m_authored_store.apply(*command, false);
    if (command->makes_dirty) {
      m_state.editor.dirty = true;
    }
    return true;
  }

  bool WorldScene::redo_editor_command() {
    if (!runtime_stopped()) {
      return false;
    }

    const EditorCommand* command =
        m_state.editor.editor_commands.redo_command();
    if (!command) {
      return false;
    }

    apply_editor_command(*command, true);
    m_authored_store.apply(*command, true);
    if (command->makes_dirty) {
      m_state.editor.dirty = true;
    }
    return true;
  }

  SceneOptions& WorldScene::get_scene_options() {
    return m_state.editor.scene_options;
  }

  std::span<const SceneEvent>
  WorldScene::pending_scene_events() const noexcept {
    return m_state.world.events.pending();
  }

  std::span<const std::string>
  WorldScene::pending_sound_requests() const noexcept {
    return m_state.world.sounds.pending();
  }

  void WorldScene::clear_sound_requests() noexcept {
    m_state.world.sounds.clear();
  }

  void WorldScene::clear_scene_events() noexcept {
    m_state.world.events.clear();
  }

  EditorTool WorldScene::current_editor_tool() const noexcept {
    return m_state.editor.editor_tool;
  }

  void WorldScene::set_current_editor_tool(EditorTool tool) noexcept {
    m_state.editor.editor_tool = tool;
  }

  WorldSceneContext WorldScene::world_scene_context() noexcept {
    return WorldSceneContext{
        m_grid_options,          &m_camera,
        &m_state.background,     &m_state.sprite_sheets,
        &m_state.event_bindings, &m_state.editor.recent_events};
  }

  ConstWorldSceneContext WorldScene::world_scene_context() const noexcept {
    return ConstWorldSceneContext{
        m_grid_options,          &m_camera,
        &m_state.background,     &m_state.sprite_sheets,
        &m_state.event_bindings, &m_state.editor.recent_events};
  }

  namespace {
    struct WorldSceneCommandOps {
      GameObjectManager& objects;
      EditorSelection& selection;

      void restore_one(const GameObject& object) {
        restore_object_in_id_order(objects, object);
        selection.select(objects, object.identity.id);
      }

      void remove_one(GameObjectId id) {
        remove_object_and_update_selection(objects, selection, id);
      }

      void restore_many(std::span<const GameObject> batch) {
        restore_objects_in_id_order(objects, batch);

        std::vector<GameObjectId> restored_ids;
        restored_ids.reserve(batch.size());
        for (const GameObject& object : batch) {
          restored_ids.push_back(object.identity.id);
        }

        selection.select_many(objects, restored_ids);
      }

      void after_objects_removed() { selection.clear_selection(); }
    };
  } // namespace

  void WorldScene::apply_editor_command(const EditorCommand& command,
                                        bool use_after_state) {
    if (const auto* viewport = std::get_if<ViewportChange>(&command.payload)) {
      m_camera.editor() = use_after_state ? viewport->after : viewport->before;
      m_camera.activate_editor();
      return;
    }

    if (const auto* settings =
            std::get_if<SceneSettingsChange>(&command.payload)) {
      apply_scene_settings_snapshot(use_after_state ? settings->after
                                                    : settings->before);
      return;
    }

    if (const auto* background =
            std::get_if<BackgroundChange>(&command.payload)) {
      m_state.background =
          use_after_state ? background->after : background->before;
      return;
    }

    if (const auto* sheets =
            std::get_if<SpriteSheetsChange>(&command.payload)) {
      m_state.sprite_sheets = use_after_state ? sheets->after : sheets->before;
      return;
    }

    if (const auto* bindings =
            std::get_if<EventBindingsChange>(&command.payload)) {
      m_state.event_bindings =
          use_after_state ? bindings->after : bindings->before;
      return;
    }

    WorldSceneCommandOps ops{m_state.world.objects, m_state.editor.selection};
    apply_object_payload(command, use_after_state, ops);
  }

  bool WorldScene::scene_keyboard_input_enabled() const noexcept {
    return m_state.editor.viewport.keyboard_input_enabled &&
           m_state.editor.viewport.has_area();
  }

  bool WorldScene::scene_mouse_input_enabled() const noexcept {
    return m_state.editor.viewport.hovered &&
           m_state.editor.viewport.has_area();
  }

  Transform WorldScene::view_center_spawn_position(int width,
                                                   int height) const {
    const Camera& camera = m_camera.active();

    const float view_center_x =
        camera.x +
        (static_cast<float>(m_state.editor.viewport.width) / camera.zoom) *
            0.5f;
    const float view_center_y =
        camera.y +
        (static_cast<float>(m_state.editor.viewport.height) / camera.zoom) *
            0.5f;

    Transform transform{};
    transform.x = view_center_x - (static_cast<float>(width) * 0.5f);
    transform.y = view_center_y - (static_cast<float>(height) * 0.5f);

    if (!m_grid_options->snap_to_grid || m_grid_options->grid_size <= 0) {
      return transform;
    }

    const float grid = static_cast<float>(m_grid_options->grid_size);
    transform.x = std::floor(transform.x / grid) * grid;
    transform.y = std::floor(transform.y / grid) * grid;
    return transform;
  }

  Transform WorldScene::first_free_view_center_spawn_position(
      const GameObject& object) const {
    const int grid_size = m_grid_options->grid_size > 0
                              ? m_grid_options->grid_size
                              : object.size.width;

    const Transform base =
        view_center_spawn_position(object.size.width, object.size.height);

    constexpr int max_radius = 20;

    for (int radius = 0; radius <= max_radius; ++radius) {
      for (int y = -radius; y <= radius; ++y) {
        for (int x = -radius; x <= radius; ++x) {
          if (std::abs(x) != radius && std::abs(y) != radius) {
            continue;
          }

          GameObject candidate = object;
          candidate.transform.x = base.x + static_cast<float>(x * grid_size);
          candidate.transform.y = base.y + static_cast<float>(y * grid_size);

          if (is_space_free(candidate)) {
            return candidate.transform;
          }
        }
      }
    }

    return base;
  }

  bool WorldScene::is_space_free(const GameObject& candidate) const noexcept {
    for (const auto& object : m_state.world.objects.objects()) {
      if (!object.lifecycle.active) {
        continue;
      }

      if (!object.behaviour.persistent || object.anchored_to_camera()) {
        continue;
      }

      if (collision::is_overlapping(candidate, object)) {
        return false;
      }
    }

    return true;
  }

  GameObjectId WorldScene::add_text_at_view_center() {
    GameObject text = text_factory::create_text();
    text.transform = first_free_view_center_spawn_position(text);

    const GameObjectId id = m_state.world.objects.create_object(text);
    if (GameObject* created = m_state.world.objects.get_by_id(id)) {
      created->identity.name = "Text " + std::to_string(id);
    }

    m_state.editor.selection.select(m_state.world.objects, id);
    return id;
  }
} // namespace prune
