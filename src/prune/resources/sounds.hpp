#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include "prune/resources/file_listing.hpp"

namespace prune {

  namespace sound_names {
    inline constexpr std::string_view shoot = "shoot.wav";
    inline constexpr std::string_view jump = "jump.wav";
    inline constexpr std::string_view explosion = "explosion.wav";
  } // namespace sound_names

  [[nodiscard]] bool is_valid_sound_name(std::string_view name) noexcept;
  [[nodiscard]] std::string sound_path(std::string_view name);

  using SoundListing = FileListing;

  [[nodiscard]] SoundListing list_sounds(const std::filesystem::path& folder);
  [[nodiscard]] SoundListing list_sounds();

} // namespace prune
