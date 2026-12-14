#include "prune/resources/sprite_sheet_images.hpp"

#include <algorithm>
#include <cctype>
#include <system_error>
#include <utility>

#include "prune/core/defaults.hpp"

namespace prune {

  namespace {

    constexpr std::string_view k_image_extension = ".png";

    [[nodiscard]] bool is_allowed_character(char character) noexcept {
      const auto code = static_cast<unsigned char>(character);
      return std::isalnum(code) != 0 || character == '-' || character == '_' ||
             character == '.' || character == ' ';
    }

    [[nodiscard]] bool has_png_extension(std::string_view name) noexcept {
      if (name.size() <= k_image_extension.size()) {
        return false;
      }

      const std::string_view tail =
          name.substr(name.size() - k_image_extension.size());

      return std::ranges::equal(
          tail, k_image_extension, [](char lhs, char rhs) {
            return std::tolower(static_cast<unsigned char>(lhs)) == rhs;
          });
    }

  } // namespace

  bool is_valid_sheet_image_name(std::string_view name) noexcept {
    return !name.empty() && name.size() <= k_max_sheet_image_name_length &&
           name.front() != '.' && has_png_extension(name) &&
           name.find("..") == std::string_view::npos &&
           std::ranges::all_of(name, is_allowed_character);
  }

  std::vector<std::string>
  list_sheet_images(const std::filesystem::path& folder) {
    std::vector<std::string> names;
    std::error_code error;

    std::filesystem::directory_iterator entry(folder, error);
    const std::filesystem::directory_iterator end;

    while (!error && entry != end) {
      std::error_code status_error;

      if (entry->is_regular_file(status_error) && !status_error) {
        std::string name = entry->path().filename().string();

        if (is_valid_sheet_image_name(name)) {
          names.push_back(std::move(name));
        }
      }

      entry.increment(error);
    }

    std::ranges::sort(names);
    return names;
  }

  std::vector<std::string> list_sheet_images() {
    return list_sheet_images(
        std::filesystem::path(k_sprite_sheet_image_folder));
  }

  std::string sheet_image_path(std::string_view name) {
    if (!is_valid_sheet_image_name(name)) {
      return {};
    }

    return std::string(k_sprite_sheet_image_folder) + std::string(name);
  }

} // namespace prune
