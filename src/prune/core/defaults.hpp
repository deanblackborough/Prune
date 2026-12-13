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

  constexpr std::string_view k_default_sprite_key = "tank-red";
  constexpr std::string_view k_default_player_simple_shooter_sprite_key =
      "tank-green";
  constexpr std::string_view k_default_player_platformer_sprite_key =
      "player-1-bit";

} // namespace prune
