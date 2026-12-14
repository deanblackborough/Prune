#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include <SDL2/SDL.h>

#include "prune/scene/collision.hpp"
#include "prune/scene/platformer/platformer_animation.hpp"
#include "prune/scene/platformer/platformer_behaviour.hpp"
#include "prune/scene/platformer/platformer_concepts.hpp"

namespace prune {

  namespace {

    [[nodiscard]] bool
    is_active_solid_platformer_block(const GameObject& object) noexcept {
      return object.lifecycle.active && object.collision.solid &&
             platformer_concepts::is_platform(object);
    }

    [[nodiscard]] bool
    is_active_platformer_hazard(const GameObject& object) noexcept {
      return object.lifecycle.active && platformer_concepts::is_hazard(object);
    }

    constexpr float k_min_floor_normal_y = 0.7f;

    void resolve_against_rotated_solid(GameObject& player,
                                       const GameObject& solid,
                                       bool& grounded) noexcept {
      const std::optional<collision::Penetration> hit =
          collision::penetration(player, solid);
      if (!hit) {
        return;
      }

      if (hit->normal_y <= -k_min_floor_normal_y) {
        player.transform.y -= hit->depth / -hit->normal_y;
        if (player.runtime.velocity.y > 0.0f) {
          player.runtime.velocity.y = 0.0f;
        }
        grounded = true;
        return;
      }

      if (hit->normal_y >= k_min_floor_normal_y) {
        player.transform.y += hit->depth / hit->normal_y;
        if (player.runtime.velocity.y < 0.0f) {
          player.runtime.velocity.y = 0.0f;
        }
        return;
      }

      const float direction = hit->normal_x < 0.0f ? -1.0f : 1.0f;
      player.transform.x += direction * hit->depth / std::abs(hit->normal_x);
      if (direction * player.runtime.velocity.x < 0.0f) {
        player.runtime.velocity.x = 0.0f;
      }
    }

  } // namespace

  void PlatformerBehaviour::update(WorldState& state, SceneCamera& camera,
                                   PlatformerState& platformer_state, float dt,
                                   const Input& input,
                                   bool keyboard_input_enabled) {
    if (state.paused) {
      return;
    }

    update_player(state, camera, platformer_state, dt, input,
                  keyboard_input_enabled);
  }

  GameObject* PlatformerBehaviour::player_object(
      WorldState& state,
      const PlatformerState& platformer_state) const noexcept {
    GameObject* object = state.objects.get_by_id(platformer_state.player_id);
    if (!object || !platformer_concepts::is_player(*object)) {
      return nullptr;
    }

    return object;
  }

  const GameObject* PlatformerBehaviour::player_object(
      const WorldState& state,
      const PlatformerState& platformer_state) const noexcept {
    const GameObject* object =
        state.objects.get_by_id(platformer_state.player_id);
    if (!object || !platformer_concepts::is_player(*object)) {
      return nullptr;
    }

    return object;
  }

  const GameObject* PlatformerBehaviour::player_start_object(
      const WorldState& state,
      const PlatformerState& platformer_state) const noexcept {
    const GameObject* object =
        state.objects.get_by_id(platformer_state.player_start_id);
    if (!object || !platformer_concepts::is_player_start(*object)) {
      return nullptr;
    }

    return object;
  }

  void PlatformerBehaviour::update_player(WorldState& state,
                                          SceneCamera& camera,
                                          PlatformerState& platformer_state,
                                          float dt, const Input& input,
                                          bool keyboard_input_enabled) const {
    GameObject* player = player_object(state, platformer_state);
    if (!player) {
      return;
    }

    float horizontal = 0.0f;
    bool jump_pressed = false;

    if (keyboard_input_enabled) {
      if (input.is_key_down(SDL_SCANCODE_A)) {
        horizontal -= 1.0f;
      }

      if (input.is_key_down(SDL_SCANCODE_D)) {
        horizontal += 1.0f;
      }

      if (horizontal < 0.0f) {
        player->runtime.facing = Direction::Left;
      } else if (horizontal > 0.0f) {
        player->runtime.facing = Direction::Right;
      }

      // was_key_pressed_for_update (not was_key_pressed): the render loop
      // can run more render frames than fixed-timestep ticks, and this
      // method call is reached only from a fixed-timestep tick. A plain
      // was_key_pressed edge gets cleared every render frame regardless of
      // whether a tick ran, so a press landing on a render-only frame would
      // be silently dropped before any tick ever saw it.
      jump_pressed = input.was_key_pressed_for_update(SDL_SCANCODE_W) ||
                     input.was_key_pressed_for_update(SDL_SCANCODE_SPACE);

      // Only buffer a press made while falling (or resting) toward a
      // landing. A press made while still rising from an earlier jump is
      // not "about to land" — buffering it too would let a jump taken
      // mid-air get remembered and silently replayed on some later,
      // unrelated landing.
      if (jump_pressed && player->runtime.velocity.y >= 0.0f) {
        platformer_state.runtime.jump_buffer_remaining =
            platformer_state.settings.jump_buffer_seconds;
      }
    }

    PlatformerRuntime& runtime = platformer_state.runtime;

    const bool can_jump =
        runtime.player_grounded || runtime.coyote_time_remaining > 0.0f;

    if (((jump_pressed && player->runtime.velocity.y >= 0.0f) ||
         runtime.jump_buffer_remaining > 0.0f) &&
        can_jump) {
      player->runtime.velocity.y = -platformer_state.settings.jump_velocity;
      runtime.player_grounded = false;
      runtime.coyote_time_remaining = 0.0f;
      runtime.jump_buffer_remaining = 0.0f;
      state.events.emit(scene_events::player_jumped);
    } else if (runtime.jump_buffer_remaining > 0.0f) {
      runtime.jump_buffer_remaining =
          std::max(0.0f, runtime.jump_buffer_remaining - dt);
    }

    player->runtime.velocity.x =
        horizontal * platformer_state.settings.move_speed;
    player->runtime.velocity.y = std::min(
        player->runtime.velocity.y + (platformer_state.settings.gravity * dt),
        platformer_state.settings.max_fall_speed);

    bool grounded = false;

    move_player_axis(state, *player, player->runtime.velocity.x * dt, 0.0f,
                     grounded);
    move_player_axis(state, *player, 0.0f, player->runtime.velocity.y * dt,
                     grounded);

    grounded = grounded || is_resting_on_solid(state, *player);
    runtime.player_grounded = grounded;

    if (grounded) {
      runtime.coyote_time_remaining =
          platformer_state.settings.coyote_time_seconds;
    } else if (runtime.coyote_time_remaining > 0.0f) {
      runtime.coyote_time_remaining =
          std::max(0.0f, runtime.coyote_time_remaining - dt);
    }

    if (grounded && player->runtime.velocity.y > 0.0f) {
      player->runtime.velocity.y = 0.0f;
    }

    if (touches_hazard(state, *player) || player->transform.y > 512.0f) {
      state.events.emit(scene_events::player_hit);
      reset_player(state, platformer_state);
    }

    apply_player_appearance(*player, platformer_state);

    if (horizontal != 0.0f || player->runtime.velocity.y != 0.0f) {
      camera.activate_game();
    }
  }

  void PlatformerBehaviour::apply_player_appearance(
      GameObject& player, const PlatformerState& platformer_state) const {
    player.runtime.flip_x = player.runtime.facing == Direction::Left;

    const PlatformerAnimationState animation_state = platformer_animation_state(
        platformer_state.runtime.player_grounded, player.runtime.velocity);
    std::optional<SpriteSheetVisual> chosen = animation_visual(
        animation_slot(platformer_state.settings.animations, animation_state));

    if (player.runtime.sprite_sheet_override == chosen) {
      return;
    }

    player.runtime.sprite_sheet_override = std::move(chosen);
    player.runtime.frame = 0;
    player.runtime.frame_elapsed = 0.0f;
  }

  void PlatformerBehaviour::move_player_axis(WorldState& state,
                                             GameObject& player, float delta_x,
                                             float delta_y,
                                             bool& grounded) const {
    player.transform.x += delta_x;
    player.transform.y += delta_y;

    for (const auto& object : state.objects.objects()) {
      if (object.identity.id == player.identity.id ||
          !is_active_solid_platformer_block(object)) {
        continue;
      }

      if (!collision::are_active_overlapping(player, object)) {
        continue;
      }

      if (collision::is_rotated(object)) {
        resolve_against_rotated_solid(player, object, grounded);
        continue;
      }

      const RectF solid = object.bounds();

      if (delta_x > 0.0f) {
        player.transform.x = solid.x - static_cast<float>(player.size.width);
        player.runtime.velocity.x = 0.0f;
      } else if (delta_x < 0.0f) {
        player.transform.x = solid.x + solid.width;
        player.runtime.velocity.x = 0.0f;
      }

      if (delta_y > 0.0f) {
        player.transform.y = solid.y - static_cast<float>(player.size.height);
        player.runtime.velocity.y = 0.0f;
        grounded = true;
      } else if (delta_y < 0.0f) {
        player.transform.y = solid.y + solid.height;
        player.runtime.velocity.y = 0.0f;
      }
    }
  }

  bool PlatformerBehaviour::is_resting_on_solid(
      const WorldState& state, const GameObject& player) const noexcept {
    GameObject probe = player;
    probe.transform.y += 1.0f;

    for (const auto& object : state.objects.objects()) {
      if (object.identity.id == player.identity.id ||
          !is_active_solid_platformer_block(object)) {
        continue;
      }

      if (collision::are_active_overlapping(probe, object)) {
        return true;
      }
    }

    return false;
  }

  bool
  PlatformerBehaviour::touches_hazard(const WorldState& state,
                                      const GameObject& player) const noexcept {
    for (const auto& object : state.objects.objects()) {
      if (!is_active_platformer_hazard(object)) {
        continue;
      }

      if (collision::are_active_overlapping(player, object)) {
        return true;
      }
    }

    return false;
  }

  void PlatformerBehaviour::reset_player(
      WorldState& state, PlatformerState& platformer_state) const noexcept {
    GameObject* player = player_object(state, platformer_state);
    if (!player) {
      return;
    }

    if (const GameObject* start =
            player_start_object(state, platformer_state)) {
      player->transform.x = start->transform.x;
      player->transform.y = start->transform.y;
    } else {
      player->transform.x = 32.0f;
      player->transform.y = 112.0f;
    }

    player->runtime.velocity = {};
    player->runtime.facing = Direction::Right;
    player->runtime.flip_x = false;
    platformer_state.runtime.player_grounded = false;
    platformer_state.runtime.coyote_time_remaining = 0.0f;
    platformer_state.runtime.jump_buffer_remaining = 0.0f;
  }
} // namespace prune
