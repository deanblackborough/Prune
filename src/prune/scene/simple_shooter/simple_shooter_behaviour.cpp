#include <cmath>

#include <SDL2/SDL.h>

#include "prune/scene/collision.hpp"
#include "prune/scene/object_state.hpp"
#include "prune/scene/simple_shooter/simple_shooter_behaviour.hpp"
#include "prune/scene/simple_shooter/simple_shooter_concepts.hpp"
#include "prune/scene/simple_shooter/simple_shooter_events.hpp"
#include "prune/scene/simple_shooter/simple_shooter_factory.hpp"
#include "prune/scene/simple_shooter/simple_shooter_ids.hpp"
#include "prune/scene/simple_shooter/simple_shooter_states.hpp"

namespace prune {

  void SimpleShooterBehaviour::update(WorldState& state, SceneCamera& camera,
                                      SimpleShooterState& shooter_state,
                                      float dt, const Input& input,
                                      bool keyboard_input_enabled) {
    if (state.paused) {
      return;
    }

    if (shooter_state.runtime.fire_cooldown_remaining > 0.0f) {
      shooter_state.runtime.fire_cooldown_remaining -= dt;
    }

    update_player(state, camera, shooter_state, dt, input,
                  keyboard_input_enabled);
    handle_player_shooting(state, shooter_state, input, keyboard_input_enabled);
    update_enemies(state, shooter_state, dt);
    update_projectiles(state, dt);
    handle_projectile_wall_collisions(state);
    handle_projectile_enemy_collisions(state);
    cleanup_runtime_objects(state);
    ensure_enemy_count(state, shooter_state);
  }

  void SimpleShooterBehaviour::reset(WorldState& state,
                                     SimpleShooterState& shooter_state) {
    shooter_state.runtime.fire_cooldown_remaining = 0.0f;

    for (auto& object : state.objects.objects()) {
      if (simple_shooter_concepts::is_projectile(object)) {
        object.lifecycle.active = false;
      }
    }

    cleanup_runtime_objects(state);

    if (!enemy_spawn_object(state, shooter_state)) {
      shooter_state.enemy_spawn_id = state.objects.create_object(
          simple_shooter_factory::create_enemy_spawn());
    }

    GameObject* enemy = enemy_object(state, shooter_state);
    if (!enemy) {
      shooter_state.enemy_id =
          state.objects.create_object(simple_shooter_factory::create_enemy());
      enemy = enemy_object(state, shooter_state);
    }

    if (enemy) {
      respawn_enemy(state, shooter_state, *enemy);
    }
  }

  int SimpleShooterBehaviour::projectile_count(
      const WorldState& state) const noexcept {
    int count = 0;

    for (const auto& object : state.objects.objects()) {
      if (simple_shooter_concepts::is_projectile(object) &&
          object.lifecycle.active) {
        ++count;
      }
    }

    return count;
  }

  int SimpleShooterBehaviour::enemy_count(
      const WorldState& state) const noexcept {
    int count = 0;

    for (const auto& object : state.objects.objects()) {
      if (simple_shooter_concepts::is_enemy(object) &&
          object.lifecycle.active) {
        ++count;
      }
    }

    return count;
  }

  GameObject* SimpleShooterBehaviour::enemy_object(
      WorldState& state,
      const SimpleShooterState& shooter_state) const noexcept {
    return state.objects.get_by_id(shooter_state.enemy_id);
  }

  const GameObject* SimpleShooterBehaviour::enemy_object(
      const WorldState& state,
      const SimpleShooterState& shooter_state) const noexcept {
    return state.objects.get_by_id(shooter_state.enemy_id);
  }

  GameObject* SimpleShooterBehaviour::enemy_spawn_object(
      WorldState& state,
      const SimpleShooterState& shooter_state) const noexcept {
    return state.objects.get_by_id(shooter_state.enemy_spawn_id);
  }

  const GameObject* SimpleShooterBehaviour::enemy_spawn_object(
      const WorldState& state,
      const SimpleShooterState& shooter_state) const noexcept {
    return state.objects.get_by_id(shooter_state.enemy_spawn_id);
  }

  GameObject* SimpleShooterBehaviour::player_object(
      WorldState& state,
      const SimpleShooterState& shooter_state) const noexcept {
    return state.objects.get_by_id(shooter_state.player_id);
  }

  const GameObject* SimpleShooterBehaviour::player_object(
      const WorldState& state,
      const SimpleShooterState& shooter_state) const noexcept {
    return state.objects.get_by_id(shooter_state.player_id);
  }

  void SimpleShooterBehaviour::update_player(WorldState& state,
                                             SceneCamera& camera,
                                             SimpleShooterState& shooter_state,
                                             float dt, const Input& input,
                                             bool keyboard_input_enabled) {
    GameObject* player = player_object(state, shooter_state);
    if (!player) {
      return;
    }

    if (!keyboard_input_enabled) {
      player->runtime.velocity = {};
      report_state(
          *player,
          simple_shooter_states::player_state(player->runtime.velocity),
          state.events);
      return;
    }

    player->runtime.velocity =
        shooter_state.player_controller.movement_velocity(
            input, shooter_state.settings.player_speed);
    report_state(*player,
                 simple_shooter_states::player_state(player->runtime.velocity),
                 state.events);

    const bool is_moving = player->runtime.velocity.x != 0.0f ||
                           player->runtime.velocity.y != 0.0f;

    if (is_moving) {
      camera.activate_game();
      update_player_facing(*player);
    }

    move_object(state, *player, player->runtime.velocity.x * dt,
                player->runtime.velocity.y * dt, true);
  }

  void SimpleShooterBehaviour::move_object(WorldState& state,
                                           GameObject& object, float delta_x,
                                           float delta_y,
                                           bool resolve_wall_collisions) {
    object.transform.x += delta_x;
    object.transform.y += delta_y;

    if (resolve_wall_collisions) {
      collision::resolve_against_solids(object, state.objects);
    }
  }

  void SimpleShooterBehaviour::update_player_facing(
      GameObject& player) const noexcept {
    if (std::abs(player.runtime.velocity.x) >
        std::abs(player.runtime.velocity.y)) {
      player.runtime.facing =
          player.runtime.velocity.x < 0.0f ? Direction::Left : Direction::Right;
      return;
    }

    if (player.runtime.velocity.y != 0.0f) {
      player.runtime.facing =
          player.runtime.velocity.y < 0.0f ? Direction::Up : Direction::Down;
    }
  }

  void SimpleShooterBehaviour::handle_player_shooting(
      WorldState& state, SimpleShooterState& shooter_state, const Input& input,
      bool keyboard_input_enabled) {
    if (!keyboard_input_enabled) {
      return;
    }

    if (shooter_state.runtime.fire_cooldown_remaining > 0.0f ||
        !input.is_key_down(SDL_SCANCODE_SPACE)) {
      return;
    }

    const GameObject* player = player_object(state, shooter_state);
    if (!player) {
      return;
    }

    state.objects.create_object(
        simple_shooter_factory::create_projectile_from_player(
            *player, shooter_state.settings.projectile_speed,
            shooter_state.settings.projectile_lifetime));

    state.events.emit(simple_shooter_events::player_fired,
                      shooter_state.player_id);
    shooter_state.runtime.fire_cooldown_remaining =
        shooter_state.settings.fire_cooldown;
  }

  void SimpleShooterBehaviour::update_enemies(
      WorldState& state, const SimpleShooterState& shooter_state, float dt) {
    const GameObject* player = player_object(state, shooter_state);
    if (!player) {
      return;
    }

    for (auto& enemy : state.objects.objects()) {
      if (!simple_shooter_concepts::is_enemy(enemy) ||
          !enemy.lifecycle.active) {
        continue;
      }

      const float enemy_center_x =
          enemy.transform.x + (static_cast<float>(enemy.size.width) * 0.5f);
      const float enemy_center_y =
          enemy.transform.y + (static_cast<float>(enemy.size.height) * 0.5f);
      const float player_center_x =
          player->transform.x + (static_cast<float>(player->size.width) * 0.5f);
      const float player_center_y =
          player->transform.y +
          (static_cast<float>(player->size.height) * 0.5f);

      float direction_x = player_center_x - enemy_center_x;
      float direction_y = player_center_y - enemy_center_y;
      const float length =
          std::sqrt((direction_x * direction_x) + (direction_y * direction_y));

      if (length <= 0.001f) {
        enemy.runtime.velocity = {};
        continue;
      }

      direction_x /= length;
      direction_y /= length;

      enemy.runtime.velocity.x =
          direction_x * shooter_state.settings.enemy_speed;
      enemy.runtime.velocity.y =
          direction_y * shooter_state.settings.enemy_speed;

      move_object(state, enemy, enemy.runtime.velocity.x * dt,
                  enemy.runtime.velocity.y * dt, true);
    }
  }

  void SimpleShooterBehaviour::update_projectiles(WorldState& state, float dt) {
    for (auto& object : state.objects.objects()) {
      if (!simple_shooter_concepts::is_projectile(object) ||
          !object.lifecycle.active) {
        continue;
      }

      object.transform.x += object.runtime.velocity.x * dt;
      object.transform.y += object.runtime.velocity.y * dt;
      object.runtime.lifetime_remaining -= dt;

      if (object.runtime.lifetime_remaining <= 0.0f) {
        object.lifecycle.active = false;
      }
    }
  }

  void
  SimpleShooterBehaviour::handle_projectile_wall_collisions(WorldState& state) {
    for (auto& projectile : state.objects.objects()) {
      if (!simple_shooter_concepts::is_projectile(projectile) ||
          !projectile.lifecycle.active) {
        continue;
      }

      for (const auto& wall : state.objects.objects()) {
        if (!simple_shooter_concepts::is_wall(wall) || !wall.lifecycle.active ||
            !wall.collision.solid) {
          continue;
        }

        if (collision::are_active_overlapping(projectile, wall)) {
          projectile.lifecycle.active = false;
          break;
        }
      }
    }
  }

  void SimpleShooterBehaviour::handle_projectile_enemy_collisions(
      WorldState& state) {
    for (auto& projectile : state.objects.objects()) {
      if (!simple_shooter_concepts::is_projectile(projectile) ||
          !projectile.lifecycle.active) {
        continue;
      }

      for (auto& enemy : state.objects.objects()) {
        if (!simple_shooter_concepts::is_enemy(enemy) ||
            !enemy.lifecycle.active) {
          continue;
        }

        if (!collision::are_active_overlapping(projectile, enemy)) {
          continue;
        }

        projectile.lifecycle.active = false;
        enemy.lifecycle.active = false;
        enemy.render.visible = false;
        enemy.runtime.velocity = {};
        state.events.emit(simple_shooter_events::enemy_destroyed);
        break;
      }
    }
  }

  void SimpleShooterBehaviour::ensure_enemy_count(
      WorldState& state, const SimpleShooterState& shooter_state) {
    const int target_enemy_count = shooter_state.settings.max_live_enemies;
    int live_enemy_count = 0;

    for (auto& object : state.objects.objects()) {
      if (!simple_shooter_concepts::is_enemy(object) ||
          !object.lifecycle.active) {
        continue;
      }

      if (live_enemy_count >= target_enemy_count) {
        object.lifecycle.active = false;
        object.render.visible = false;
        object.runtime.velocity = {};
        continue;
      }

      ++live_enemy_count;
    }

    if (target_enemy_count <= 0) {
      return;
    }

    while (enemy_count(state) < target_enemy_count) {
      GameObject* inactive_enemy = nullptr;

      for (auto& object : state.objects.objects()) {
        if (simple_shooter_concepts::is_enemy(object) &&
            !object.lifecycle.active) {
          inactive_enemy = &object;
          break;
        }
      }

      if (inactive_enemy) {
        respawn_enemy(state, shooter_state, *inactive_enemy);
        continue;
      }

      create_runtime_enemy(state, shooter_state);
    }
  }

  void SimpleShooterBehaviour::create_runtime_enemy(
      WorldState& state, const SimpleShooterState& shooter_state) {
    GameObject enemy = simple_shooter_factory::create_enemy();
    enemy.identity.name =
        state.objects.make_unique_name("Enemy", k_invalid_game_object_id);
    enemy.identity.type = GameObjectType::Runtime;
    enemy.behaviour.persistent = false;
    enemy.editor.selectable = false;
    enemy.editor.renameable = false;
    enemy.editor.movable = false;
    enemy.editor.deletable = false;
    enemy.editor.cloneable = false;

    respawn_enemy(state, shooter_state, enemy);
    state.objects.create_object(enemy);
  }

  void
  SimpleShooterBehaviour::respawn_enemy(WorldState& state,
                                        const SimpleShooterState& shooter_state,
                                        GameObject& enemy) const noexcept {
    const GameObject* spawn = enemy_spawn_object(state, shooter_state);

    if (spawn) {
      enemy.transform.x = spawn->transform.x;
      enemy.transform.y = spawn->transform.y;
    } else {
      enemy.transform.x = 256.0f;
      enemy.transform.y = 128.0f;
    }

    enemy.runtime.velocity = {};
    enemy.lifecycle.active = true;
    enemy.render.visible = true;
  }

  void SimpleShooterBehaviour::cleanup_runtime_objects(WorldState& state) {
    state.objects.remove_inactive_runtime_objects(
        simple_shooter_ids::projectile_behaviour);
    state.objects.remove_inactive_runtime_objects(
        simple_shooter_ids::enemy_behaviour);
  }
} // namespace prune
