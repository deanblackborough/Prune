#include "prune/resources/sounds.hpp"

#include "prune/core/defaults.hpp"

namespace prune {

  bool is_valid_sound_name(std::string_view name) noexcept {
    return is_plain_file_name(name, ".wav", k_max_sound_name_length);
  }

  SoundListing list_sounds(const std::filesystem::path& folder) {
    return list_files(folder, &is_valid_sound_name);
  }

  SoundListing list_sounds() {
    return list_sounds(std::filesystem::path(k_sound_folder));
  }

  std::string sound_path(std::string_view name) {
    if (!is_valid_sound_name(name)) {
      return {};
    }

    return std::string(k_sound_folder) + std::string(name);
  }

} // namespace prune
