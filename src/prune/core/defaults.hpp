#pragma once

#include <cstddef>
#include <string_view>

namespace prune {

  constexpr int k_default_object_size = 16;

  constexpr int k_min_object_size = 1;
  constexpr int k_max_object_size = 512;
  constexpr int k_max_text_box_size = 1024;

  constexpr int k_min_text_size = 4;
  constexpr int k_max_text_size = 128;
  constexpr int k_default_text_size = 16;
  constexpr std::size_t k_max_text_length = 512;

  constexpr std::string_view k_default_text = "Text";
  constexpr std::string_view k_default_font_key = "game";

  constexpr std::size_t k_max_sprite_sheets = 32;
  constexpr std::size_t k_max_sprites_per_sheet = 256;
  constexpr std::size_t k_max_sheet_name_length = 32;
  constexpr std::size_t k_max_sheet_image_name_length = 64;
  constexpr int k_max_sheet_pixels = 4096;
  constexpr int k_max_sheet_cells = 256;
  constexpr int k_max_sheet_gap = 64;
  constexpr std::string_view k_sprite_sheet_image_folder =
      "assets/sprite-sheets/";
  constexpr float k_default_frames_per_second = 8.0f;
  constexpr float k_min_frames_per_second = 0.1f;
  constexpr float k_max_frames_per_second = 60.0f;

  constexpr std::size_t k_max_event_id_length = 96;
  constexpr std::size_t k_max_state_bindings = 64;
  constexpr std::size_t k_max_event_bindings = 64;
  constexpr std::size_t k_max_reactions_per_list = 8;
  constexpr std::size_t k_recent_event_limit = 8;

  constexpr int k_idle_frame_interval_ms = 100;
  constexpr double k_idle_grace_seconds = 1.0;
  constexpr std::size_t k_max_sound_name_length = 64;
  constexpr std::string_view k_sound_folder = "assets/sound-effects/";

  constexpr float k_min_fade_alpha = 0.0f;
  constexpr float k_max_fade_alpha = 1.0f;
  constexpr float k_min_fade_seconds = 0.1f;
  constexpr float k_max_fade_seconds = 30.0f;
  constexpr float k_default_fade_seconds = 2.0f;

  constexpr float k_min_flash_seconds = 0.05f;
  constexpr float k_max_flash_seconds = 5.0f;
  constexpr float k_default_flash_seconds = 0.4f;
  constexpr float k_default_flash_strength = 0.8f;

  constexpr float k_min_shake_pixels = 1.0f;
  constexpr float k_max_shake_pixels = 64.0f;
  constexpr float k_default_shake_pixels = 8.0f;
  constexpr float k_min_shake_seconds = 0.05f;
  constexpr float k_max_shake_seconds = 5.0f;
  constexpr float k_default_shake_seconds = 0.3f;
  constexpr float k_shake_x_hertz = 17.0f;
  constexpr float k_shake_y_hertz = 23.0f;
  constexpr float k_shake_y_phase_radians = 1.3f;

  constexpr std::string_view k_default_sprite_key = "tank-red";
  constexpr std::string_view k_default_player_simple_shooter_sprite_key =
      "tank-green";
  constexpr std::string_view k_default_player_platformer_sprite_key =
      "player-1-bit";

} // namespace prune
