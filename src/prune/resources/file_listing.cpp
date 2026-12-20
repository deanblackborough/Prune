#include "prune/resources/file_listing.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

namespace prune {

  namespace {

    [[nodiscard]] bool is_allowed_character(char character) noexcept {
      const auto code = static_cast<unsigned char>(character);
      return std::isalnum(code) != 0 || character == '-' || character == '_' ||
             character == '.' || character == ' ';
    }

    [[nodiscard]] bool has_extension(std::string_view name,
                                     std::string_view extension) noexcept {
      if (name.size() <= extension.size()) {
        return false;
      }

      const std::string_view tail = name.substr(name.size() - extension.size());

      return std::ranges::equal(tail, extension, [](char lhs, char rhs) {
        return std::tolower(static_cast<unsigned char>(lhs)) == rhs;
      });
    }

  } // namespace

  bool is_plain_file_name(std::string_view name, std::string_view extension,
                          std::size_t max_length) noexcept {
    return !name.empty() && name.size() <= max_length && name.front() != '.' &&
           has_extension(name, extension) &&
           name.find("..") == std::string_view::npos &&
           std::ranges::all_of(name, is_allowed_character);
  }

  FileListing list_files(const std::filesystem::path& folder,
                         FileNamePredicate is_valid) {
    FileListing listing;

    std::filesystem::directory_iterator entry(folder, listing.error);
    const std::filesystem::directory_iterator end;

    while (!listing.error && entry != end) {
      std::error_code status_error;

      if (entry->is_regular_file(status_error) && !status_error) {
        std::string name = entry->path().filename().string();

        if (is_valid(name)) {
          listing.names.push_back(std::move(name));
        }
      }

      entry.increment(listing.error);
    }

    std::ranges::sort(listing.names);
    return listing;
  }

} // namespace prune
