#include "prune/scene/platformer/platformer_serializer.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>

#include "prune/scene/platformer/platformer_animation.hpp"
#include "prune/scene/sprite_sheet.hpp"

namespace prune {

  namespace {

    [[nodiscard]] YAML::Node
    make_animation_slot_node(const PlatformerAnimationSlot& slot) {
      YAML::Node node;
      node["sheet"] = slot.sheet;
      node["sprite"] = slot.sprite;
      node["frames_per_second"] = slot.frames_per_second;
      node["loop"] = slot.loop;
      return node;
    }

    [[nodiscard]] bool read_slot_name(const YAML::Node& node, const char* key,
                                      const std::string& context,
                                      std::string& out, std::string& error) {
      if (!node[key]) {
        out.clear();
        return true;
      }

      out = node[key].as<std::string>();

      if (!is_valid_sheet_name_or_empty(out)) {
        error = context + "." + key + " must be a short single-line name.";
        return false;
      }

      return true;
    }

    [[nodiscard]] bool load_animation_slot(const YAML::Node& animations,
                                           PlatformerAnimationState state,
                                           PlatformerAnimationSlot& out,
                                           std::string& error) {
      const std::string key(platformer_animation_state_name(state));
      const std::string context = "platformer.animations." + key;
      const YAML::Node node = animations[key];

      out = {};

      if (!node) {
        return true;
      }

      if (!node.IsMap()) {
        error = context + " is not a map.";
        return false;
      }

      if (!read_slot_name(node, "sheet", context, out.sheet, error) ||
          !read_slot_name(node, "sprite", context, out.sprite, error)) {
        return false;
      }

      if (node["frames_per_second"]) {
        const float frames_per_second = node["frames_per_second"].as<float>();

        if (!std::isfinite(frames_per_second)) {
          error = context + ".frames_per_second must be a finite number.";
          return false;
        }

        out.frames_per_second =
            std::clamp(frames_per_second, k_min_frames_per_second,
                       k_max_frames_per_second);
      }

      if (node["loop"]) {
        out.loop = node["loop"].as<bool>();
      }

      return true;
    }

    [[nodiscard]] bool load_animations(const YAML::Node& node,
                                       PlatformerAnimations& out,
                                       std::string& error) {
      const YAML::Node animations = node["animations"];

      if (!animations) {
        out = {};
        return true;
      }

      if (!animations.IsMap()) {
        error = "platformer.animations is not a map.";
        return false;
      }

      PlatformerAnimations loaded;

      for (const PlatformerAnimationState state :
           k_platformer_animation_states) {
        if (!load_animation_slot(animations, state,
                                 animation_slot(loaded, state), error)) {
          return false;
        }
      }

      out = std::move(loaded);
      return true;
    }

  } // namespace

  void PlatformerSerializer::save_to_node(const PlatformerState& state,
                                          YAML::Node& root) {
    root["platformer"]["player_id"] = state.player_id;
    root["platformer"]["player_start_id"] = state.player_start_id;

    YAML::Node platformer = root["platformer"];
    save_settings_to_node(state.settings, platformer);
  }

  bool PlatformerSerializer::load_from_node(const YAML::Node& root,
                                            PlatformerState& state,
                                            std::string& error) {
    const YAML::Node platformer = root["platformer"];

    if (!platformer || !platformer.IsMap()) {
      error = "Save file is missing platformer section.";
      return false;
    }

    if (!platformer["player_id"]) {
      error = "platformer.player_id is missing.";
      return false;
    }

    state.player_id = platformer["player_id"].as<GameObjectId>();

    if (platformer["player_start_id"]) {
      state.player_start_id = platformer["player_start_id"].as<GameObjectId>();
    }

    if (!load_settings_from_node(platformer, state.settings, error)) {
      return false;
    }

    return true;
  }

  void PlatformerSerializer::save_settings_to_node(
      const PlatformerSettings& settings, YAML::Node& node) {
    node["move_speed"] = settings.move_speed;
    node["jump_velocity"] = settings.jump_velocity;
    node["gravity"] = settings.gravity;
    node["max_fall_speed"] = settings.max_fall_speed;
    node["coyote_time_seconds"] = settings.coyote_time_seconds;
    node["jump_buffer_seconds"] = settings.jump_buffer_seconds;

    for (const PlatformerAnimationState state : k_platformer_animation_states) {
      node["animations"][std::string(platformer_animation_state_name(state))] =
          make_animation_slot_node(animation_slot(settings.animations, state));
    }
  }

  bool
  PlatformerSerializer::load_settings_from_node(const YAML::Node& node,
                                                PlatformerSettings& settings,
                                                std::string& error) {
    if (!node["move_speed"] || !node["jump_velocity"] || !node["gravity"] ||
        !node["max_fall_speed"]) {
      error = "platformer options are incomplete.";
      return false;
    }

    settings.move_speed = node["move_speed"].as<float>();
    settings.jump_velocity = node["jump_velocity"].as<float>();
    settings.gravity = node["gravity"].as<float>();
    settings.max_fall_speed = node["max_fall_speed"].as<float>();

    if (node["coyote_time_seconds"]) {
      settings.coyote_time_seconds = node["coyote_time_seconds"].as<float>();
    }

    if (node["jump_buffer_seconds"]) {
      settings.jump_buffer_seconds = node["jump_buffer_seconds"].as<float>();
    }

    return load_animations(node, settings.animations, error);
  }

} // namespace prune
